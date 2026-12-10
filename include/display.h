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
    
    // Изменён тип на 96x16
    U8G2_SSD1306_96X16_1_SW_I2C& getU8g2() { return u8g2; }
    
private:
    // Было: U8G2_SSD1312_128X32_1_SW_I2C
    U8G2_SSD1306_96X16_1_SW_I2C u8g2;
};

extern Display display;
