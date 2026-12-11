#include "display.h"
#include "pins.h"
#include "config.h"

#include <string.h>

/*
 * Дисплей ZT-N1: OLED 128x32 на SSD1312 (панель TOX091TSWIG02 / NFP1312-33A).
 *
 * Инициализация — из спецификации панели (раздел 4.4, actual application
 * example): mux 0x1F (1/32), display offset 0x10 (COM16..COM47),
 * segment remap A1, COM scan C8, COM pins 0x10 (alternative),
 * page addressing mode (0x20 0x02), precharge 0x22, vcomh 0x30.
 *
 * Важно: на этой панели менять A1/C8 на A0/C0 нельзя — при прямом
 * COM-сканировании активные COM0..31 не подключены к стеклу и экран
 * полностью гаснет. Поэтому направления оставлены как в спеке (A1+C8),
 * а вертикальное отражение, которое даёт эта пара, компенсируется
 * программно при выводе кадра (строки идут в обратном порядке).
 *
 * Транспорт — свой bit-bang I2C на BSRR: штатный software-I2C U8g2
 * блокировал главный цикл на десятки миллисекунд, и кнопки не успевали
 * опрашиваться. Здесь передача кадра занимает единицы миллисекунд.
 */

Display display;

/* ───────────────── быстрый bit-bang I2C (PB0=SCL, PB1=SDA) ───────────────── */

#define SCL_HI()   (GPIOB->BSRR = (1u << 0))
#define SCL_LO()   (GPIOB->BSRR = (1u << 16))
#define SDA_HI()   (GPIOB->BSRR = (1u << 1))
#define SDA_LO()   (GPIOB->BSRR = (1u << 17))

/*
 * Пауза ~0.4 мкс: панель держит до 3.3 МГц, реальная скорость шины
 * получается около 1 МГц — с запасом и без риска для длинных проводов.
 */
#define I2C_DELAY() do { for (volatile int _i = 0; _i < 8; _i++) { } } while (0)

static void bb_start() {
    SDA_HI(); SCL_HI(); I2C_DELAY();
    SDA_LO(); I2C_DELAY();
    SCL_LO();
}

static void bb_stop() {
    SDA_LO(); I2C_DELAY();
    SCL_HI(); I2C_DELAY();
    SDA_HI(); I2C_DELAY();
}

static void bb_write(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80) SDA_HI(); else SDA_LO();
        b <<= 1;
        I2C_DELAY();
        SCL_HI(); I2C_DELAY(); SCL_LO();
    }
    // такт подтверждения (ACK) — как в вендорском коде, не проверяем
    SDA_HI(); I2C_DELAY(); SCL_HI(); I2C_DELAY(); SCL_LO();
}

uint8_t u8x8_byte_bb_i2c(u8x8_t *u8x8, uint8_t msg,
                         uint8_t arg_int, void *arg_ptr) {
    uint8_t *data;
    switch (msg) {
        case U8X8_MSG_BYTE_INIT:
            pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
            pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
            SCL_HI();
            SDA_HI();
            break;

        case U8X8_MSG_BYTE_SEND:
            data = (uint8_t *)arg_ptr;
            while (arg_int > 0) {
                bb_write(*data);
                data++;
                arg_int--;
            }
            break;

        case U8X8_MSG_BYTE_START_TRANSFER:
            bb_start();
            bb_write(u8x8->i2c_address);
            break;

        case U8X8_MSG_BYTE_END_TRANSFER:
            bb_stop();
            break;

        case U8X8_MSG_BYTE_SET_DC:
            break;

        default:
            return 0;
    }
    return 1;
}

/* ───────────────────────────── init ───────────────────────────── */

