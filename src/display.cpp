#include "display.h"
#include "pins.h"
#include "config.h"
#include <Arduino.h>

/*
 * Дисплей ZT-N1: OLED 96x16 на контроллере SSD1312 (NFP1312-33A).
 *
 * Рендеринг — U8g2 с драйвером 96x16 (SSD1312 команд-совместим с SSD1306).
 * Транспорт — собственный bit-bang I2C, повторяющий рабочую вендорскую
 * прошивку (открытый сток, PB0 = SCL, PB1 = SDA). Штатный software-I2C
 * U8g2 на этой плате не работал (пустой экран), поэтому он заменён.
 */

// ===================== Bit-bang I2C (как в вендорском коде) =====================
#define I2C_DELAY() do { for (volatile int _i = 0; _i < 8; _i++) {} } while (0)

static inline void scl_hi() { digitalWrite(PIN_I2C_SCL, HIGH); }
static inline void scl_lo() { digitalWrite(PIN_I2C_SCL, LOW); }
static inline void sda_hi() { digitalWrite(PIN_I2C_SDA, HIGH); }
static inline void sda_lo() { digitalWrite(PIN_I2C_SDA, LOW); }

static void bb_start() {
    sda_hi(); scl_hi(); I2C_DELAY();
    sda_lo(); I2C_DELAY();
    scl_lo();
}

static void bb_stop() {
    sda_lo(); I2C_DELAY();
    scl_hi(); I2C_DELAY();
    sda_hi(); I2C_DELAY();
}

static void bb_write(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80) sda_hi(); else sda_lo();
        b <<= 1;
        I2C_DELAY();
        scl_hi(); I2C_DELAY(); scl_lo();
    }
    // такт подтверждения (ACK) — не проверяем, как и в вендорском коде
    sda_hi(); I2C_DELAY(); scl_hi(); I2C_DELAY(); scl_lo();
}

uint8_t u8x8_byte_bb_i2c(u8x8_t *u8x8, uint8_t msg,
                         uint8_t arg_int, void *arg_ptr) {
    uint8_t *data;
    switch (msg) {
        case U8X8_MSG_BYTE_INIT:
            pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
            pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
            scl_hi();
            sda_hi();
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

// ===================== Display =====================

Display display;

Display::Display()
    : u8g2(DISP_ROTATION) {}

void Display::begin() {
    // Явно настраиваем шину как открытый сток (как в вендорском gpio_init:
    // SETPIN(GPIOB->CRL, 0/1, 0x6)). Делаем это здесь, в setup(), когда
    // тактирование GPIO уже включено ядром.
    pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
    pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
    scl_hi();
    sda_hi();
    delay(5);  // пауза на питание панели

    // Адрес 0x3C -> 8-битный 0x78 для записи.
    u8g2.setI2CAddress(DISPLAY_I2C_ADDR << 1);

    // begin() шлёт init-последовательность SSD1306/SSD1312 уже через наш
    // bit-bang, очищает буфер и включает дисплей.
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
    // Полный кадр 96x16 (2 страницы по 12 тайлов) через bit-bang I2C.
    u8g2.sendBuffer();
}
