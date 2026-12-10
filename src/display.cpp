#include "display.h"
#include "pins.h"
#include "config.h"

/*
 * Дисплей ZT-N1: OLED 96x16 на контроллере SSD1312 (модуль NFP1312-33A).
 *
 * Причина ошибки сборки:
 *   у классов U8G2_* НЕ существует методов setDisplayHeight() и setCo() —
 *   их просто нет в API U8g2. Геометрия экрана задаётся по-другому:
 *     1) выбором драйвера (конструктора),
 *     2) размером буфера страниц (tile_buf_height) — это аналог высоты,
 *     3) адресным окном самого контроллера (Case/Row address, команды
 *        0x15/0x75) — это легальная замена "setCo(16)".
 *
 * Решение (без правки библиотеки):
 *   - Драйвер U8G2_SSD1306_128X32_UNIVISION_F_SW_I2C: Page Addressing Mode,
 *     последовательность инициализации совместима с SSD1312.
 *   - Буфер остаётся полным 128x32 (512 байт RAM), поэтому весь код
 *     menu.cpp/main.cpp, рисующий в x=0..95, y=0..15, не требует изменений.
 *   - На матрицу уходит только окно 96x16 со смещением колонок 16
 *     (команды 0x15/0x75), т.к. активная область SSD1312 центрирована
 *     в GRAM на 128 колонок.
 */

Display display;

Display::Display()
    : u8g2(U8G2_R0,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

// Адресное окно SSD1312: колонки [16..111], страницы [0..1]
void Display::configWindow() {
    static const uint8_t seq[] = {
        U8X8_START_TRANSFER(),
        U8X8_CAA(0x15, DISP_COL_OFFSET,
                 DISP_COL_OFFSET + DISP_VISIBLE_W - 1),    // Case (column) range
        U8X8_CAA(0x75, DISP_PAGE_OFFSET,
                 DISP_PAGE_OFFSET + DISP_BUF_TILES_Y - 1), // Row (page) range
        U8X8_END_TRANSFER(),
        U8X8_END()
    };
    u8x8_cad_SendSequence(u8g2.getU8x8(), const_cast<uint8_t*>(seq));
}

void Display::begin() {
    // Переназначаем аппаратный I2C-вывод на пины дисплея ZT-N1 (PB0/PB1),
    // если вдруг используется HW I2C; для SW_I2C задаётся в конструкторе.
    u8g2.setBusClock(400000);

    u8g2.begin();

    // === Аналог setDisplayHeight(16): на экран отправляем только 2 страницы ===
    u8g2.setBufferCurrTileRow(0);
    u8g2.getU8g2()->tile_buf_height = DISP_BUF_TILES_Y;

    // === Аналог setCo(16): адресное окно SSD1312 (колонки 16..111) ===
    configWindow();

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
    // Кадры всегда начинаем с нулевой страницы
    u8g2.setBufferCurrTileRow(0);
    u8g2.sendBuffer();
    // После вывода кадра драйвер переводит контроллер в Horizontal
    // addressing mode — восстанавливаем своё адресное окно.
    configWindow();
}
