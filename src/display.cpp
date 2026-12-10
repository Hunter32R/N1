#include "display.h"
#include "pins.h"
#include "config.h"

#include <string.h>

/*
 * Дисплей ZT-N1: OLED 96x16 на SSD1312 (панель TOX069TSWIG02).
 *
 * Геометрию и буфер берём у штатного драйвера U8g2
 * U8G2_SSD1306_96X16_ER_F_SW_I2C (96x16, 12x2 тайла, 192 байта RAM).
 *
 * Его собственная инициализация рассчитана на панели EastRising
 * (mux 0x0F, offset 0x00, COM scan 0xC8) и для нашей панели неверна:
 *   • offset 0x00 ставит окно на COM0..15, а стекло подключено
 *     к COM24..COM39 → экран тёмный;
 *   • 0xC8 переворачивает изображение сверху-вниз.
 *
 * После u8g2.begin() отправляем инициализацию из спецификации панели
 * (раздел 4.4): mux 0x0F, offset 0x28 (COM24..), A1, C0,
 * COM pins 0x10, precharge 0x22, vcomh 0x20.
 * Charge pump оставляем 0x14 — с ним дисплей стабильно работал на ZT-N1.
 *
 * Дополнительно:
 *   • Контроллер имеет 128 сегментов, из них стекло использует 96.
 *     Неиспользуемые колонки 96..127 видны в окне и показывают мусор,
 *     поэтому после init обнуляем все 128 колонок (display_clear_wide).
 *   • Первые ~4 колонки панели повреждены/скрыты рамкой, поэтому кадр
 *     сдвигается вправо на DISP_X_MARGIN при выводе.
 */

Display display;

static const uint8_t display_fix_seq[] = {
    U8X8_START_TRANSFER(),

    U8X8_C(0x0ae),                  /* display off                      */
    U8X8_CA(0x0d5, 0x080),          /* clock divide / osc frequency     */
    U8X8_CA(0x0a8, 0x00f),          /* multiplex ratio = 1/16           */
    U8X8_CA(0x0d3, DISP_OFFSET),    /* display offset: COM24..COM39     */
    U8X8_C(0x040),                  /* display start line 0             */
    U8X8_C(0x0a1),                  /* segment remap (спека панели)     */
    U8X8_C(0x0c0),                  /* COM scan normal (не 0xC8!)       */
    U8X8_CA(0x0da, 0x010),          /* COM pins: alternative layout     */
    U8X8_CA(0x081, 0x02f),          /* contrast (ниже переопределяется) */
    U8X8_CA(0x0d9, 0x022),          /* pre-charge period                */
    U8X8_CA(0x0db, 0x020),          /* VCOMH deselect level             */
    U8X8_CA(0x08d, 0x014),          /* charge pump (рабочее значение)   */
    U8X8_C(0x0a4),                  /* output RAM to display            */
    U8X8_C(0x0a6),                  /* normal (not inverted) display    */
    U8X8_C(0x0af),                  /* display on                       */

    U8X8_END_TRANSFER(),
    U8X8_END()
};

/* Обнуляем все 128 колонок контроллера (2 страницы).
 * U8g2 чистит только свои 96 колонок, а сегменты 96..127 остаются
 * с power-on мусором и видны справа в окне панели. */
static void display_clear_wide(U8G2 &g) {
    static uint8_t zeros[DISP_CTRL_COLS];

    u8x8_t *u8x8 = g.getU8x8();
    for (uint8_t page = 0; page < DISP_VISIBLE_H / 8; page++) {
        u8x8_cad_StartTransfer(u8x8);
        u8x8_cad_SendCmd(u8x8, 0x010);          // column address high = 0
        u8x8_cad_SendCmd(u8x8, 0x000);          // column address low  = 0
        u8x8_cad_SendCmd(u8x8, 0x0b0 | page);   // page address
        u8x8_cad_SendData(u8x8, DISP_CTRL_COLS, zeros);
        u8x8_cad_EndTransfer(u8x8);
    }
}

Display::Display()
    : u8g2(DISP_ROTATION,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

void Display::begin() {
    // 400 кГц — режим, на котором дисплей уже работал в этой прошивке.
    u8g2.setBusClock(400000);

    // begin() поднимает I2C, шлёт базовый init и очищает свои 96 колонок.
    u8g2.begin();

    // Переинициализация под реальную панель (mux/offset/orientation).
    u8x8_cad_SendSequence(u8g2.getU8x8(), display_fix_seq);

    // Убираем мусор в неиспользуемых сегментах 96..127.
    display_clear_wide(u8g2);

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
    // Буфер U8g2: 2 страницы по 96 байт, байт = колонка, бит = строка.
    // Сдвигаем кадр вправо на DISP_X_MARGIN и выводим вручную,
    // чтобы не менять координаты во всём UI-коде.
    const uint8_t *src = u8g2.getBufferPtr();
    uint8_t out[DISP_VISIBLE_W];
    u8x8_t *u8x8 = u8g2.getU8x8();

    for (uint8_t page = 0; page < DISP_VISIBLE_H / 8; page++) {
        memset(out, 0, sizeof(out));
        memcpy(out + DISP_X_MARGIN, src + page * DISP_VISIBLE_W,
               DISP_VISIBLE_W - DISP_X_MARGIN);

        u8x8_cad_StartTransfer(u8x8);
        u8x8_cad_SendCmd(u8x8, 0x010);              // column address high = 0
        u8x8_cad_SendCmd(u8x8, 0x000);              // column address low  = 0
        u8x8_cad_SendCmd(u8x8, 0x0b0 | page);       // page address
        u8x8_cad_SendData(u8x8, DISP_VISIBLE_W, out);
        u8x8_cad_EndTransfer(u8x8);
    }
}
