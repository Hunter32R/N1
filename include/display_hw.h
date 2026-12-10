#pragma once
/*
 * display_hw.h — конфигурация OLED модуля ZT-N1 (96x16, контроллер
 * SSD1312 / NFP1312-33A).
 *
 * SSD1312 команд-совместим с SSD1306. Для панели 96x16 используется
 * геометрия штатного драйвера U8g2 96x16 (SSD1306_96X16_ER):
 *   mux = 0x0F (16 строк), display offset = 0, COM pins = 0x02,
 *   12x2 тайла, полный буфер 192 байта.
 *
 * ВАЖНО: транспорт I2C — собственный bit-bang (u8x8_byte_bb_i2c),
 * полностью повторяющий рабочий вендорский код (открытый сток на PB0/PB1,
 * BSRR-подобная установка уровня через Arduino OUTPUT_OPEN_DRAIN).
 * Штатный software-I2C из U8g2 на этой плате не «поднимает» шину —
 * из-за этого экран был полностью пустым. Поэтому байтовый callback
 * U8g2 заменён на проверенный bit-bang.
 */

#include <U8g2lib.h>

// Байтовый callback U8g2 поверх собственного bit-bang I2C.
// Определён в src/display.cpp.
uint8_t u8x8_byte_bb_i2c(u8x8_t *u8x8, uint8_t msg,
                         uint8_t arg_int, void *arg_ptr);

// Класс U8g2 с драйвером 96x16 (SSD1312-совместимый) и bit-bang I2C.
class U8G2_SSD1306_96X16_ER_F_BB_I2C : public U8G2 {
public:
    U8G2_SSD1306_96X16_ER_F_BB_I2C(const u8g2_cb_t *rotation) : U8G2() {
        u8g2_Setup_ssd1306_i2c_96x16_er_f(&u8g2, rotation,
                                         u8x8_byte_bb_i2c,
                                         u8x8_gpio_and_delay_arduino);
    }
};

typedef U8G2_SSD1306_96X16_ER_F_BB_I2C DisplayU8G2;

// Ориентация панели. В рабочей вендорской прошивке используется A1+C8
// (нормальная ориентация) => U8G2_R0.
// Если изображение окажется перевёрнутым — заменить на U8G2_R2.
#define DISP_ROTATION        U8G2_R0

// === Габариты панели ===
#define DISP_VISIBLE_W       96   // видимая область по X
#define DISP_VISIBLE_H       16   // видимая область по Y

// Базовые линии двух строк текста (шрифты 5x7 / 4x6) внутри 16 px:
// строка 1 занимает y=1..7, строка 2 — y=9..15.
#define DISP_LINE1_BASELINE  7
#define DISP_LINE2_BASELINE  15
