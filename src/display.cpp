#include "display.h"
#include "pins.h"
#include "config.h"

// Конструктор: класс теперь 96x16
Display::Display() 
    : u8g2(U8G2_R0, 
           /* clock=*/ PIN_I2C_SCL, 
           /* data=*/  PIN_I2C_SDA, 
           /* reset=*/ U8X8_PIN_NONE) {}

void Display::begin() {
    u8g2.begin();
    // Шрифт чуть меньше, чтобы влезал в 96 пикселей по ширине
    u8g2.setFont(u8g2_font_5x7_tr);
    setBrightness(200);
}

void Display::setBrightness(uint8_t b) {
    u8g2.setContrast(b);
}

void Display::clear() {
    u8g2.clearBuffer();
}

void Display::update() {
    u8g2.sendBuffer();
}
