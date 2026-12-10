#pragma once
#include <Arduino.h>
#include <U8g2lib.h>

class Display {
public:
    Display();
    void begin();
    void setBrightness(uint8_t b);
    void clear();
    void update();
    
    U8G2_SSD1312_128X32_1_SW_I2C& getU8g2() { return u8g2; }
    
private:
    // Software I2C, без аппаратного буфера (1 = без буфера)
    U8G2_SSD1312_128X32_1_SW_I2C u8g2;
};

extern Display display;
