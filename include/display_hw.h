#pragma once
/*
 * display_hw.h — конфигурация OLED модуля ZT-N1 (96x16, контроллер SSD1312,
 * part number NFP1312-33A).
 *
 * U8g2 НЕ имеет методов setDisplayHeight() / setCo(): их нет в API библиотеки.
 * Геометрия задаётся:
 *   1) выбором драйвера (конструктора U8G2_*),
 *   2) адресным окном контроллера (Case/Row address для SSD13xx),
 *   3) параметрами буфера u8g2 (tile_buf_height) и clip-окном.
 */

#include <U8g2lib.h>

// === Драйвер U8g2 для этого модуля ===
// SSD1306 128x32 "UNIVISION": Page Addressing Mode + аппаратный сброс не нужен,
// последовательность инициализации совместима с SSD1312 (NFP1312-33A).
// Полнофреймовый буфер F => 512 байт RAM (STM32F103CB имеет 20К — помещается).
typedef U8G2_SSD1306_128X32_UNIVISION_F_SW_I2C DisplayU8G2;

// === Габариты ===
#define DISP_TILES_X        16    // tile_width из драйвера (128 px / 8)
#define DISP_TILES_Y        4     // tile_height из драйвера (32 px / 8)
#define DISP_RAM_WIDTH      128   // столбцов GRAM у SSD1312
#define DISP_RAM_HEIGHT     32    // строк GRAM
#define DISP_VISIBLE_W       96   // видимая область по X
#define DISP_VISIBLE_H       16   // видимая область по Y (2 страницы)

// Смещение видимой области внутри GRAM.
// NFP1312-33A: панель 96x16 подключена к первым 96 колонкам и первым
// двум страницам GRAM (GRAM шире панели, остаток — невидимые "мёртвые"
// колонки справа). Поэтому смещение колонок = 0. Именно ненулевой
// сдвиг (раньше было 16) и был причиной артефактов на одной половине
// и пустой второй половины экрана.
#ifndef DISP_COL_OFFSET
#define DISP_COL_OFFSET   0
#endif
#ifndef DISP_PAGE_OFFSET
#define DISP_PAGE_OFFSET    0     // стартовая страница (y = page*8)
#endif

// Ориентация панели NFP1312-33A на плате ZT-N1:
//   0xA0/0xA1 — сегменты (колонки), 0xC0/0xC8 — COM (строки).
// Панель физически смонтирована "вверх ногами" относительно стандартной
// инициализации UNIVISION-драйвера (0xA1 + 0xC8), поэтому инвертируем
// обе оси (это эквивалентно повороту на 180°): текст читается слева
// направо и не перевёрнут.
#ifndef DISP_SEG_REMAP_CMD
#define DISP_SEG_REMAP_CMD  0x0a0
#endif
#ifndef DISP_COM_SCAN_CMD
#define DISP_COM_SCAN_CMD   0x0c0
#endif

// Число страниц буфера, реально отображаемых на матрице
#define DISP_BUF_TILES_Y    (DISP_VISIBLE_H / 8)          // = 2

// Видимая ширина в тайлах (байтовых колонках): 96 px / 8 = 12
#define DISP_VISIBLE_TILES_X (DISP_VISIBLE_W / 8)         // = 12

// Базовые линии двух строк текста (шрифт 5x7 / 4x6)
#define DISP_LINE1_BASELINE  7
#define DISP_LINE2_BASELINE  15
