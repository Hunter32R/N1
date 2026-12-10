#include <Arduino.h>
#include "pins.h"
#include "config.h"
#include "settings.h"
#include "buttons.h"
#include "display.h"
#include "heater.h"
#include "pid.h"
#include "menu.h"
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
uint32_t lastTempReadMs = 0;
uint32_t lastActivityMs = 0;
uint32_t lastDisplayMs = 0;

float currentTemp = 0.0f;
float inputVoltage = 0.0f;
uint16_t adcTempRaw = 0;
uint16_t adcCurrRaw = 0;
uint16_t adcVinRaw = 0;

float adcToTemperature(uint16_t adc) {
    const uint16_t* a = settings.data.calADC;
    const int16_t* t = settings.data.calTemp;
    
    if (adc <= a[0]) {
        if (a[1] == a[0]) return t[0];
        return t[0] + (float)(adc - a[0]) * (t[1] - t[0]) / (a[1] - a[0]);
    }
    if (adc >= a[2]) {
        if (a[2] == a[1]) return t[2];
        return t[2] + (float)(adc - a[2]) * (t[2] - t[1]) / (a[2] - a[1]);
    }
    if (adc <= a[1]) {
        return t[0] + (float)(adc - a[0]) * (t[1] - t[0]) / (a[1] - a[0]);
    }
    return t[1] + (float)(adc - a[1]) * (t[2] - t[1]) / (a[2] - a[1]);
}

void readAdc() {
    uint32_t sumT = 0, sumC = 0, sumV = 0;
    const int N = 8;
    
    for (int i = 0; i < N; i++) {
        sumT += analogRead(PIN_ADC_TEMP);
        sumC += analogRead(PIN_ADC_CURR);
        sumV += analogRead(PIN_ADC_VIN);
    }
    
    adcTempRaw = sumT / N;
    adcCurrRaw = sumC / N;
    adcVinRaw  = sumV / N;
    
    currentTemp = adcToTemperature(adcTempRaw);
    inputVoltage = (adcVinRaw / ADC_MAX_VALUE) * ADC_VREF * VIN_DIVIDER_K;
}

bool readVibroSensor() {
    // PA15 замыкается на GND при вибрации (паяльник в руке)
    // HIGH = паяльник лежит, LOW = паяльник в руке
    static uint8_t filter = 0xFF;
    filter = (filter << 1) | (digitalRead(PIN_VIBRO) ? 1 : 0);
    
    if (filter == 0x00) return true;    // Точно в руке (все LOW)
    if (filter == 0xFF) return false;   // Точно лежит (все HIGH)
    return (filter & 0x0F) == 0;        // Большинство LOW = в руке
}

void beep(uint16_t freq = BUZZER_FREQ_HZ, uint16_t ms = BUZZER_BEEP_MS) {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, freq, ms);
    }
}

void updateStateMachine() {
    bool vibroActive = readVibroSensor();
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
                systemState = STATE_HEATING;
                pid.reset();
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

void updateHeater() {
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
            menu.setPower(0);
            menu.setHeatingOn(false);
            return;
    }
    
    if (currentTemp > 500.0f) {
        heater.off();
        menu.setPower(0);
        return;
    }
    
    float dt = CONTROL_LOOP_MS / 1000.0f;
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
    
    menu.begin();
    menu.setTargetTemp(settings.data.targetTemp);
    
    beep(1000, 100);
    delay(50);
    beep(1500, 100);
    
    lastActivityMs = millis();

    // Диагностика кнопок показывается только если ENTER удержан при старте.
    bootDiag = (digitalRead(PIN_BTN3) == HIGH);

    auto& u8 = display.getU8g2();
    u8.clearBuffer();
    u8.setDrawColor(1);
    u8.drawXBMP(0, 4, 8, 8, ic_flame);
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(11, 7, "ZT-N1");
    u8.drawUTF8(11, 15, "ПАЯЛЬНИК");
    display.update();
    delay(1000);
}

void loop() {
    uint32_t now = millis();
    
    // ═══ Диагностика (только если ENTER удержан при включении) ═══
    if (bootDiag && now < 3000) {
        auto& u8 = display.getU8g2();
        u8.clearBuffer();
        u8.setFont(u8g2_font_4x6_tr);
        
        char buf[24];
        snprintf(buf, sizeof(buf), "B1:%d B2:%d B3:%d",
                 digitalRead(PIN_BTN1),
                 digitalRead(PIN_BTN2),
                 digitalRead(PIN_BTN3));
        u8.drawStr(0, 6, buf);
        
        snprintf(buf, sizeof(buf), "VIB:%d", digitalRead(PIN_VIBRO));
        u8.drawStr(0, 14, buf);
        
        display.update();
        return;
    }
    
    buttons.update();
    
    if (now - lastTempReadMs >= TEMP_READ_MS) {
        lastTempReadMs = now;
        
        uint16_t savedPower = heater.getPower();
        heater.off();
        delayMicroseconds(100);
        
        readAdc();
        
        if (systemState != STATE_OFF && systemState != STATE_IDLE) {
            heater.setPower(savedPower);
        }
        
        menu.setCurrentTemp(currentTemp);
        menu.setVoltage(inputVoltage);
    }
    
    if (now - lastControlMs >= CONTROL_LOOP_MS) {
        lastControlMs = now;
        
        updateStateMachine();
        updateHeater();
        checkTempReached();
    }
    
    if (now - lastDisplayMs >= 50) {
        lastDisplayMs = now;
        menu.setTargetTemp(settings.data.targetTemp);
        menu.setSleeping(systemState == STATE_SLEEP);
        menu.update();
        menu.draw();
    }
}
