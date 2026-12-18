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

// Неисправности: код для экрана, защёлка «нет нагрева» (до подтверждения ENTER)
uint8_t faultCode = FAULT_NONE;
bool noHeatLatched = false;
bool noHeatTiming = false;
uint32_t noHeatStartMs = 0;
float noHeatRefTemp = 0.0f;

// Датчик вибрации: активность и «уровень» 0..3 для анимации волн.
// Полярность покоя определяется калибровкой при старте (см. updateVibro):
// уровень пина в покое запоминается, активным считается отклонение от него.
bool vibroActive = false;
uint32_t lastVibroActiveMs = 0;   // момент последнего активного отсчёта

/*
 * АЦП -> температура. Используются только точки, откалиброванные по
 * реальному АЦП (calMask). Пока таких меньше двух, работают значения
 * по умолчанию из config.h. Две точки - прямая, три - ломаная.
 */
/*
 * Калибровочные точки «АЦП - температура», отсортированные по АЦП.
 * Берутся только откалиброванные (calMask); пока их меньше двух - значения
 * по умолчанию из config.h. Возвращает число точек (2 или 3).
 */
static uint8_t collectCalPoints(uint16_t a[3], int16_t t[3]) {
    uint8_t n = 0;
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
    for (uint8_t i = 1; i < n; i++) {                 // сортировка по АЦП (n <= 3)
        uint16_t ka = a[i]; int16_t kt = t[i];
        int8_t j = i - 1;
        while (j >= 0 && a[j] > ka) { a[j + 1] = a[j]; t[j + 1] = t[j]; j--; }
        a[j + 1] = ka; t[j + 1] = kt;
    }
    return n;
}

float adcToTemperature(uint16_t adc) {
    uint16_t a[3];
    int16_t  t[3];
    uint8_t  n = collectCalPoints(a, t);

    uint8_t sgm = (n == 3 && adc > a[1]) ? 1 : 0;
    float da = (float)a[sgm + 1] - (float)a[sgm];
    float r;
    if (da < 1.0f) r = t[sgm];
    else           r = t[sgm] + ((float)adc - (float)a[sgm]) * (float)(t[sgm + 1] - t[sgm]) / da;

    if (r < -50.0f)  r = -50.0f;
    if (r > 700.0f)  r = 700.0f;
    return r;
}

/* Обратное преобразование: какой отсчёт АЦП соответствует температуре
 * по текущей калибровке (стартовое значение при подборе уровня). */
uint16_t temperatureToAdc(float temp) {
    uint16_t a[3];
    int16_t  t[3];
    uint8_t  n = collectCalPoints(a, t);

    uint8_t sgm = (n == 3 && temp > (float)t[1]) ? 1 : 0;
    float dt = (float)t[sgm + 1] - (float)t[sgm];
    float r;
    if (dt < 1.0f) r = a[sgm];
    else           r = a[sgm] + (temp - (float)t[sgm]) * ((float)a[sgm + 1] - (float)a[sgm]) / dt;

    if (r < CAL_ADC_MIN) r = CAL_ADC_MIN;
    if (r > CAL_ADC_MAX) r = CAL_ADC_MAX;
    return (uint16_t)(r + 0.5f);
}

/* Сколько отсчётов АЦП приходится на градус около текущего значения
 * (нужно, чтобы тот же ПИД работал в единицах АЦП при калибровке). */
static float adcPerDegree(uint16_t adc) {
    uint16_t lo = adc > 60 ? adc - 40 : 20;
    float d = adcToTemperature(lo + 80) - adcToTemperature(lo);
    if (d < 1.0f) return 3.0f;
    float k = 80.0f / d;
    if (k < 0.8f) k = 0.8f;
    if (k > 15.0f) k = 15.0f;
    return k;
}

/* Калибровка старой версии (произвольные температуры точек) переводится в
 * новую схему: те же градусы, но на фиксированных 250/300/350 °C. Старые точки
 * (если их было две и больше) пересчитываются в уровни АЦП, так что качество
 * калибровки сохраняется. */
