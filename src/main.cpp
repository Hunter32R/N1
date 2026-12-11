#include <Arduino.h>
#include "pins.h"
#include "config.h"
#include "settings.h"
#include "buttons.h"
#include "display.h"
#include "heater.h"
#include "pid.h"
#include "menu.h"
#include "mainscreen.h"
#include "icons.h"

typedef enum {
    STATE_IDLE,
    STATE_HEATING,
    STATE_SLEEP,
    STATE_OFF
} SystemState_t;

SystemState_t systemState = STATE_IDLE;
bool bootDiag = false;

uint32_t lastControlMs = 0;
uint32_t lastStateMs = 0;
uint32_t lastControlUs = 0;
uint32_t lastActivityMs = 0;
uint32_t lastDisplayMs = 0;

float currentTemp = 0.0f;
float inputVoltage = 0.0f;
float inputCurrent = 0.0f;
int   inputWatts = 0;
uint16_t adcTempRaw = 0;
uint16_t adcCurrRaw = 0;
uint16_t adcCurrZero = 0;
uint16_t adcVinRaw = 0;
bool sensorFault = false;
bool overTemp = false;
bool tempReached = false;

// Датчик вибрации: активность и «уровень» 0..3 для анимации волн.
uint8_t vibroLevel = 0;
bool vibroActive = false;
uint32_t lastVibroMs = 0;
uint8_t vibroHist = 0;

/*
 * АЦП -> температура. Используются только точки, откалиброванные по
 * реальному АЦП (calMask). Пока таких меньше двух, работают значения
 * по умолчанию из config.h. Две точки - прямая, три - ломаная.
 */
float adcToTemperature(uint16_t adc) {
    uint16_t a[3];
    int16_t  t[3];
    uint8_t  n = 0;

    for (uint8_t i = 0; i < 3; i++) {
        if (settings.data.calMask & (1 << i)) {
            a[n] = settings.data.calADC[i];
            t[n] = settings.data.calTemp[i];
            n++;
        }
    }
    if (n < 2) {
        a[0] = CAL_POINT1_ADC; t[0] = CAL_POINT1_TEMP;
        a[1] = CAL_POINT2_ADC; t[1] = CAL_POINT2_TEMP;
        a[2] = CAL_POINT3_ADC; t[2] = CAL_POINT3_TEMP;
        n = 3;
    }

    // сортировка по АЦП (n <= 3)
    for (uint8_t i = 1; i < n; i++) {
        uint16_t ka = a[i]; int16_t kt = t[i];
        int8_t j = i - 1;
        while (j >= 0 && a[j] > ka) { a[j + 1] = a[j]; t[j + 1] = t[j]; j--; }
        a[j + 1] = ka; t[j + 1] = kt;
    }

    uint8_t sgm = (n == 3 && adc > a[1]) ? 1 : 0;
    float da = (float)a[sgm + 1] - (float)a[sgm];
    float r;
    if (da < 1.0f) r = t[sgm];
    else           r = t[sgm] + ((float)adc - (float)a[sgm]) * (float)(t[sgm + 1] - t[sgm]) / da;

    if (r < -50.0f)  r = -50.0f;
    if (r > 700.0f)  r = 700.0f;
    return r;
}

/*
 * Один цикл измерения. Нагрев на время замера отключается, после паузы
 * TEMP_SETTLE_US (ОУ термопары успокаивается после коммутации силового
 * ключа) снимается TEMP_SAMPLES отсчётов, из которых отбрасываются
 * крайние значения (устойчиво к одиночным выбросам от помех).
 */
