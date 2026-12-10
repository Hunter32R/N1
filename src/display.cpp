#include "display.h"
#include "pins.h"
#include "config.h"

/*
 * Дисплей ZT-N1: панель 96x16 (SSD1312 / NFP1312-33A).
 *
 * Используется драйвер U8G2_SSD1306_128X32_UNIVISION_F_SW_I2C:
 *   - его init-последовательность (mux 0x1F, 0xA1/0xC8, COM 0x02,
 *     vcomh 0x40) побайтово совпадает с рабочей вендорской прошивкой
 *     и гарантированно зажигает эту панель;
 *   - буфер 128x32 (512 байт), но рисуем мы только в x=0..95, y=0..15,
 *     т.е. в верхнем левом углу — именно эта область видна на стекле.
 *
 * Раньше вывод кадра делался вручную через u8x8_DrawTile с неверным
 * шагом страницы (buf + page*16 вместо buf + page*128) — из-за этого
 * вторая половина кадра уезжала/«переворачивалась». Теперь используется
 * штатный u8g2.sendBuffer(), который считает адреса корректно.
 */

Display display;

Display::Display()
    : u8g2(DISP_ROTATION,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

void Display::begin() {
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
    // Корректный вывод всего буфера 128x32; на стекле виден верхний
    // левый угол 96x16, где и нарисован интерфейс.
    u8g2.sendBuffer();
}