static void migrateCalibration() {
    static const int16_t fixedT[3] = {CAL_POINT1_TEMP, CAL_POINT2_TEMP, CAL_POINT3_TEMP};
    bool differs = false;
    for (uint8_t i = 0; i < 3; i++) if (settings.data.calTemp[i] != fixedT[i]) differs = true;
    if (!differs) return;

    uint8_t oldN = 0;
    for (uint8_t i = 0; i < 3; i++) if (settings.data.calMask & (1 << i)) oldN++;

    uint16_t newAdc[3];
    bool ok = (oldN >= 2);
    if (ok) {
        for (uint8_t i = 0; i < 3; i++) newAdc[i] = temperatureToAdc((float)fixedT[i]);   // по старой калибровке
        for (uint8_t i = 1; i < 3; i++) if (newAdc[i] < newAdc[i - 1] + 5) ok = false;
    }
    for (uint8_t i = 0; i < 3; i++) settings.data.calTemp[i] = fixedT[i];
    if (ok) {
        for (uint8_t i = 0; i < 3; i++) settings.data.calADC[i] = newAdc[i];
        settings.data.calMask = 7;
    } else {
        settings.data.calADC[0] = CAL_POINT1_ADC;
        settings.data.calADC[1] = CAL_POINT2_ADC;
        settings.data.calADC[2] = CAL_POINT3_ADC;
        settings.data.calMask = 0;
    }
    settings.save();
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
 * Датчик вибрации PA15. Полярность покоя определяется калибровкой
 * при старте: первые ~0.8 с (паяльник неподвижен) запоминается уровень
 * покоя, активным считается отклонение от него. Без этого при покое
 * LOW индикатор был постоянно активен.
 * vibroActive — «паяльник в руке» для автомата состояний,
 * уровень 0..3 для волн — по времени с последнего отклонения.
 */
void updateVibro() {
    // Выборка раз в 5 мс.
    static uint32_t lastSampleMs = 0;
    static uint32_t calStartMs = 0;
    static uint32_t calHigh = 0;
    static uint32_t calTotal = 0;
    static bool calibrated = false;
    static bool restHigh = true;    // уровень покоя: true = HIGH

    uint32_t now = millis();
    if (now - lastSampleMs < 5) return;
    lastSampleMs = now;

    bool high = (digitalRead(PIN_VIBRO) == HIGH);

    if (!calibrated) {
        if (calStartMs == 0) calStartMs = now;
        calTotal++;
        if (high) calHigh++;
        if (now - calStartMs >= 800) {
            restHigh = (calHigh * 2 >= calTotal);
            calibrated = true;
            // Сразу «давно неактивен»: иначе после старта ~1.8 с тлели бы волны.
            lastVibroActiveMs = now - 2000;
        }
        vibroActive = false;
        menu.setVibro(0);
        return;
    }

    if (high != restHigh) {
        lastVibroActiveMs = now;
    }

    uint32_t idleMs = now - lastVibroActiveMs;
    vibroActive = idleMs < 250;

    uint8_t level = (idleMs < 400) ? 3 : (idleMs < 1000) ? 2
                  : (idleMs < 1800) ? 1 : 0;
    menu.setVibro(level);
}

void beep(uint16_t freq = BUZZER_FREQ_HZ, uint16_t ms = BUZZER_BEEP_MS) {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, freq, ms);
    }
}

/* Очередь отложенных сигналов: вместо блокирующих delay() в основном цикле. */
struct QueuedBeep { uint32_t at; uint16_t freq; uint16_t ms; };
static QueuedBeep beepQueue[4];

static void beepLater(uint32_t delayMs, uint16_t freq, uint16_t ms) {
    for (auto &q : beepQueue) {
        if (!q.at) {
            q.at = millis() + delayMs;
            if (!q.at) q.at = 1;
            q.freq = freq;
            q.ms = ms;
            return;
        }
    }
}

static void serviceBeeps() {
    uint32_t now = millis();
    for (auto &q : beepQueue) {
        if (q.at && (int32_t)(now - q.at) >= 0) {
            q.at = 0;
            beep(q.freq, q.ms);
        }
    }
}

