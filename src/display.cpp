#include "display.h"
#include "pins.h"
#include "config.h"

/*
 * Дисплей ZT-N1: OLED 96x16 на SSD1312 (панель TOX069TSWIG02).
 *
 * Геометрию и буфер берём у штатного драйвера U8g2
 * U8G2_SSD1306_96X16_ER_F_SW_I2C (96x16, 12x2 тайла, 192 байта RAM).
 *
 * Его собственная инициализация рассчитана на панели EastRising:
 *   mux 0x0F, display offset 0x00, COM scan 0xC8, COM pins 0x02.
 * Для нашей панели это неверно:
 *   • offset 0x00 ставит окно на COM0..15, а стекло подключено
 *     к COM24..COM39 → экран остаётся тёмным;
 *   • 0xC8 переворачивает изображение сверху-вниз.
 * Именно поэтому 96x16-инициализация давала пустой экран, а
 * 128x32-инициализация (mux 32, offset 0) зажигала только те 8 строк,
 * которые попадали на COM24..COM31, да ещё и перевёрнутыми.
 *
 * Сразу после u8g2.begin() отправляем инициализацию из спецификации
 * панели (раздел 4.4):
 *   mux 0x0F, offset 0x28 (COM24..), start line 0, A1, C0,
 *   COM pins 0x10, precharge 0x22, vcomh 0x20.
 * Charge pump оставляем 0x14 — именно с этим значением дисплей уже
 * стабильно работал на плате ZT-N1.
 *
 * После настройки кадр выводится штатным u8g2.sendBuffer().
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

Display::Display()
    : u8g2(DISP_ROTATION,
           PIN_I2C_SCL,
           PIN_I2C_SDA,
           U8X8_PIN_NONE) {}

void Display::begin() {
    // 400 кГц — режим, на котором дисплей уже работал в этой прошивке.
    u8g2.setBusClock(400000);

    // begin() поднимает I2C, шлёт базовый init и очищает RAM.
    u8g2.begin();

    // Переинициализация под реальную панель (mux/offset/orientation).
    u8x8_cad_SendSequence(u8g2.getU8x8(), display_fix_seq);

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
    // Штатный вывод всего буфера 96x16 (2 страницы) с корректными адресами.
    u8g2.sendBuffer();
}
