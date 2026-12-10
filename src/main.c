/* ZT-N1 soldering iron firmware, MCU FCM32F103CBT6 (STM32F103CB-compatible)
 * Bare-metal CMSIS, no HAL.
 * Display: 96x16 OLED (SSD1306-compatible), soft I2C on PB1(SDA)/PB0(SCL). */
#include "stm32f1xx.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* ================= CONFIG ================= */
#define START_HEATING     0      /* 1 = heat right after power-up (only after calibration!) */
#define HEAT_ACTIVE_HIGH  1      /* PA1: 1 = high level turns the MOSFET on */
#define BUZZER_PASSIVE    1      /* 1 = PWM tone on PA7, 0 = active buzzer, DC level */

#define DISPLAY_SWEEP     1      /* 1 = at boot cycle through 12 display configs (~30 s), see numbers on screen */
#define DEBUG_PINS        1      /* 1 = main screen shows levels of PB4 PB8 PB9 PA15 (1 = released, 0 = pressed) */

#define HEAT_CYCLE_MS     50
#define SETTLE_MS         5      /* heater off before measuring (op-amp settling) */
#define ON_MAX            (HEAT_CYCLE_MS - SETTLE_MS - 1)

#define TEMP_MIN          100
#define TEMP_MAX          400
#define TEMP_HARD_LIMIT   450
#define SLEEP_TEMP        150
#define VIN_MIN_MV        7000   /* below this -> LOWV error. Adjust for your supply */

#define KP                0.025f /* duty per degree */
#define KI                0.006f /* duty per degree*second */
#define KD                0.004f /* duty per (degree/second) */

/* Display 96x16. After the DISPLAY_SWEEP test put the working values here. */
#define OLED_W            96
#define OLED_H            16
#define OLED_COL_OFFSET   0      /* sweep tries 0, 16, 32 */
#define OLED_COM_CFG      0x02   /* 0xDA argument, sweep tries 0x02 and 0x12 */
#define OLED_FLIP         1      /* 1: A1+C8, 0: A0+C0 (rotate 180 deg) */

#define SETTINGS_ADDR     0x0801FC00UL  /* last 1KB page of 128KB flash */
#define SETTINGS_MAGIC    0x5A4E3102UL

/* ================= GLOBALS ================= */
typedef struct {
    uint32_t magic;
    int16_t  set_temp;
    uint16_t sleep_s;
    uint16_t off_min;
    uint8_t  beep;
    uint8_t  cal_ok;        /* 1 after ZERO calibration was done */
    uint16_t zero_raw;
    uint16_t gain_milli;
    uint32_t chk;
} settings_t;

static settings_t cfg;

enum { ERR_NONE, ERR_SENS, ERR_HOT, ERR_VIN, ERR_NOHT, ERR_NOCAL };
static const char *const err_names[] = { "", "SENS", "HOT", "LOWV", "NOHT", "CAL" };

static volatile uint32_t ms;
static volatile uint32_t last_motion;
static volatile uint32_t beep_end;
static volatile uint8_t  heat_enable;
static volatile uint8_t  err_code;
static volatile int16_t  target_temp;
static volatile float    temp_c;
static volatile float    raw_t;
static volatile float    raw_i;
static volatile uint32_t vin_mv;
static volatile float    duty;

#if HEAT_ACTIVE_HIGH
 #define HEAT_ON()  (GPIOA->BSRR = GPIO_BSRR_BS1)
 #define HEAT_OFF() (GPIOA->BSRR = GPIO_BSRR_BR1)
#else
 #define HEAT_ON()  (GPIOA->BSRR = GPIO_BSRR_BR1)
 #define HEAT_OFF() (GPIOA->BSRR = GPIO_BSRR_BS1)
#endif

#define SETPIN(reg, pin, val) ((reg) = ((reg) & ~(0xFu << ((pin) * 4))) | ((uint32_t)(val) << ((pin) * 4)))

static void wait_ms(uint32_t d) {
    uint32_t t = ms;
    while (ms - t < d) IWDG->KR = 0xAAAA;
}

