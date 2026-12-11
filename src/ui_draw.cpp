#include "ui_draw.h"
#include <string.h>
#include <stdio.h>

// Крупные цифры 10x16: база 5x7 увеличена x2 (штрих ровно 2 px),
// внизу две пустые строки запаса для прокрутки.
static const char *const BIG_DIGITS[11][16] = {
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '0'
    {
        "....XX....",
        "....XX....",
        "..XXXX....",
        "..XXXX....",
        "XX..XX....",
        "XX..XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '1'
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "........XX",
        "........XX",
        "......XX..",
        "......XX..",
        "....XX....",
        "....XX....",
        "..XX......",
        "..XX......",
        "XXXXXXXXXX",
        "XXXXXXXXXX",
        "..........",
        "..........",
    },  // '2'
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "........XX",
        "........XX",
        "....XXXX..",
        "....XXXX..",
        "........XX",
        "........XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '3'
    {
        "......XX..",
        "......XX..",
        "....XXXX..",
        "....XXXX..",
        "..XX..XX..",
        "..XX..XX..",
        "XX....XX..",
        "XX....XX..",
        "XXXXXXXXXX",
        "XXXXXXXXXX",
        "......XX..",
        "......XX..",
        "......XX..",
        "......XX..",
        "..........",
        "..........",
    },  // '4'
    {
        "XXXXXXXXXX",
        "XXXXXXXXXX",
        "XX........",
        "XX........",
        "XXXXXXXX..",
        "XXXXXXXX..",
        "........XX",
        "........XX",
        "........XX",
        "........XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '5'
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX........",
        "XX........",
        "XX........",
        "XX........",
        "XXXXXXXX..",
        "XXXXXXXX..",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '6'
    {
        "XXXXXXXXXX",
        "XXXXXXXXXX",
        "........XX",
        "........XX",
        "......XX..",
        "......XX..",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "....XX....",
        "..........",
        "..........",
    },  // '7'
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '8'
    {
        "..XXXXXX..",
        "..XXXXXX..",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "XX......XX",
        "..XXXXXXXX",
        "..XXXXXXXX",
        "........XX",
        "........XX",
        "........XX",
        "........XX",
        "..XXXXXX..",
        "..XXXXXX..",
        "..........",
        "..........",
    },  // '9'
    {
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "XXXXXXXXXX",
        "XXXXXXXXXX",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
    },  // '-'
};

static const int BIG_W = 10;
static const int BIG_PITCH = 12;
static const int BIG_H = 15;   // видимая высота глифа (16-я строка пустая)

void drawBitmap(U8G2 &u8, int x, int y, const Bitmap &b, uint8_t color,
                int maxRows) {
    u8.setDrawColor(color);
    int rows = b.h;
    if (maxRows < rows) rows = maxRows;
    for (int r = 0; r < rows; r++) {
        const char *row = b.rows[r];
        for (int cix = 0; cix < b.w; cix++) {
            if (row[cix] == 'X') u8.drawPixel(x + cix, y + r);
        }
    }
    u8.setDrawColor(1);
}

void drawBitmapSplit(U8G2 &u8, int x, int y, const Bitmap &b,
                     int splitX, uint8_t colorIn, uint8_t colorOut) {
    for (int r = 0; r < b.h; r++) {
        const char *row = b.rows[r];
        for (int cix = 0; cix < b.w; cix++) {
            if (row[cix] == 'X') {
                u8.setDrawColor(x + cix < splitX ? colorIn : colorOut);
                u8.drawPixel(x + cix, y + r);
            }
        }
    }
    u8.setDrawColor(1);
}

int drawText(U8G2 &u8, int x, int ybase, const char *s,
             const uint8_t *font, uint8_t color) {
    u8.setFont(font);
    u8.setDrawColor(color);
    u8.drawUTF8(x, ybase, s);
    u8.setDrawColor(1);
    return x + u8.getUTF8Width(s);
}

int drawTextR(U8G2 &u8, int xright, int ybase, const char *s,
              const uint8_t *font, uint8_t color) {
    u8.setFont(font);
    int w = u8.getUTF8Width(s);
    return drawText(u8, xright - w, ybase, s, font, color);
}

int valueTextWidth(const char *s, const uint8_t *font, U8G2 &u8) {
    char tmp[20];
    int n = 0;
    while (s[n] && (unsigned char)s[n] != 0xC2) { tmp[n] = s[n]; n++; }  // обрежем до градуса
    tmp[n] = '\0';
    u8.setFont(font);
    int w = u8.getUTF8Width(tmp);
    // градус — 5 px, остаток после '°' (два байта UTF-8) рисуем отдельно
    const char *deg = strstr(s, "°");
    if (deg) {
        w += 5;
        w += u8.getUTF8Width(deg + 2);
    }
    return w;
}

int drawValueText(U8G2 &u8, int x, int ybase, const char *s,
                  const uint8_t *font, uint8_t color) {
    const char *deg = strstr(s, "°");
    if (!deg) return drawText(u8, x, ybase, s, font, color);

    char before[16];
    size_t blen = (size_t)(deg - s);
    if (blen >= sizeof(before)) blen = sizeof(before) - 1;
    memcpy(before, s, blen);
    before[blen] = '\0';

    int pen = drawText(u8, x, ybase, before, font, color);

    // кольцо градуса 3x3, верх на уровне верха заглавных букв (базовая-9)
    int gy = ybase - 9;
    u8.setDrawColor(color);
    u8.drawFrame(pen + 1, gy, 3, 3);
    u8.setDrawColor(1);
    pen += 5;

    return drawText(u8, pen, ybase, deg + 2, font, color);
}

int drawValueTextR(U8G2 &u8, int xright, int ybase, const char *s,
                   const uint8_t *font, uint8_t color) {
    int w = valueTextWidth(s, font, u8);
    return drawValueText(u8, xright - w, ybase, s, font, color);
}

void drawTextSplit(U8G2 &u8, int x, int ybase, const char *s,
                   const uint8_t *font, int splitX,
                   uint8_t colorIn, uint8_t colorOut) {
    u8.setFont(font);
    int pen = x;
    char one[4];
    const char *p = s;
    while (*p) {
        // один символ UTF-8 (1-2 байта)
        int len = ((unsigned char)*p >= 0xC0) ? 2 : 1;
        for (int i = 0; i < len && p[i]; i++) one[i] = p[i];
        one[len] = '\0';
        uint8_t col = (pen < splitX) ? colorIn : colorOut;
        u8.setDrawColor(col);
        u8.drawUTF8(pen, ybase, one);
        pen += u8.getUTF8Width(one);
        p += len;
    }
    u8.setDrawColor(1);
}

static void drawBigDigit(U8G2 &u8, int x, int y, int digit, int dy,
                         uint8_t color) {
    if (digit < 0 || digit > 10) return;   // 10 — '-'
    const char *const *g = BIG_DIGITS[digit];
    u8.setDrawColor(color);
    for (int r = 0; r < BIG_H; r++) {
        int yy = y + r + dy;
        if (yy < y || yy >= y + BIG_H) continue;
        for (int cix = 0; cix < BIG_W; cix++) {
            if (g[r][cix] == 'X') u8.drawPixel(x + cix, yy);
        }
    }
    u8.setDrawColor(1);
}

int drawBigNumber(U8G2 &u8, int value, int x, int y,
                  int oldValue, float prog, uint8_t color) {
    char snew[8], sold[8];
    if (value < 0) {
        strcpy(snew, "---");
    } else {
        if (value > 999) value = 999;
        snprintf(snew, sizeof(snew), "%d", value);
    }
    int len = (int)strlen(snew);
    int x0 = x + (3 - len) * BIG_PITCH;

    if (oldValue < 0) {
        strcpy(sold, "---");
    } else {
        int ov = oldValue > 999 ? 999 : oldValue;
        snprintf(sold, sizeof(sold), "%d", ov);
    }
    int olen = (int)strlen(sold);
    // выравниваем старое вправо пробелами
    char oldpad[8];
    int pad = len - olen;
    for (int i = 0; i < pad; i++) oldpad[i] = ' ';
    strcpy(oldpad + pad, sold);
    if (pad < 0) strcpy(oldpad, sold + (-pad));

    bool rolling = (oldValue >= 0 || value < 0) && prog < 1.0f;
    bool inc = false;
    if (value >= 0 && oldValue >= 0) inc = value > oldValue;

    for (int i = 0; i < len; i++) {
        int dx = x0 + i * BIG_PITCH;
        char cn = snew[i], co = oldpad[i];
        int dn = (cn == '-') ? 10 : (cn - '0');
        int don = (co == ' ') ? -1 : ((co == '-') ? 10 : (co - '0'));
        if (rolling && cn != co) {
            if (inc) {
                drawBigDigit(u8, dx, y, don, (int)(-prog * BIG_H + 0.5f), color);
                drawBigDigit(u8, dx, y, dn, (int)((1.0f - prog) * BIG_H + 0.5f), color);
            } else {
                drawBigDigit(u8, dx, y, don, (int)(prog * BIG_H + 0.5f), color);
                drawBigDigit(u8, dx, y, dn, (int)(-(1.0f - prog) * BIG_H + 0.5f), color);
            }
        } else {
            drawBigDigit(u8, dx, y, dn, 0, color);
        }
    }
    return x0 + len * BIG_PITCH - 2;
}

void drawDegreeC(U8G2 &u8, int x, int y, uint8_t color) {
    u8.setDrawColor(color);
    u8.drawPixel(x + 1, y);
    u8.drawPixel(x, y + 1);
    u8.drawPixel(x + 1, y + 1);
    u8.drawPixel(x + 2, y + 1);
    u8.drawPixel(x + 1, y + 2);
    u8.setDrawColor(1);
    drawText(u8, x, y + 13, "C", u8g2_font_7x13_t_cyrillic, color);
}
