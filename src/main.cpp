#include <Arduino.h>
#include "pins.h"
#include "config.h"
#include "settings.h"
#include "buttons.h"
#include "display.h"
#include "heater.h"
#include "pid.h"
#include "menu.h"

// === Состояние системы ===
typedef enum {
    STATE_IDLE,       // Выключен
    STATE_HEATING,    // Нагрев до рабочей температуры
    STATE_SLEEP,      // Режим сна
    STATE_OFF         // Полное выключение (по таймауту)
} SystemState_t;

SystemState_t systemState = STATE_IDLE;

// === Таймеры ===
uint32_t lastControlMs = 0;
uint32_t lastTempReadMs = 0;
uint32_t lastActivityMs = 0;    // Последнее движение / нажатие
uint32_t lastDisplayMs = 0;

// === Измерения ===
float currentTemp = 0.0f;
float inputVoltage = 0.0f;
uint16_t adcTempRaw = 0;
uint16_t adcCurrRaw = 0;
uint16_t adcVinRaw = 0;

// === Функция калибровки температуры (кусочно-линейная) ===
float adcToTemperature(uint16_t adc) {
    const uint16_t* a = settings.data.calADC;
    const int16_t* t = settings.data.calTemp;
    
    if (adc <= a[0]) {
        // Экстраполяция вниз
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

// === Чтение ADC ===
void readAdc() {
    // Среднее по 8 выборкам для снижения шума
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
    
    // Температура через калибровку
    currentTemp = adcToTemperature(adcTempRaw);
    
    // Напряжение через делитель
    inputVoltage = (adcVinRaw / ADC_RESOLUTION) * ADC_VREF * VIN_DIVIDER_K;
}

// === Обработка датчика вибрации ===
bool readVibroSensor() {
    // LOW = паяльник лежит (нет вибрации)
    // HIGH = паяльник в руке (есть вибрация)
    // Фильтр: 3 последовательных чтения
    static uint8_t filter = 0xFF;
    filter = (filter << 1) | (digitalRead(PIN_VIBRO) ? 1 : 0);
    
    if (filter == 0x00) return false;   // Точно лежит
    if (filter == 0xFF) return true;    // Точно в руке
    return (filter & 0x0F) != 0;        // Большинство — в руке
}

// === Звуковой сигнал ===
void beep(uint16_t freq = BUZZER_FREQ_HZ, uint16_t ms = BUZZER_BEEP_MS) {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, freq, ms);
    }
}

// === Управление состоянием ===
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
            // PID работает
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

// === Управление нагревом ===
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
    
    // Защита от перегрева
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

// === Звуковая индикация достижения температуры ===
void checkTempReached() {
    static bool wasReached = false;
    static SystemState_t lastState = STATE_IDLE;
    
    float setpoint = (systemState == STATE_HEATING) ? settings.data.targetTemp : settings.data.sleepTemp;
    bool reached = (abs((int)currentTemp - (int)setpoint) < 5) && (systemState == STATE_HEATING || systemState == STATE_SLEEP);
    
    if (reached && !wasReached && lastState != systemState) {
        beep(2000, 150);
        delay(50);
        beep(2500, 150);
    }
    
    wasReached = reached;
    lastState = systemState;
}

// === SETUP ===
void setup() {
    // Критически важно: отключаем JTAG, чтобы PA15 работал как GPIO
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    
    // Инициализация зуммера
    pinMode(PIN_BUZZER, OUTPUT);
    
    // Загрузка настроек
    settings.begin();
    
    // Инициализация периферии
    buttons.begin();
    display.begin();
    display.setBrightness(settings.data.brightness);
    heater.begin();
    
    // Инициализация ADC
    analogReadResolution(12);
    pinMode(PIN_ADC_TEMP, INPUT_ANALOG);
    pinMode(PIN_ADC_CURR, INPUT_ANALOG);
    pinMode(PIN_ADC_VIN, INPUT_ANALOG);
    
    // Датчик вибрации
    pinMode(PIN_VIBRO, INPUT_PULLUP);
    
    // Меню
    menu.begin();
    menu.setTargetTemp(settings.data.targetTemp);
    
    // Стартовый сигнал
    beep(1000, 100);
    delay(50);
    beep(1500, 100);
    
    lastActivityMs = millis();
}

// === LOOP ===
void loop() {
    uint32_t now = millis();
    
    // Кнопки читаем всегда
    buttons.update();
    
    // Чтение температуры (реже, чтобы не греть жало током)
    if (now - lastTempReadMs >= TEMP_READ_MS) {
        lastTempReadMs = now;
        
        // На время измерения отключаем нагрев (чтобы не было наводок)
        uint16_t savedPower = heater.getPower();
        heater.off();
        delayMicroseconds(100);  // Пауза для затухания ЭМИ
        
        readAdc();
        
        // Восстанавливаем нагрев
        if (systemState != STATE_OFF && systemState != STATE_IDLE) {
            heater.setPower(savedPower);
        }
        
        menu.setCurrentTemp(currentTemp);
        menu.setVoltage(inputVoltage);
    }
    
    // Цикл управления (PID)
    if (now - lastControlMs >= CONTROL_LOOP_MS) {
        lastControlMs = now;
        
        updateStateMachine();
        updateHeater();
        checkTempReached();
    }
    
    // Обновление дисплея (~20 FPS)
    if (now - lastDisplayMs >= 50) {
        lastDisplayMs = now;
        menu.setTargetTemp(settings.data.targetTemp);
        menu.setSleeping(systemState == STATE_SLEEP);
        menu.update();
        menu.draw();
    }
}