void measureAll() {
    static uint8_t vinCounter = 0;
    static uint8_t currCounter = 0;
    uint16_t buf[TEMP_SAMPLES];

    heater.pauseOutput();
    delayMicroseconds(TEMP_SETTLE_US);

    for (uint8_t i = 0; i < TEMP_SAMPLES; i++) {
        buf[i] = analogRead(PIN_ADC_TEMP);
    }

    bool readVin = (vinCounter == 0);
    vinCounter = (vinCounter + 1) % VIN_EVERY_N_CYCLES;
    uint32_t sv = 0;
    if (readVin) {
        for (uint8_t i = 0; i < 4; i++) sv += analogRead(PIN_ADC_VIN);
    }

    /*
     * Ток через жало. Нагрев уже выключен на время замера температуры,
     * поэтому включаем ключ на 100% на ~1 мс, даём ОУ тока успокоиться
     * и снимаем CURR_SAMPLES отсчётов. Нагреватель резистивный, ток
     * устанавливается за микросекунды. Затем возвращаем рабочую скважность.
     */
    bool readCurr = (currCounter == 0);
    currCounter = (currCounter + 1) % CURR_EVERY_N_CYCLES;
    if (readCurr) {
        uint16_t duty = heater.getPower();
        if (duty > 0) {
            heater.forceOn();
            delayMicroseconds(CURR_SETTLE_US);

            uint32_t sc = 0;
            for (uint8_t i = 0; i < CURR_SAMPLES; i++) {
                sc += analogRead(PIN_ADC_CURR);
            }
            heater.pauseOutput();

            adcCurrRaw = (uint16_t)((sc + CURR_SAMPLES / 2) / CURR_SAMPLES);

            // Вычитаем смещение ОУ, снятое при выключенном нагреве на старте.
            int32_t cr = (int32_t)adcCurrRaw - (int32_t)adcCurrZero;
            if (cr < 0) cr = 0;
            float volts = (cr / ADC_MAX_VALUE) * ADC_VREF;
            float peak  = volts / CURR_SENSE_V_PER_A;
            if (peak < 0.0f) peak = 0.0f;

            // средний ток за период ШИМ = пиковый * скважность
            inputCurrent = peak * ((float)duty / 999.0f);
            inputWatts   = (int)(inputVoltage * inputCurrent + 0.5f);
        } else {
            adcCurrRaw   = 0;
            inputCurrent = 0.0f;
            inputWatts   = 0;
        }
    }

    heater.resumeOutput();

    // сортировка вставками и усечённое среднее
    for (uint8_t i = 1; i < TEMP_SAMPLES; i++) {
        uint16_t k = buf[i];
        int8_t j = i - 1;
        while (j >= 0 && buf[j] > k) { buf[j + 1] = buf[j]; j--; }
        buf[j + 1] = k;
    }
    uint32_t sum = 0;
    for (uint8_t i = TEMP_TRIM; i < TEMP_SAMPLES - TEMP_TRIM; i++) sum += buf[i];
    adcTempRaw = (uint16_t)((sum + (TEMP_SAMPLES - 2 * TEMP_TRIM) / 2) /
                            (TEMP_SAMPLES - 2 * TEMP_TRIM));

    if (readVin) {
        adcVinRaw = sv / 4;
        inputVoltage = (adcVinRaw / ADC_MAX_VALUE) * ADC_VREF * VIN_DIVIDER_K;
    }

    // защита: обрыв датчика и перегрев (с гистерезисом)
    sensorFault = (adcTempRaw >= SENSOR_OPEN_ADC);
    currentTemp = sensorFault ? 0.0f : adcToTemperature(adcTempRaw);

    if (currentTemp > OVERTEMP_CUTOFF) overTemp = true;
    else if (currentTemp < OVERTEMP_CUTOFF - 30.0f) overTemp = false;
}

/*
 * Датчик вибрации PA15 (замыкается на GND при движении).
 * vibroActive — «паяльник в руке» для автомата состояний,
 * vibroLevel 0..3 — для анимации волн на главном экране.
 */
void updateVibro() {
    // Фильтр: выборка раз в 5 мс, окно 8 отсчётов = 40 мс.
    static uint32_t lastSampleMs = 0;
    uint32_t now = millis();
    if (now - lastSampleMs < 5) return;
    lastSampleMs = now;

    bool raw = (digitalRead(PIN_VIBRO) == LOW);

    vibroHist = (uint8_t)((vibroHist << 1) | (raw ? 1 : 0));
    vibroActive = (vibroHist != 0);

    if (raw) {
        vibroLevel = 3;
        lastVibroMs = now;
    } else if ((now - lastVibroMs) >= 1200) {
        lastVibroMs = now;
        if (vibroLevel) vibroLevel--;
    }

    menu.setVibro(vibroLevel);
}

void beep(uint16_t freq = BUZZER_FREQ_HZ, uint16_t ms = BUZZER_BEEP_MS) {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, freq, ms);
    }
}