/* ================= BUZZER ================= */
static void buzzer_on(void) {
#if BUZZER_PASSIVE
    TIM3->CCER |= TIM_CCER_CC2E;
#else
    GPIOA->BSRR = GPIO_BSRR_BS7;
#endif
}
static void buzzer_off(void) {
#if BUZZER_PASSIVE
    TIM3->CCER &= ~TIM_CCER_CC2E;
#else
    GPIOA->BSRR = GPIO_BSRR_BR7;
#endif
}
static void beep(uint16_t len) {
    if (!cfg.beep) return;
    buzzer_on();
    uint32_t e = ms + len;
    beep_end = e ? e : 1;
}

/* ================= ADC ================= */
static float adc_avg(uint8_t ch, uint8_t n) {
    uint32_t s = 0;
    ADC1->SQR3 = ch;
    for (uint8_t i = 0; i < n; i++) {
        ADC1->CR2 |= ADC_CR2_SWSTART;
        while (!(ADC1->SR & ADC_SR_EOC)) {}
        s += ADC1->DR;
    }
    return (float)s / (float)n;
}

/* ================= HEATER CONTROL (SysTick, 1 kHz) ================= */
static void fault(uint8_t c) {
    heat_enable = 0;
    err_code = c;
    HEAT_OFF();
}

static float integ, t_prev, d_filt, acc, ref_t;
static uint16_t full_cnt;
static uint8_t on_ticks, phase;

static void measure(void) {
    float rt = adc_avg(2, 16);
    raw_t = rt;
    temp_c = 25.0f + (rt - (float)cfg.zero_raw) * (float)cfg.gain_milli * 0.001f;
    vin_mv = (uint32_t)(adc_avg(5, 4) * 8.8645f);   /* 3300mV/4095 * 11 */
}

static void control(void) {
    const float dt = HEAT_CYCLE_MS * 0.001f;
    float t = temp_c;

    if (heat_enable) {
        if (raw_t >= 4085.0f)            fault(ERR_SENS);
        else if (t > TEMP_HARD_LIMIT)    fault(ERR_HOT);
        else if (vin_mv < VIN_MIN_MV)    fault(ERR_VIN);
    }
    if (!heat_enable) {
        on_ticks = 0; integ = 0; acc = 0; full_cnt = 0; duty = 0;
        t_prev = t; d_filt = 0;
        return;
    }

    float err = (float)target_temp - t;
    float d = (t - t_prev) / dt;
    t_prev = t;
    d_filt += 0.3f * (d - d_filt);

    if (err < 30.0f && err > -30.0f) {
        integ += KI * err * dt;
        if (integ > 1.0f) integ = 1.0f;
        if (integ < 0.0f) integ = 0.0f;
    } else if (err >= 30.0f) {
        integ = 0;
    }

    float u = KP * err + integ - KD * d_filt;
    if (u < 0) u = 0;
    if (u > 1) u = 1;
    duty = u * ((float)ON_MAX / (HEAT_CYCLE_MS));

    /* "heater does not heat" detection */
    if (u >= 0.8f) {
        if (full_cnt == 0) ref_t = t;
        if (++full_cnt > 400) {            /* 20 s at full power */
            if (t - ref_t < 15.0f) { fault(ERR_NOHT); return; }
            full_cnt = 400;
        }
    } else {
        full_cnt = 0;
    }

    float want = u * ON_MAX + acc;
    uint8_t n = (uint8_t)want;
    acc = want - n;
    if (n >= ON_MAX) { n = ON_MAX; acc = 0; }
    on_ticks = n;
}

static void heater_tick(void) {
    if (phase < SETTLE_MS) {
        HEAT_OFF();
    } else if (phase == SETTLE_MS) {
        HEAT_OFF();
        measure();
        control();
    } else {
        uint8_t k = phase - SETTLE_MS;
        if (heat_enable && k <= on_ticks) {
            HEAT_ON();
            if (k == on_ticks && k >= 2) raw_i = adc_avg(3, 8);  /* current while ON */
        } else {
            HEAT_OFF();
        }
    }
    if (++phase >= HEAT_CYCLE_MS) phase = 0;
}

void SysTick_Handler(void) {
    static uint8_t vib_last = 1;
    ms++;
    uint8_t v = (GPIOA->IDR >> 15) & 1;
    if (v != vib_last) { vib_last = v; last_motion = ms; }
    if (beep_end && (int32_t)(ms - beep_end) >= 0) { buzzer_off(); beep_end = 0; }
    heater_tick();
}

