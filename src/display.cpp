#include "display.h"
#include "pins.h"
#include "config.h"

/*
 * Дисплей ZT-N1: OLED 96x16 на контроллере SSD1312 (NFP1312-33A).
 *
 * Драйвер: U8G2_SSD1306_96X16_ER_F_SW_I2C — штатный драйвер U8g2 для
 * панели 96x16 (SSD1312 команд-совместим с SSD1306). Геометрия:
 * mux = 16, display offset = 0, 12x2 тайла, полный буфер.
 *
 * Ориентация задаётся DISP_ROTATION в display_hw.h (по умолчанию R0,
 * как в рабочей вендорской прошивке: A1+C8).
 */

Display display;

Display::Display()
    : u8g2(DISP_ROTATION,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

void Display::begin() {
    // 400 кГц — режим, на котором дисплей уже работал в этой прошивке.
    u8g2.setBusClock(400000);

    // begin() инициализирует контроллер, очищает буфер и включает дисплей.
    u8g2.begin();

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
    // Полный кадр 96x16 (2 страницы по 12 тайлов).
    u8g2.sendBuffer();
}
