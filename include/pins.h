#pragma once
#include <Arduino.h>

// === Кнопки (при нажатии подают +3.3V через общий резистор 1кОм) ===
// Нумерация — по плате: кнопка 1 заведена на PB9, кнопка 3 — на PB4
// (раньше в этом файле PB4/PB9 были названы наоборот).
#define PIN_BTN1        PB9     // Кнопка 1: меньше / -
#define PIN_BTN2        PB8     // Кнопка 2: больше / +
#define PIN_BTN3        PB4     // Кнопка 3: Enter / Menu

// === Датчик вибрации (замыкается на GND при вибрации) ===
#define PIN_VIBRO       PA15    // LOW = вибрация (паяльник в руке)

// === Зуммер ===
#define PIN_BUZZER      PA7

// === Силовой ключ (нагрев) ===
#define PIN_HEATER      PA1     // PWM через TIM2_CH2

// === Аналоговые входы ===
#define PIN_ADC_TEMP    PA2     // Температура жала (с ОУ)
#define PIN_ADC_CURR    PA3     // Ток через жало (с ОУ)
#define PIN_ADC_VIN     PA5     // Входное напряжение (делитель 200к/20к)

// === I2C дисплей (Software, PB0/PB1 не аппаратные I2C) ===
#define PIN_I2C_SCL     PB0
#define PIN_I2C_SDA     PB1

// === Параметры делителя напряжения ===
#define VIN_DIVIDER_R1  200000.0f
#define VIN_DIVIDER_R2  20000.0f
#define VIN_DIVIDER_K   ((VIN_DIVIDER_R1 + VIN_DIVIDER_R2) / VIN_DIVIDER_R2)  // 11.0

// === ADC (имя ADC_RESOLUTION занято фреймворком) ===
#define ADC_MAX_VALUE   4095.0f
#define ADC_VREF        3.3f