/* ================= SOFT I2C + SSD1306 ================= */
#define SCL_H() (GPIOB->BSRR = GPIO_BSRR_BS0)
#define SCL_L() (GPIOB->BSRR = GPIO_BSRR_BR0)
#define SDA_H() (GPIOB->BSRR = GPIO_BSRR_BS1)
#define SDA_L() (GPIOB->BSRR = GPIO_BSRR_BR1)
#define SDA_RD() ((GPIOB->IDR >> 1) & 1)

static void dly(void) { for (volatile int i = 0; i < 8; i++) {} }

static void i2c_start(void) { SDA_H(); SCL_H(); dly(); SDA_L(); dly(); SCL_L(); }
static void i2c_stop(void)  { SDA_L(); dly(); SCL_H(); dly(); SDA_H(); dly(); }
/* returns 0 if the slave acknowledged */
static uint8_t i2c_write(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80) SDA_H(); else SDA_L();
        b <<= 1; dly(); SCL_H(); dly(); SCL_L();
    }
    SDA_H(); dly(); SCL_H(); dly();
    uint8_t nack = SDA_RD();
    SCL_L();
    return nack;
}

static uint8_t oled_addr = 0x78;
static uint8_t oled_off  = OLED_COL_OFFSET;
static uint8_t oled_com  = OLED_COM_CFG;
static uint8_t oled_flip = OLED_FLIP;

static void oled_cmd(uint8_t c) {
    i2c_start(); i2c_write(oled_addr); i2c_write(0x00); i2c_write(c); i2c_stop();
}

static uint8_t i2c_probe(uint8_t addr) {
    i2c_start();
    uint8_t n = i2c_write(addr);
    i2c_stop();
    return !n;
}

static uint8_t fb[OLED_W * OLED_H / 8];

static void oled_flush(void) {
    oled_cmd(0x21); oled_cmd(oled_off); oled_cmd(oled_off + OLED_W - 1);
    oled_cmd(0x22); oled_cmd(0); oled_cmd(OLED_H / 8 - 1);
    i2c_start(); i2c_write(oled_addr); i2c_write(0x40);
    for (uint32_t i = 0; i < sizeof fb; i++) i2c_write(fb[i]);
    i2c_stop();
}

static void oled_init(void) {
    if (i2c_probe(0x78)) oled_addr = 0x78;
    else if (i2c_probe(0x7A)) oled_addr = 0x7A;

    const uint8_t init[] = {
        0xAE, 0xD5, 0x80, 0xA8, OLED_H - 1, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
        oled_flip ? 0xA1 : 0xA0, oled_flip ? 0xC8 : 0xC0,
        0xDA, oled_com, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6
    };
    for (uint32_t i = 0; i < sizeof init; i++) oled_cmd(init[i]);
    memset(fb, 0, sizeof fb);
    oled_flush();                 /* clear RAM before switching the panel on */
    oled_cmd(0xAF);
}

