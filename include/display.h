#pragma once
#include <Arduino.h>
#include "display_hw.h"

class Display {
public:
    Display();
    void begin();
    void setBrightness(uint8_t b);
    void clear();
    void update();

    // Реальные размеры видимой области экрана (96x16)
    uint8_t getWidth() const { return DISP_VISIBLE_W; }
    uint8_t getHeight() const { return DISP_VISIBLE_H; }

    DisplayU8G2& getU8g2() { return u8g2; }

private:
    void configWindow();  // SSD1312: окно 96x16 внутри GRAM 128x32

    DisplayU8G2 u8g2;
};

extern Display display;
