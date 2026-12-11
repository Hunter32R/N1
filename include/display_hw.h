#pragma once
/*
 * display_hw.h — конфигурация OLED модуля ZT-N1.
 *
 * Панель: TOX091TSWIG02 (FPC NFP1312-33A), 128x32, контроллер SSD1312.
 *   • 128 колонок x 32 строки, шаг пикселя 0.175 мм, активная область
 *     22.38 x 5.58 мм;
 *   • инициализация — из спецификации панели (раздел 4.4): mux 0x1F,
 *     display offset 0x10 (стекло подключено к COM16..COM47), 0xA1/0xC8,
 *     COM pins 0x10, page addressing mode 0x20/0x02;
 *     (A0/C0 на этом стекле гасят экран, поэтому ориентация — 0xA1/0xC8,
 *     а вертикальное отражение компенсируется в Display::update());
 *   • кадровый буфер — 4 страницы по 128 байт (512 байт);
 *   • транспорт I2C — собственный быстрый bit-bang на BSRR (SCL=PB0,
 *     SDA=PB1). Штатный software-I2C U8g2 на этой плате слишком медленный:
 *     за один кадр он блокировал цикл на десятки миллисекунд, из-за чего
 *     кнопки «проглатывались» (срабатывание примерно 1 из 10).
 *
 * Первые ~4 колонки панели повреждены (перегрев) и уходят под рамку,
 * поэтому при выводе весь кадр сдвигается вправо на DISP_X_MARGIN.
 */

#include <U8g2lib.h>

// Байтовый callback U8g2 поверх быстрого bit-bang I2C (src/display.cpp).
uint8_t u8x8_byte_bb_i2c(u8x8_t *u8x8, uint8_t msg,
                         uint8_t arg_int, void *arg_ptr);

// U8g2 с драйвером 128x32 UNIVISION (SSD1312-совместимый) и нашим
// bit-bang транспортом вместо медленного software-I2C.
class U8G2_SSD1306_128X32_UNIVISION_F_BB_I2C : public U8G2 {
public:
    U8G2_SSD1306_128X32_UNIVISION_F_BB_I2C(const u8g2_cb_t *rotation)
        : U8G2() {
        u8g2_Setup_ssd1306_i2c_128x32_univision_f(&u8g2, rotation,
                                                  u8x8_byte_bb_i2c,
                                                  u8x8_gpio_and_delay_arduino);
    }
};

// 128x32, полный кадровый буфер (4 страницы x 128 байт).
typedef U8G2_SSD1306_128X32_UNIVISION_F_BB_I2C DisplayU8G2;

// Ориентация задаётся железом (0xA1 + 0xC8), программный поворот не нужен.
#define DISP_ROTATION        U8G2_R0

// === Габариты видимой области панели ===
#define DISP_VISIBLE_W       128  // видимая область по X
#define DISP_VISIBLE_H       32   // видимая область по Y

// Левый отступ: первые ~4 колонки уходят под рамку и повреждены
// (перегрев), поэтому кадр сдвигается вправо на 6 px.
// Сдвиг делается в Display::update() без изменения координат в UI.
#define DISP_X_MARGIN        6

// Полезная ширина кадра. Всё, что рисуется правее DISP_CONTENT_W,
// на экран не попадает (последние 6 колонок буфера обрезаются сдвигом).
#define DISP_CONTENT_W       (DISP_VISIBLE_W - DISP_X_MARGIN)   // 122
#define DISP_RIGHT           DISP_CONTENT_W
#define DISP_TEXT_RIGHT      (DISP_RIGHT - 2)                  // 120

// Базовые линии четырёх строк текста (шрифт 5x7) в пределах 32 px.
#define DISP_LINE1_BASELINE  7
#define DISP_LINE2_BASELINE  15
#define DISP_LINE3_BASELINE  23
#define DISP_LINE4_BASELINE  31

// Количество строк списка меню (по 8 px).
#define DISP_LIST_ROWS       (DISP_VISIBLE_H / 8)               // 4