/* Целевая температура текущего режима. В режиме сна температура сна
 * не может быть выше рабочей уставки (иначе «сон» грел бы сильнее). */
static float currentSetpoint() {
    float target = settings.data.targetTemp;
    if (systemState == STATE_SLEEP) {
        float sl = settings.data.sleepTemp;
        return sl < target ? sl : target;
    }
    return target;
}

static void startHeating() {
    systemState = STATE_HEATING;
    pid.reset();
    noHeatTiming = false;
    lastActivityMs = millis();
    beep();
}

static void stopHeating(bool manual) {
    systemState = STATE_OFF;
    heater.off();
    pid.reset();
    noHeatTiming = false;
    if (manual) beep(1500, 120);
    else        beep(1500, 250);
}

/*
 * Автомат состояний:
 *   ОЖИДАНИЕ (после включения) --ENTER или (автостарт) вибрация--> НАГРЕВ
 *   НАГРЕВ  --ENTER--> ВЫКЛЮЧЕН        --нет движения sleepTimeout--> СОН
 *   СОН     --любая кнопка / вибрация--> НАГРЕВ    --offTimeout--> ВЫКЛЮЧЕН
 *   ВЫКЛЮЧЕН (вручную или по таймеру) --только ENTER--> НАГРЕВ
 * Нагрев не включается сам после выключения: случайная тряска стола
 * не должна включить паяльник.
 */
void updateStateMachine() {
    uint32_t now = millis();
    bool anyButtonPressed = buttons.isPressed(BTN_ID_UP) ||
                            buttons.isPressed(BTN_ID_DOWN) ||
                            buttons.isPressed(BTN_ID_ENTER);

    if (vibroActive || anyButtonPressed) {
        lastActivityMs = now;
    }

    uint32_t idleTime = (now - lastActivityMs) / 1000;
    MenuCmd cmd = menu.takeCommand();

    // Зафиксированная неисправность: нагрев заблокирован, ENTER подтверждает.
    if (noHeatLatched) {
        heater.off();
        if (cmd == CMD_TOGGLE_HEAT) {
            noHeatLatched = false;
            systemState = STATE_OFF;
            beep();
        }
        return;
    }

    switch (systemState) {
        case STATE_IDLE:
            heater.off();
            if (cmd == CMD_TOGGLE_HEAT ||
                (!settings.data.manualStart && vibroActive)) {
                startHeating();
            }
            break;

        case STATE_HEATING:
            if (cmd == CMD_TOGGLE_HEAT) {
                stopHeating(true);
                break;
            }
            if (idleTime >= settings.data.offTimeout) {
                stopHeating(false);
                break;
            }
            if (idleTime >= settings.data.sleepTimeout) {
                systemState = STATE_SLEEP;
                beep();
            }
            break;

        case STATE_SLEEP:
            if (cmd != CMD_NONE || vibroActive) {
                systemState = STATE_HEATING;   // интеграл ПИД сохраняем
                lastActivityMs = now;
                beep();
                break;
            }
            if (idleTime >= settings.data.offTimeout) {
                stopHeating(false);
            }
            break;

        case STATE_OFF:
            heater.off();
            if (cmd == CMD_TOGGLE_HEAT) startHeating();
            break;
    }
}

/* Код неисправности для экрана (приоритет: датчик, перегрев, нет нагрева). */
static void updateFaultCode() {
    uint8_t code = FAULT_NONE;
    if (sensorFault)        code = FAULT_SENSOR;
    else if (overTemp)      code = FAULT_OVERTEMP;
    else if (noHeatLatched) code = FAULT_NO_HEAT;

    static uint8_t lastCode = FAULT_NONE;
    if (code != FAULT_NONE && code != lastCode) {          // три тревожных сигнала
        beep(400, 300);
        beepLater(450, 400, 300);
        beepLater(900, 400, 300);
    }
    lastCode = code;
    faultCode = code;
}

