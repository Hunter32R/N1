#include "heater.h"
#include "pins.h"
#include "config.h"

Heater heater;

Heater::Heater() : currentDuty(0) {}

void Heater::begin() {
    // Настраиваем PWM на PA1 (TIM2_CH2)
    // В STM32duino используем analogWrite с настройкой частоты
    pinMode(PIN_HEATER, PWM);
    
    // PA15 требует отключения JTAG для использования как GPIO
    // STM32duino делает это автоматически при pinMode, но для надёжности:
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
    
    // Частота PWM
    analogWriteFrequency(HEATER_PWM_FREQ);
    analogWriteResolution(10);  // 0..1023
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
