#include "heater.h"
#include "pins.h"
#include "config.h"

Heater heater;

Heater::Heater() : currentDuty(0) {}

void Heater::begin() {
    // Отключаем JTAG, чтобы PA15, PA1 работали как GPIO
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    
    analogWriteResolution(10);
    analogWriteFrequency(HEATER_PWM_FREQ);
    off();
}

void Heater::setPower(uint16_t duty) {
    if (duty > 999) duty = 999;
    currentDuty = duty;
    uint16_t pwm = (uint32_t)duty * 1023 / 999;
    analogWrite(PIN_HEATER, pwm);
}

void Heater::pauseOutput() {
    analogWrite(PIN_HEATER, 0);
}

void Heater::resumeOutput() {
    if (currentDuty) analogWrite(PIN_HEATER, (uint32_t)currentDuty * 1023 / 999);
}

void Heater::forceOn() {
    analogWrite(PIN_HEATER, 1023);
}

void Heater::off() {
    currentDuty = 0;
    analogWrite(PIN_HEATER, 0);
}