void updateHeater(float dt) {
    updateFaultCode();

    // Подбор уровня АЦП при калибровке: регулятор держит заданный отсчёт
    // независимо от состояния нагрева (нагрев при этом включается сам).
    static bool lastCalMode = false;
    const bool calMode = menu.isCalibrating();
    if (calMode != lastCalMode) {
        pid.reset();
        noHeatTiming = false;
        lastCalMode = calMode;
    }

    bool active = calMode || systemState == STATE_HEATING || systemState == STATE_SLEEP;
    if (!active || faultCode != FAULT_NONE) {
        heater.off();
        pid.reset();
        noHeatTiming = false;
        menu.setPower(0);
        menu.setHeatingOn(false);
        return;
    }

    float output;
    if (calMode) {
        // Тот же ПИД, но в единицах АЦП (делим на «отсчётов на градус»).
        float k = adcPerDegree(adcTempRaw);
        output = pid.compute((float)menu.calibrationTargetAdc() / k,
                             (float)adcTempRaw / k, dt);
    } else {
        output = pid.compute(currentSetpoint(), currentTemp, dt);
    }

    // «Нагрев не греет»: почти полная мощность долго, а температура не растёт
    // (оборван нагреватель или датчик не чувствует жало). Тогда регулятор
    // слепо держал бы 100 % мощности - блокируем до подтверждения ENTER.
    uint32_t now = millis();
    bool full = output >= PID_OUT_MAX * NOHEAT_POWER_PCT / 100.0f;
    if (full && currentTemp < NOHEAT_MAX_TEMP_C) {
        if (!noHeatTiming) {
            noHeatTiming = true;
            noHeatStartMs = now;
            noHeatRefTemp = currentTemp;
        } else if (currentTemp - noHeatRefTemp >= NOHEAT_MIN_RISE_C) {
            noHeatStartMs = now;                 // температура растёт - всё нормально
            noHeatRefTemp = currentTemp;
        } else if (now - noHeatStartMs >= NOHEAT_TIME_S * 1000UL) {
            noHeatLatched = true;
            noHeatTiming = false;
            systemState = STATE_OFF;
            heater.off();
            pid.reset();
            menu.setPower(0);
            menu.setHeatingOn(false);
            updateFaultCode();
            return;
        }
    } else {
        noHeatTiming = false;
    }

    heater.setPower((uint16_t)output);

    menu.setPower((uint8_t)(output / 10.0f));
    menu.setHeatingOn(output > 10.0f);
}

/* Сигнал «температура достигнута»: один раз при входе в зону +-5 °C.
 * После смены уставки или большого отклонения защёлка сбрасывается. */
void checkTempReached() {
    static bool latched = false;
    static float lastSp = 0.0f;

    bool active = (systemState == STATE_HEATING || systemState == STATE_SLEEP) &&
                  faultCode == FAULT_NONE;
    float sp = currentSetpoint();
    bool inBand = active && fabsf(currentTemp - sp) < 5.0f;

    if (!active) latched = false;
    if (fabsf(sp - lastSp) >= 5.0f) {            // уставка изменилась (или режим сменился)
        lastSp = sp;
        latched = inBand;
    }
    if (active && fabsf(currentTemp - sp) > 15.0f) latched = false;

    if (inBand && !latched) {
        latched = true;
        if (systemState == STATE_HEATING) {
            beep(2000, 150);
            beepLater(220, 2500, 150);
        }
    }

    tempReached = inBand;
    menu.setReached(inBand);
}

void setup() {
    // ═══ КРИТИЧНО: отключаем JTAG ПЕРЕД инициализацией GPIO ═══
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();

    // Нагреватель - в первую очередь: пока ножка «висит» (до heater.begin()),
    // затвор силового ключа не должен оставаться без уровня.
    pinMode(PIN_HEATER, OUTPUT);
    digitalWrite(PIN_HEATER, LOW);

    delay(10);
    
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
    
    settings.begin();
    migrateCalibration();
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

    // Заставка — экран SCREEN_SPLASH в Menu (старт в menu.begin()).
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
    serviceBeeps();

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
        menu.setFault(faultCode);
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