/* 5x7 font, column-major, LSB = top */
static const uint8_t font[42][5] = {
 {0,0,0,0,0},{0x08,0x08,0x3E,0x08,0x08},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
 {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
 {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
 {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
 {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
 {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},
 {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
 {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},
 {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
 {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
 {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x06,0x09,0x09,0x06}
};

static int glyph(char c) {
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c == '+') return 1;
    if (c == '-') return 2;
    if (c == '.') return 3;
    if (c >= '0' && c <= '9') return 4 + c - '0';
    if (c == ':') return 14;
    if (c >= 'A' && c <= 'Z') return 15 + c - 'A';
    if (c == '^') return 41;
    return 0;
}

static void fillrect(int x, int y, int w, int h) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if ((unsigned)i < OLED_W && (unsigned)j < OLED_H)
                fb[i + (j >> 3) * OLED_W] |= 1 << (j & 7);
}

static void text(int x, int y, const char *s, int sc) {
    for (; *s; s++, x += 6 * sc) {
        const uint8_t *g = font[glyph(*s)];
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 7; r++)
                if (g[c] & (1 << r)) fillrect(x + c * sc, y + r * sc, sc, sc);
    }
}

static char *u2s(char *p, uint32_t v) {
    char t[10]; int n = 0;
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}

#if DISPLAY_SWEEP
/* Cycles through 12 combinations: flip x COM config x column offset.
 * n = flip*6 + com*3 + off + 1
 *   1..3   flip 0, COM 0x02, offset 0/16/32
 *   4..6   flip 0, COM 0x12, offset 0/16/32
 *   7..9   flip 1, COM 0x02, offset 0/16/32
 *   10..12 flip 1, COM 0x12, offset 0/16/32
 * The correct one shows a full frame, upright digits, nothing cut off. */
static void oled_sweep(void) {
    static const uint8_t offs[3] = { 0, 16, 32 };
    uint8_t n = 0;
    for (uint8_t fl = 0; fl < 2; fl++)
        for (uint8_t cm = 0; cm < 2; cm++)
            for (uint8_t o = 0; o < 3; o++) {
                n++;
                oled_flip = fl;
                oled_com = cm ? 0x12 : 0x02;
                oled_off = offs[o];
                oled_init();
                memset(fb, 0, sizeof fb);
                fillrect(0, 0, OLED_W, 1);
                fillrect(0, OLED_H - 1, OLED_W, 1);
                fillrect(0, 0, 1, OLED_H);
                fillrect(OLED_W - 1, 0, 1, OLED_H);
                char s[4], *p = s;
                p = u2s(p, n); *p = 0;
                text(36, 1, s, 2);
                oled_flush();
                wait_ms(2500);
            }
    oled_flip = OLED_FLIP;
    oled_com = OLED_COM_CFG;
    oled_off = OLED_COL_OFFSET;
    oled_init();
}
#endif

/* ================= SETTINGS IN FLASH ================= */
static uint32_t calc_chk(const settings_t *s) {
    const uint8_t *p = (const uint8_t *)s;
    uint32_t c = 0x1234;
    for (uint32_t i = 0; i < offsetof(settings_t, chk); i++) c = c * 31 + p[i];
    return c;
}

static void settings_defaults(void) {
    cfg.magic = SETTINGS_MAGIC; cfg.set_temp = 300; cfg.sleep_s = 60; cfg.off_min = 10;
    cfg.beep = 1; cfg.cal_ok = 0; cfg.zero_raw = 0; cfg.gain_milli = 250;
}

static void settings_load(void) {
    const settings_t *f = (const settings_t *)SETTINGS_ADDR;
    if (f->magic == SETTINGS_MAGIC && f->chk == calc_chk(f)) cfg = *f;
    else settings_defaults();
}

static void settings_save(void) {
    cfg.chk = calc_chk(&cfg);
    const uint16_t *hw = (const uint16_t *)&cfg;
    HEAT_OFF();
    __disable_irq();
    FLASH->KEYR = 0x45670123; FLASH->KEYR = 0xCDEF89AB;
    while (FLASH->SR & FLASH_SR_BSY) {}
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
    FLASH->CR |= FLASH_CR_PER; FLASH->AR = SETTINGS_ADDR; FLASH->CR |= FLASH_CR_STRT;
    while (FLASH->SR & FLASH_SR_BSY) {}
    FLASH->CR &= ~FLASH_CR_PER;
    FLASH->CR |= FLASH_CR_PG;
    for (uint32_t i = 0; i < sizeof cfg / 2; i++) {
        *(volatile uint16_t *)(SETTINGS_ADDR + i * 2) = hw[i];
        while (FLASH->SR & FLASH_SR_BSY) {}
    }
    FLASH->CR &= ~FLASH_CR_PG;
    FLASH->CR |= FLASH_CR_LOCK;
    __enable_irq();
}

/* ================= BUTTONS ================= */
typedef struct { uint8_t st, raw, lng; uint32_t tchg, tdown, trep; } btn_t;
enum { EV_DOWN = 1, EV_REP = 2, EV_SHORT = 4, EV_LONG = 8 };

static uint8_t btn_upd(btn_t *b, uint8_t pressed, uint32_t now) {
    uint8_t ev = 0;
    if (pressed != b->raw) { b->raw = pressed; b->tchg = now; }
    if (b->raw != b->st && now - b->tchg >= 20) {
        b->st = b->raw;
        if (b->st) { b->tdown = now; b->trep = now + 400; b->lng = 0; ev |= EV_DOWN; }
        else if (!b->lng) ev |= EV_SHORT;
    }
    if (b->st) {
        if (!b->lng && now - b->tdown >= 700) { b->lng = 1; ev |= EV_LONG; }
        if ((int32_t)(now - b->trep) >= 0) { b->trep = now + 80; ev |= EV_REP; }
    }
    return ev;
}

/* ================= UI / STATE ================= */
enum { ST_OFF, ST_RUN, ST_SLEEP };
static uint8_t state, menu, item, reached;
static uint32_t activity, sleep_start, save_at;

static void set_state(uint8_t s) {
    if (s != ST_OFF && !cfg.cal_ok) {      /* refuse to heat until ZERO calibration is done */
        heat_enable = 0; state = ST_OFF; err_code = ERR_NOCAL;
        return;
    }
    state = s; reached = 0;
    if (s == ST_OFF) { heat_enable = 0; }
    else {
        target_temp = (s == ST_SLEEP && cfg.set_temp > SLEEP_TEMP) ? SLEEP_TEMP : cfg.set_temp;
        heat_enable = 1;
        if (s == ST_SLEEP) sleep_start = ms;
    }
}

#define N_ITEMS 5

static void adjust(int dir, uint8_t fast) {
    switch (item) {
    case 0: { int v = cfg.sleep_s + dir * 30; if (v < 0) v = 0; if (v > 600) v = 600; cfg.sleep_s = v; break; }
    case 1: { int v = cfg.off_min + dir * (fast ? 5 : 1); if (v < 0) v = 0; if (v > 60) v = 60; cfg.off_min = v; break; }
    case 2: cfg.beep = !cfg.beep; break;
    case 3: { int v = cfg.gain_milli + dir * (fast ? 5 : 1); if (v < 50) v = 50; if (v > 1000) v = 1000; cfg.gain_milli = v; break; }
    case 4: if (dir > 0 && !fast) { cfg.zero_raw = (uint16_t)(raw_t + 0.5f); cfg.cal_ok = 1; beep(80); } break;
    }
}

static void draw_temp3(int x, int y, int sc) {
    char s[4];
    int t = (int)(temp_c + 0.5f);
    if (t < 0) t = 0;
    if (t > 999) t = 999;
    s[0] = t >= 100 ? '0' + t / 100 : ' ';
    s[1] = t >= 10 ? '0' + (t / 10) % 10 : ' ';
    s[2] = '0' + t % 10; s[3] = 0;
    text(x, y, s, sc);
}

/* 96x16 layout: temperature 3 digits (scale 2) | two small lines | power bar */
static void draw_main(void) {
    char s[12], *p;
    memset(fb, 0, sizeof fb);
    if (err_code) {
        text(0, 1, "ERR", 2);
        text(40, 4, err_names[err_code], 1);
        return;
    }
    draw_temp3(0, 1, 2);

    int bx = OLED_W - 6;
    fillrect(bx, 0, 6, 1); fillrect(bx, 15, 6, 1);
    fillrect(bx, 0, 1, 16); fillrect(bx + 5, 0, 1, 16);
    int h = (int)(duty * 13.0f);
    if (h > 12) h = 12;
    fillrect(bx + 2, 14 - h, 2, h);

    p = s;
    if (state == ST_OFF) {
        *p++ = 'O'; *p++ = 'F'; *p++ = 'F';
    } else {
        *p++ = 'S'; p = u2s(p, target_temp); *p++ = ' ';
        const char *m = (state == ST_SLEEP) ? "SLP" : "ON";
        while (*m) *p++ = *m++;
    }
    *p = 0;
    text(40, 0, s, 1);

    p = s;
#if DEBUG_PINS
    *p++ = (GPIOB->IDR & (1 << 4)) ? '1' : '0';
    *p++ = (GPIOB->IDR & (1 << 8)) ? '1' : '0';
    *p++ = (GPIOB->IDR & (1 << 9)) ? '1' : '0';
    *p++ = (GPIOA->IDR & (1 << 15)) ? '1' : '0';
    *p++ = ' ';
    p = u2s(p, vin_mv / 1000); *p++ = 'V';
#else
    p = u2s(p, vin_mv / 1000); *p++ = '.'; *p++ = '0' + (vin_mv / 100) % 10; *p++ = 'V';
#endif
    *p = 0;
    text(40, 9, s, 1);
}

static void draw_menu(void) {
    static const char *const names[N_ITEMS] = { "SLP", "OFF", "BEEP", "GAIN", "ZERO" };
    char s[12], *p = s;
    memset(fb, 0, sizeof fb);
    text(0, 0, names[item], 1);
    draw_temp3(OLED_W - 18, 0, 1);
    switch (item) {
    case 0: if (!cfg.sleep_s) { *p++='O'; *p++='F'; *p++='F'; } else { p = u2s(p, cfg.sleep_s); *p++='S'; } break;
    case 1: if (!cfg.off_min) { *p++='O'; *p++='F'; *p++='F'; } else { p = u2s(p, cfg.off_min); *p++='M'; } break;
    case 2: if (cfg.beep) { *p++='O'; *p++='N'; } else { *p++='O'; *p++='F'; *p++='F'; } break;
    case 3: p = u2s(p, cfg.gain_milli); break;
    case 4: p = u2s(p, (uint32_t)(raw_t + 0.5f)); break;
    }
    *p = 0;
    text(0, 8, s, 1);
    if (item == 4) text(60, 8, cfg.cal_ok ? "OK" : "NO", 1);
}

/* ================= INIT ================= */
static void clock_init(void) {
    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;
    RCC->CFGR = RCC_CFGR_PLLMULL16 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_ADCPRE_DIV6; /* HSI/2*16 = 64 MHz */
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {}
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}
}

static void gpio_init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_ADC1EN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    /* free PA15 / PB4 from JTAG, keep SWD */
    AFIO->MAPR = (AFIO->MAPR & ~AFIO_MAPR_SWJ_CFG) | AFIO_MAPR_SWJ_CFG_JTAGDISABLE;

    HEAT_OFF();                                  /* set level first, then make it an output */
    SETPIN(GPIOA->CRL, 1, 0x2);                  /* PA1 heater: push-pull 2MHz */
    SETPIN(GPIOA->CRL, 2, 0x0);                  /* PA2 analog: tip temperature */
    SETPIN(GPIOA->CRL, 3, 0x0);                  /* PA3 analog: current */
    SETPIN(GPIOA->CRL, 5, 0x0);                  /* PA5 analog: Vin */
#if BUZZER_PASSIVE
    SETPIN(GPIOA->CRL, 7, 0xA);                  /* PA7 AF push-pull (TIM3_CH2) */
#else
    GPIOA->BSRR = GPIO_BSRR_BR7;
    SETPIN(GPIOA->CRL, 7, 0x2);
#endif
    SETPIN(GPIOA->CRH, 7, 0x8);                  /* PA15 vibration, input pull-up */
    GPIOA->BSRR = GPIO_BSRR_BS15;

    SETPIN(GPIOB->CRL, 0, 0x6);                  /* PB0 SCL open-drain */
    SETPIN(GPIOB->CRL, 1, 0x6);                  /* PB1 SDA open-drain */
    SETPIN(GPIOB->CRL, 4, 0x8);                  /* PB4 button 1, pull-up */
    SETPIN(GPIOB->CRH, 0, 0x8);                  /* PB8 button 2 */
    SETPIN(GPIOB->CRH, 1, 0x8);                  /* PB9 button 3 */
    GPIOB->BSRR = GPIO_BSRR_BS0 | GPIO_BSRR_BS1 | GPIO_BSRR_BS4 | GPIO_BSRR_BS8 | GPIO_BSRR_BS9;

    /* buzzer timer: 2.7 kHz, 50% */
    TIM3->PSC = 63; TIM3->ARR = 370; TIM3->CCR2 = 185;
    TIM3->CCMR1 = (6 << 12) | TIM_CCMR1_OC2PE;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->CR1 = TIM_CR1_CEN;
}

static void adc_init(void) {
    ADC1->SMPR2 = (6u << (3 * 2)) | (6u << (3 * 3)) | (6u << (3 * 5));   /* 71.5 cycles */
    ADC1->CR2 = ADC_CR2_ADON;
    for (volatile int i = 0; i < 10000; i++) {}
    ADC1->CR2 |= ADC_CR2_RSTCAL; while (ADC1->CR2 & ADC_CR2_RSTCAL) {}
    ADC1->CR2 |= ADC_CR2_CAL;    while (ADC1->CR2 & ADC_CR2_CAL) {}
    ADC1->CR2 |= ADC_CR2_EXTSEL | ADC_CR2_EXTTRIG;                      /* software start */
}

static void iwdg_init(void) {
    IWDG->KR = 0x5555; IWDG->PR = 3; IWDG->RLR = 625;   /* ~500 ms */
    IWDG->KR = 0xCCCC;
}

/* ================= MAIN ================= */
int main(void) {
    clock_init();
    gpio_init();
    adc_init();
    settings_load();
    target_temp = cfg.set_temp;
    SysTick_Config(64000);            /* 1 ms */
    wait_ms(100);                     /* let the OLED power up */
    iwdg_init();
    oled_init();
#if DISPLAY_SWEEP
    oled_sweep();
#endif
    beep(100);

    btn_t b1 = {0}, b2 = {0}, b3 = {0};
    uint32_t t_ui = 0, t_disp = 0, seen_motion = 0;
    activity = ms;
    if (START_HEATING) set_state(ST_RUN); else set_state(ST_OFF);

    for (;;) {
        IWDG->KR = 0xAAAA;
        uint32_t now = ms;

        if (now - t_ui >= 10) {
            t_ui = now;
            uint8_t e1 = btn_upd(&b1, !(GPIOB->IDR & (1 << 4)), now);
            uint8_t e2 = btn_upd(&b2, !(GPIOB->IDR & (1 << 8)), now);
            uint8_t e3 = btn_upd(&b3, !(GPIOB->IDR & (1 << 9)), now);

            if (e1 | e2 | e3) activity = now;
            if (last_motion != seen_motion) { seen_motion = last_motion; activity = now; }

            if (err_code && state != ST_OFF) set_state(ST_OFF);

            if (state == ST_SLEEP && ((e1 | e2 | e3) & EV_DOWN)) {
                set_state(ST_RUN); beep(40); e1 = e2 = e3 = 0;
            }

            if (menu) {
                if (e1 & EV_SHORT) item = (item + 1) % N_ITEMS;
                if (e1 & EV_LONG) { menu = 0; settings_save(); beep(100); }
                if (e2 & (EV_DOWN | EV_REP)) adjust(+1, (e2 & EV_REP) && !(e2 & EV_DOWN));
                if (e3 & (EV_DOWN | EV_REP)) adjust(-1, (e3 & EV_REP) && !(e3 & EV_DOWN));
            } else {
                if (e1 & EV_SHORT) {
                    if (err_code) err_code = 0;
                    else if (state == ST_OFF) set_state(ST_RUN);
                    else set_state(ST_OFF);
                    beep(40);
                }
                if (e1 & EV_LONG) { menu = 1; item = 0; beep(40); }
                if (e2 & (EV_DOWN | EV_REP)) {
                    if (cfg.set_temp + 5 <= TEMP_MAX) cfg.set_temp += 5;
                    save_at = now + 3000;
                    if (state == ST_RUN) { target_temp = cfg.set_temp; reached = 0; }
                }
                if (e3 & (EV_DOWN | EV_REP)) {
                    if (cfg.set_temp - 5 >= TEMP_MIN) cfg.set_temp -= 5;
                    save_at = now + 3000;
                    if (state == ST_RUN) { target_temp = cfg.set_temp; reached = 0; }
                }
            }

            /* sleep / auto-off */
            if (state == ST_RUN && cfg.sleep_s && now - activity > cfg.sleep_s * 1000UL) set_state(ST_SLEEP);
            if (state == ST_SLEEP && cfg.off_min && now - sleep_start > cfg.off_min * 60000UL) set_state(ST_OFF);

            /* "temperature reached" beep */
            if (state == ST_RUN) {
                float d = temp_c - (float)target_temp;
                if (!reached && d > -5.0f && d < 5.0f) { reached = 1; beep(120); }
                if (reached && d < -25.0f) reached = 0;
            }

            if (save_at && (int32_t)(now - save_at) >= 0 && !menu) { save_at = 0; settings_save(); }
        }

        if (now - t_disp >= 100) {
            t_disp = now;
            if (menu) draw_menu(); else draw_main();
            oled_flush();
        }
    }
}
