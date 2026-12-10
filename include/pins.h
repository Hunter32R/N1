#pragma once
#include <Arduino.h>

// === Кнопки (замыкаются на GND, подтяжка внутренняя) ===
#define PIN_BTN1        PB4     // Вверх / +
#define PIN_BTN2        PB8     // Вниз / -
#define PIN_BTN3        PB9     // Enter / Menu

// === Датчик вибрации (замыкается на GND при отсутствии движения) ===
#define PIN_VIBRO       PA15    // LOW = нет вибрации (паяльник лежит)

// === Зуммер ===
#define PIN_BUZZER      PA7

// === Силовой ключ (нагрев) ===
#define PIN_HEATER      PA1     // PWM через TIM2_CH2

// === Аналоговые входы ===
#define PIN_ADC_TEMP    PA2     // Температура жала (с ОУ)
#define PIN_ADC_CURR    PA3     // Ток через жало (с ОУ)
#define PIN_ADC_VIN     PA5     // Входное напряжение (делитель 200к/20к)

// === I2C дисплей (Software, т.к. PB0/PB1 не аппаратные I2C) ===
#define PIN_I2C_SCL     PB0
#define PIN_I2C_SDA     PB1

// === Параметры делителя напряжения ===
#define VIN_DIVIDER_R1  200000.0f   // Верхнее плечо
#define VIN_DIVIDER_R2  20000.0f    // Нижнее плечо
#define VIN_DIVIDER_K   ((VIN_DIVIDER_R1 + VIN_DIVIDER_R2) / VIN_DIVIDER_R2)  // 11.0

// === ADC ===
#define ADC_MAX_VALUE   4095.0f
#define ADC_VREF        3.3f
