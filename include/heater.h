#pragma once
#include <Arduino.h>

class Heater {
public:
    Heater();
    void begin();
    void setPower(uint16_t duty);   // 0..999
    void off();
    uint16_t getPower() const { return currentDuty; }
    
private:
    uint16_t currentDuty;
};

extern Heater heater;
