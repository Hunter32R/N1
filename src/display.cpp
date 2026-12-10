#include "display.h"
#include "pins.h"
#include "config.h"

/*
 * Дисплей ZT-N1: OLED 96x16 на контроллере SSD1312 (модуль NFP1312-33A).
 *
 * Драйвер U8g2: U8G2_SSD1306_128X32_UNIVISION_F_SW_I2C
 *   - Page Addressing Mode, последовательность инициализации совместима
 *     с SSD1312; полнофреймовый буфер 128x32 (512 байт RAM).
 *
 * Причина артефактов ("половина экрана в шуме, вторая половина пуста"):
 *   1) Панель 96x16 подключена к ПЕРВЫМ 96 колонкам GRAM (смещение = 0),
 *      а не центрирована. Прошлый вариант сдвигал окно на 16 колонок —
 *      из-за этого начало каждой строки терялось, а картинка сдвигалась.
 *   2) Ручное адресное окно (команды 0x15/0x75) конфликтовало со служебной
 *      функцией u8g2_DrawHVLine(), которую U8g2 вызывает для каждой линии
 *      кадра (горизонтальные линии текста!) — она переводит SSD13xx в
 *      Horizontal addressing mode, после чего страница переключается
 *      неверно и часть кадров уходила в невидимую область GRAM
 *      ("пустая половина").
 *
 * Решение: НЕ трогать внутреннее состояние драйвера (никаких
 * tile_buf_height / адресных окон). Вместо этого отправлять на матрицу
 * только видимые страницы вручную: u8x8_SetPageStart() + u8x8_WriteBuf()
 * построчно. Буфер u8g2 остаётся 128x32, поэтому весь код рисования
 * (menu.cpp/main.cpp, x=0..95, y=0..15) не требует изменений.
 */

Display display;

Display::Display()
    : u8g2(U8G2_R0,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

void Display::applyOrientation() {
    // Панель NFP1312-33A на ZT-N1 смонтирована зеркально относительно
    // стандартной инициализации UNIVISION-драйвера (0xA1 + 0xC8):
    // картинка выходила вверх ногами и справа налево. Инвертируем обе оси.
    // Команды шлём напрямую в обход flip0/flip1-последовательностей
    // драйвера, чтобы они не были перезаписаны при последующих вызовах.
    u8x8_t* u8x8 = u8g2.getU8x8();
    u8x8_cad_StartTransfer(u8x8);
    u8x8_cad_SendCmd(u8x8, DISP_SEG_REMAP_CMD);  // сегменты: обратный порядок
    u8x8_cad_SendCmd(u8x8, DISP_COM_SCAN_CMD);   // COM: прямой порядок сканирования
    u8x8_cad_EndTransfer(u8x8);
}

void Display::begin() {
    u8g2.setBusClock(400000);

    // begin() инициализирует контроллер SSD1312 и оставляет его выключенным.
    u8g2.begin();

    applyOrientation();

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
    u8x8_t* u8x8 = u8g2.getU8x8();
    // Буфер u8g2: tile-major, строка = 128 байт (tile_width драйвера).
    uint8_t* buf = u8g2.getBufferPtr();
    const uint8_t srcStride = u8x8->display_info->tile_width;   // 16
    // Отправляем на матрицу только видимые страницы (0..1) и только
    // первые 96 колонок (12 тайлов), по одной странице за transfer —
    // именно так SSD13xx гарантированно принимает весь кадр.
    for (uint8_t page = 0; page < DISP_BUF_TILES_Y; ++page) {
        u8x8_DrawTile(u8x8, DISP_COL_OFFSET / 8, DISP_PAGE_OFFSET + page,
                      DISP_VISIBLE_TILES_X,
                      buf + (uint16_t)page * srcStride);
    }
    u8x8_RefreshDisplay(u8x8);
}