static const uint8_t display_init_seq[] = {
    U8X8_START_TRANSFER(),

    U8X8_C(0x0ae),                  /* display off                      */
    U8X8_CA(0x0a8, 0x01f),          /* multiplex ratio = 1/32           */
    U8X8_CA(0x0ad, 0x040),          /* IREF selection                   */
    U8X8_CA(0x0d3, 0x010),          /* display offset: COM16..COM47     */
    U8X8_C(0x0a1),                  /* segment remap (как в рабочей версии) */
    U8X8_C(0x0c8),                  /* COM scan: active COM16..COM47       */
    U8X8_C(0x0a6),                  /* normal display                   */
    U8X8_C(0x040),                  /* display start line 0             */
    U8X8_C(0x0a4),                  /* output RAM to display            */
    U8X8_CA(0x081, 0x030),          /* contrast (переопределяется)      */
    U8X8_CA(0x0d9, 0x022),          /* pre-charge period                */
    U8X8_CA(0x0d5, 0x080),          /* clock divide / osc frequency     */
    U8X8_CA(0x0da, 0x010),          /* COM pins: alternative layout     */
    U8X8_CA(0x020, 0x002),          /* page addressing mode             */
    U8X8_CA(0x0db, 0x030),          /* VCOMH deselect level             */
    U8X8_CA(0x08d, 0x014),          /* charge pump (как в рабочей 96x16) */
    U8X8_C(0x0af),                  /* display on                       */

    U8X8_END_TRANSFER(),
    U8X8_END()
};

Display::Display()
    : u8g2(DISP_ROTATION), wipeCol(DISP_VISIBLE_W) {}

void Display::begin() {
    pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
    pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
    SCL_HI();
    SDA_HI();
    delay(5);                       // пауза на питание панели

    u8g2.setI2CAddress(DISPLAY_I2C_ADDR << 1);

    // begin() поднимает шину и шлёт базовый init.
    u8g2.begin();

    // Переинициализация под реальную панель 128x32.
    u8x8_cad_SendSequence(u8g2.getU8x8(), display_init_seq);

    u8g2.setFont(u8g2_font_5x7_tr);
    setBrightness(200);
}

void Display::setBrightness(uint8_t b) {
    u8g2.setContrast(b);
}

void Display::clear() {
    u8g2.clearBuffer();
}

/* Бит-реверс байта: разворачивает 8 строк одной колонки. */
static inline uint8_t reverseBits(uint8_t b) {
    b = (uint8_t)(((b & 0xF0) >> 4) | ((b & 0x0F) << 4));
    b = (uint8_t)(((b & 0xCC) >> 2) | ((b & 0x33) << 2));
    b = (uint8_t)(((b & 0xAA) >> 1) | ((b & 0x55) << 1));
    return b;
}

void Display::update() {
    /*
     * Буфер U8g2: 4 страницы по 128 байт, байт = колонка, бит = строка.
     *
     * Панель в режиме A1+C8 показывает RAM отражённой по вертикали
     * (верх/низ), поэтому при выводе:
     *   • страница берётся в обратном порядке (page <- 3-page);
     *   • биты внутри байта реверсируются (строка 31-y).
     * Порядок колонок не меняется — по горизонтали картинка верна.
     *
     * Пустые 6 колонок (DISP_X_MARGIN) остаются на левом краю —
     * там, где панель повреждена.
     */
    const uint8_t *src = u8g2.getBufferPtr();
    uint8_t tmp[DISP_VISIBLE_W];
    uint8_t out[DISP_VISIBLE_W];
    u8x8_t *u8x8 = u8g2.getU8x8();
    const uint8_t wipe = (wipeCol > DISP_VISIBLE_W) ? DISP_VISIBLE_W : wipeCol;

    for (uint8_t page = 0; page < DISP_VISIBLE_H / 8; page++) {
        // Кадр со сдвигом вправо (в буферных координатах).
        memset(tmp, 0, sizeof(tmp));
        memcpy(tmp + DISP_X_MARGIN,
               src + (DISP_VISIBLE_H / 8 - 1 - page) * DISP_VISIBLE_W,
               DISP_CONTENT_W);

        // Анимация перехода: гасим колонки правее wipe.
        for (uint16_t i = wipe; i < DISP_VISIBLE_W; i++) tmp[i] = 0;

        // Вертикальный флип: реверс бит в каждой колонке.
        for (uint16_t i = 0; i < DISP_VISIBLE_W; i++) {
            out[i] = reverseBits(tmp[i]);
        }

        u8x8_cad_StartTransfer(u8x8);
        u8x8_cad_SendCmd(u8x8, 0x010);          // column address high = 0
        u8x8_cad_SendCmd(u8x8, 0x000);          // column address low  = 0
        u8x8_cad_SendCmd(u8x8, 0x0b0 | page);   // page address
        u8x8_cad_SendData(u8x8, DISP_VISIBLE_W, out);
        u8x8_cad_EndTransfer(u8x8);
    }
}
