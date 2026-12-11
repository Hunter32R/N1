#pragma once
#include <Arduino.h>

class Heater {
public:
    Heater();
    void begin();
    void setPower(uint16_t duty);
    void off();
    // Кратковременно отключает выход, не меняя запомненную мощность
    // (нужно на время замера температуры).
    void pauseOutput();
    void resumeOutput();
    // Кратковременно включает ключ на 100% (замер тока при выключенном
    // на время замера температуры нагреве).
    void forceOn();
    uint16_t getPower() const { return currentDuty; }
    
private:
    uint16_t currentDuty;
};

extern Heater heater;
