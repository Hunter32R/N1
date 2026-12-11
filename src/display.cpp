#include "display.h"
#include "pins.h"
#include "config.h"

#include <string.h>

/*
 * Дисплей ZT-N1: OLED 128x32 на SSD1312 (панель TOX091TSWIG02 / NFP1312-33A).
 *
 * Используем штатный драйвер U8G2_SSD1306_128X32_UNIVISION_F_SW_I2C:
 * его init-последовательность (mux 0x1F, 0xA1/0xC8, COM 0x02, vcomh 0x40)
 * побайтово совпадает с рабочей вендорской прошивкой и гарантированно
 * зажигает эту панель.
 *
 * Вывод кадра — вручную, чтобы сдвинуть изображение вправо на
 * DISP_X_MARGIN (первые колонки панели повреждены) без изменения
 * координат во всём UI-коде.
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

    // begin() поднимает I2C и шлёт вендорский init 128x32.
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
    // Буфер U8g2: 4 страницы по 128 байт, байт = колонка, бит = строка.
    // Сдвигаем кадр вправо на DISP_X_MARGIN и выводим вручную.
    const uint8_t *src = u8g2.getBufferPtr();
    uint8_t out[DISP_VISIBLE_W];
    u8x8_t *u8x8 = u8g2.getU8x8();

    for (uint8_t page = 0; page < DISP_VISIBLE_H / 8; page++) {
        memset(out, 0, sizeof(out));
        memcpy(out + DISP_X_MARGIN, src + page * DISP_VISIBLE_W,
               DISP_CONTENT_W);

        u8x8_cad_StartTransfer(u8x8);
        u8x8_cad_SendCmd(u8x8, 0x010);          // column address high = 0
        u8x8_cad_SendCmd(u8x8, 0x000);          // column address low  = 0
        u8x8_cad_SendCmd(u8x8, 0x0b0 | page);   // page address
        u8x8_cad_SendData(u8x8, DISP_VISIBLE_W, out);
        u8x8_cad_EndTransfer(u8x8);
    }
}
