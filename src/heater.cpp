#include "heater.h"
#include "pins.h"
#include "config.h"

Heater heater;

Heater::Heater() : currentDuty(0) {}

void Heater::begin() {
    // В STM32duino НЕ НУЖНО вызывать pinMode(pin, PWM) — такого режима нет.
    // analogWrite() сам настроит пин и таймер при первом вызове.
    
    // Отключаем JTAG, чтобы PA15 и PA1 работали как GPIO
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    
    // Задаём разрешение ШИМ (10 бит = 0..1023)
    analogWriteResolution(10);
    
    // Частота PWM — в STM32duino функция называется analogWriteFrequency
    // Вызывается ДО первого analogWrite
    analogWriteFrequency(HEATER_PWM_FREQ);
    
    // Первичное выключение
    off();
}

void Heater::setPower(uint16_t duty) {
    if (duty > 999) duty = 999;
    currentDuty = duty;
    // Преобразуем 0..999 в 0..1023
    uint16_t pwm = (uint32_t)duty * 1023 / 999;
    analogWrite(PIN_HEATER, pwm);
}

void Heater::off() {
    currentDuty = 0;
    analogWrite(PIN_HEATER, 0);
}
