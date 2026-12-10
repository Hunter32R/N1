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
// Замена несуществующего setCo(16): применяется командами 0x15/0x75 в begin().
#ifndef DISP_COL_OFFSET
#define DISP_COL_OFFSET   ((DISP_RAM_WIDTH - DISP_VISIBLE_W) / 2)  // = 16
#endif
#ifndef DISP_PAGE_OFFSET
#define DISP_PAGE_OFFSET    0     // стартовая страница (y = page*8)
#endif

// Число страниц буфера, реально отображаемых на матрице
#define DISP_BUF_TILES_Y    (DISP_VISIBLE_H / 8)          // = 2

// Базовые линии двух строк текста (шрифт 5x7 / 4x6)
#define DISP_LINE1_BASELINE  7
#define DISP_LINE2_BASELINE  15