void updateStateMachine() {
    bool anyButtonPressed = buttons.isPressed(BTN_ID_UP) || 
                            buttons.isPressed(BTN_ID_DOWN) || 
                            buttons.isPressed(BTN_ID_ENTER);
    
    if (vibroActive || anyButtonPressed) {
        lastActivityMs = millis();
    }
    
    uint32_t idleTime = (millis() - lastActivityMs) / 1000;
    
    switch (systemState) {
        case STATE_IDLE:
            if (vibroActive || anyButtonPressed) {
                systemState = STATE_HEATING;
                pid.reset();
                beep();
            }
            heater.off();
            break;
            
        case STATE_HEATING:
            if (idleTime >= settings.data.offTimeout) {
                systemState = STATE_OFF;
                heater.off();
                beep(1500, 200);
                break;
            }
            if (idleTime >= settings.data.sleepTimeout) {
                systemState = STATE_SLEEP;
                beep();
                break;
            }
            break;
            
        case STATE_SLEEP:
            if (vibroActive || anyButtonPressed) {
                systemState = STATE_HEATING;   // интеграл ПИД сохраняем
                beep();
                break;
            }
            if (idleTime >= settings.data.offTimeout) {
                systemState = STATE_OFF;
                heater.off();
                beep(1500, 200);
            }
            break;
            
        case STATE_OFF:
            heater.off();
            if (vibroActive || anyButtonPressed) {
                systemState = STATE_HEATING;
                pid.reset();
                beep();
            }
            break;
    }
}

void updateHeater(float dt) {
    float setpoint;

    switch (systemState) {
        case STATE_HEATING:
            setpoint = settings.data.targetTemp;
            break;
        case STATE_SLEEP:
            setpoint = settings.data.sleepTemp;
            break;
        default:
            heater.off();
            pid.reset();
            menu.setPower(0);
            menu.setHeatingOn(false);
            return;
    }

    if (sensorFault || overTemp) {
        heater.off();
        pid.reset();
        menu.setPower(0);
        menu.setHeatingOn(false);
        return;
    }

    float output = pid.compute(setpoint, currentTemp, dt);
    heater.setPower((uint16_t)output);

    menu.setPower((uint8_t)(output / 10.0f));
    menu.setHeatingOn(output > 10.0f);
}

void checkTempReached() {
    static bool wasReached = false;
    static SystemState_t lastState = STATE_IDLE;
    
    float setpoint = (systemState == STATE_HEATING) ? settings.data.targetTemp : settings.data.sleepTemp;
    bool reached = (abs((int)currentTemp - (int)setpoint) < 5) && 
                   (systemState == STATE_HEATING || systemState == STATE_SLEEP);
    
    if (reached && !wasReached && lastState != systemState) {
        beep(2000, 150);
        delay(50);
        beep(2500, 150);
    }
    
    tempReached = reached;
    menu.setReached(reached);
    wasReached = reached;
    lastState = systemState;
}

void setup() {
    // ═══ КРИТИЧНО: отключаем JTAG ПЕРЕД инициализацией GPIO ═══
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    delay(10);
    
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
    
    settings.begin();
    buttons.begin();
    
    // Датчик вибрации PA15: INPUT_PULLUP (замыкается на GND при вибрации)
    pinMode(PIN_VIBRO, INPUT_PULLUP);
    
    display.begin();
    display.setBrightness(settings.data.brightness);
    heater.begin();
    
    analogReadResolution(12);
    pinMode(PIN_ADC_TEMP, INPUT_ANALOG);
    pinMode(PIN_ADC_CURR, INPUT_ANALOG);
    pinMode(PIN_ADC_VIN, INPUT_ANALOG);

    // Нулевой уровень датчика тока (нагрев ещё выключен): смещение ОУ
    // и постоянная составляющая АЦП. Используется как база для тока.
    {
        uint32_t z = 0;
        for (uint8_t i = 0; i < 16; i++) z += analogRead(PIN_ADC_CURR);
        adcCurrZero = (uint16_t)((z + 8) / 16);
    }
    
    menu.begin();
    menu.setTargetTemp(settings.data.targetTemp);
    
    beep(1000, 100);
    delay(50);
    beep(1500, 100);
    
    lastActivityMs = millis();

    // Диагностика кнопок показывается только если ENTER удержан при старте.
    bootDiag = (digitalRead(PIN_BTN3) == HIGH);

    /*
     * Заставка: логотип «проявляется» шторкой слева направо, снизу
     * заполняется полоса загрузки. ~1.2 с.
     */
    auto& u8 = display.getU8g2();
    const int iw = u8.getUTF8Width("ZT-N1");
    const int pw = u8.getUTF8Width("ПАЯЛЬНИК");

    uint32_t t0 = millis();
    while (millis() - t0 < 1200) {
        uint32_t t = millis() - t0;

        u8.clearBuffer();
        u8.setDrawColor(1);
        u8.setFont(u8g2_font_5x7_t_cyrillic);
        u8.drawXBMP((DISP_CONTENT_W - 8) / 2, 0, 8, 8, ic_flame);
        u8.drawUTF8((DISP_CONTENT_W - iw) / 2, 17, "ZT-N1");
        u8.drawUTF8((DISP_CONTENT_W - pw) / 2, 28, "ПАЯЛЬНИК");

        // полоса загрузки
        int barW = DISP_CONTENT_W - 20;
        int fill = (int)((uint32_t)barW * (t > 900 ? 900 : t) / 900);
        u8.drawFrame(10, 30, barW + 1, 2);
        if (fill > 0) u8.drawBox(11, 31, fill, 1);

        // шторка: сначала проявляем логотип, потом всё остальное
        int wipe = (t < 600) ? (int)(t * DISP_VISIBLE_W / 600) : DISP_VISIBLE_W;
        display.setWipe((uint8_t)wipe);
        display.update();

        delay(20);
    }
    display.setWipe(DISP_VISIBLE_W);
}

