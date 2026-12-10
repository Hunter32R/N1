#include "display.h"
#include "pins.h"
#include "config.h"

Display display;

Display::Display() 
    : u8g2(U8G2_R0, 
           /* clock=*/ PIN_I2C_SCL, 
           /* data=*/ PIN_I2C_SDA, 
           /* reset=*/ U8X8_PIN_NONE) {}

void Display::begin() {
    u8g2.begin();
    u8g2.setFont(u8g2_font_6x10_tr);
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
