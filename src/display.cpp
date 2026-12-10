#include "display.h"
#include "pins.h"
#include "config.h"

Display::Display() 
    : u8g2(U8G2_R0, 
           PIN_I2C_SCL, 
           PIN_I2C_SDA, 
           U8X8_PIN_NONE) {}

void Display::begin() {
    u8g2.begin();
    
    // Настраиваем дисплей на область 96x16
    // Смещение колонок: (128 - 96) / 2 = 16
    u8g2.setDisplayHeight(16);
    u8g2.setCo(16);  // Column offset
    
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