void loop() {
    uint32_t now = millis();
    
    // ═══ Диагностика (только если ENTER удержан при включении) ═══
    if (bootDiag && now < 3000) {
        auto& u8 = display.getU8g2();

        // Один раз снимаем сырые отсчёты для проверки/калибровки датчиков:
        // ток меряем коротким импульсом 100% ШИМ на холодном жале.
        static bool diagSampled = false;
        if (!diagSampled) {
            diagSampled = true;
            adcTempRaw = analogRead(PIN_ADC_TEMP);
            adcVinRaw  = analogRead(PIN_ADC_VIN);

            heater.forceOn();
            delayMicroseconds(CURR_SETTLE_US);
            uint32_t sc = 0;
            for (uint8_t i = 0; i < CURR_SAMPLES; i++) {
                sc += analogRead(PIN_ADC_CURR);
            }
            heater.pauseOutput();
            adcCurrRaw = (uint16_t)((sc + CURR_SAMPLES / 2) / CURR_SAMPLES);
        }

        u8.clearBuffer();
        u8.setFont(u8g2_font_5x7_tr);

        char buf[24];
        snprintf(buf, sizeof(buf), "B1:%d B2:%d B3:%d",
                 digitalRead(PIN_BTN1),
                 digitalRead(PIN_BTN2),
                 digitalRead(PIN_BTN3));
        u8.drawStr(0, DISP_LINE1_BASELINE, buf);

        snprintf(buf, sizeof(buf), "VIB:%d", digitalRead(PIN_VIBRO));
        u8.drawStr(0, DISP_LINE2_BASELINE, buf);

        snprintf(buf, sizeof(buf), "Traw:%4d Vraw:%4d",
                 (int)adcTempRaw, (int)adcVinRaw);
        u8.drawStr(0, DISP_LINE3_BASELINE, buf);

        snprintf(buf, sizeof(buf), "I0:%4d Imax:%4d",
                 (int)adcCurrZero, (int)adcCurrRaw);
        u8.drawStr(0, DISP_LINE4_BASELINE, buf);

        display.update();
        return;
    }
    
    buttons.update();

    // Датчик вибрации — опрашиваем на каждом проходе (цикл теперь быстрый).
    updateVibro();
    
    // Автомат состояний (вибро, кнопки, сон) - быстрый опрос.
    if (now - lastStateMs >= STATE_LOOP_MS) {
        lastStateMs = now;
        updateStateMachine();
    }

    // Цикл регулирования: пауза нагрева -> замер -> ПИД -> нагрев.
    // dt считается по реальному времени между замерами.
    if (now - lastControlMs >= CONTROL_LOOP_MS) {
        lastControlMs = now;

        uint32_t us = micros();
        float dt = (us - lastControlUs) / 1000000.0f;
        lastControlUs = us;
        if (dt > 0.5f) dt = CONTROL_LOOP_MS / 1000.0f;   // первый проход / длинная пауза

        measureAll();
        menu.setCurrentTemp(currentTemp);
        menu.setVoltage(inputVoltage);
        menu.setCurrent(inputCurrent);
        menu.setWatts(inputWatts);

        updateHeater(dt);
        checkTempReached();
        menu.setFault(sensorFault || overTemp);
    }

    if (now - lastDisplayMs >= 30) {
        lastDisplayMs = now;
        menu.setTargetTemp(settings.data.targetTemp);
        menu.setSleeping(systemState == STATE_SLEEP);
        switch (systemState) {
            case STATE_HEATING: menu.setMode(MODE_SOLDER); break;
            case STATE_SLEEP:   menu.setMode(MODE_SLEEP);  break;
            case STATE_IDLE:    menu.setMode(MODE_IDLE);   break;
            default:            menu.setMode(MODE_OFF);    break;
        }
        menu.update();
        menu.draw();
    }
}
