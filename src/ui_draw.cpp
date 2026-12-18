#include "ui_draw.h"
#include <string.h>
#include <stdio.h>

// Крупные глифы 10x16 из u8g2_font_10x20 (цифры расширены на 1px вправо
// для жирности на мелкой панели, % — как в шрифте). Порядок: 0-9, '-', '%', 'Z', 'T', 'N'.
static const char *const BIG_GLYPHS[15][16] = {
    {
        "....XXX...",
        "...XXXXX..",
        "..XXX.XXX.",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "..XXX.XXX.",
        "...XXXXX..",
        "....XXX...",
        "..........",
        "..........",
        "..........",
    },  // '0'
    {
        "....XXX...",
        "...XXXX...",
        "..XXXXX...",
        ".XXXXXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        ".XXXXXXXXX",
        "..........",
        "..........",
        "..........",
    },  // '1'
    {
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".......XXX",
        ".......XXX",
        "......XXX.",
        "....XXXX..",
        "...XXX....",
        "..XXX.....",
        ".XXX......",
        ".XXX......",
        ".XXXXXXXXX",
        "..........",
        "..........",
        "..........",
    },  // '2'
    {
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".......XXX",
        "......XXX.",
        "....XXXX..",
        "......XXX.",
        ".......XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..........",
        "..........",
        "..........",
    },  // '3'
    {
        ".......XX.",
        "......XXX.",
        ".....XXXX.",
        "....XXXXX.",
        "...XXXXXX.",
        "..XXX.XXX.",
        ".XXX..XXX.",
        ".XXX..XXX.",
        ".XXXXXXXXX",
        "......XXX.",
        "......XXX.",
        "......XXX.",
        "......XXX.",
        "..........",
        "..........",
        "..........",
    },  // '4'
    {
        ".XXXXXXXXX",
        ".XXX......",
        ".XXX......",
        ".XXX......",
        ".XXX......",
        ".XXXXXXX..",
        ".XXXX.XXX.",
        ".......XXX",
        ".......XXX",
        ".......XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..........",
        "..........",
        "..........",
    },  // '5'
    {
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XX.",
        ".XXX......",
        ".XXX......",
        ".XXXXXXX..",
        ".XXXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..........",
        "..........",
        "..........",
    },  // '6'
    {
        ".XXXXXXXXX",
        ".......XXX",
        ".......XXX",
        "......XXX.",
        "......XXX.",
        ".....XXX..",
        ".....XXX..",
        "....XXX...",
        "....XXX...",
        "...XXX....",
        "...XXX....",
        "..XXX.....",
        "..XXX.....",
        "..........",
        "..........",
        "..........",
    },  // '7'
    {
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..........",
        "..........",
        "..........",
    },  // '8'
    {
        "...XXXXX..",
        "..XXX.XXX.",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..XXX.XXXX",
        "...XXXXXXX",
        ".......XXX",
        ".......XXX",
        "..XX...XXX",
        "..XXX.XXX.",
        "...XXXXX..",
        "..........",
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
        ".XXXXXXXXX",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
    },  // '-'
    {
        "..........",
        "..XXX..XX.",
        ".XX.XX.XX.",
        ".XX.XXXX..",
        "..XXX.XX..",
        ".....XX...",
        ".....XX...",
        "....XX....",
        "....XX....",
        "...XX.XXX.",
        "...XXXX.XX",
        "..XX.XX.XX",
        "..XX..XXX.",
        "..........",
        "..........",
        "..........",
    },  // '%'
    {
        ".XXXXXXXXX",
        ".......XXX",
        ".......XXX",
        "......XXX.",
        ".....XXX..",
        ".....XXX..",
        "....XXX...",
        "...XXX....",
        "...XXX....",
        "..XXX.....",
        ".XXX......",
        ".XXX......",
        ".XXXXXXXXX",
        "..........",
        "..........",
        "..........",
    },  // 'Z'
    {
        ".XXXXXXXXX",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "....XXX...",
        "..........",
        "..........",
        "..........",
    },  // 'T'
    {
        ".XXX...XXX",
        ".XXXX..XXX",
        ".XXXX..XXX",
        ".XXXXX.XXX",
        ".XXXXX.XXX",
        ".XXXXXXXXX",
        ".XXXXXXXXX",
        ".XXX.XXXXX",
        ".XXX.XXXXX",
        ".XXX..XXXX",
        ".XXX..XXXX",
        ".XXX...XXX",
        ".XXX...XXX",
        "..........",
        "..........",
        "..........",
    },  // 'N'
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

void drawBitmapScaled(U8G2 &u8, int x, int y, const Bitmap &b, int scale,
                      uint8_t color) {
    u8.setDrawColor(color);
    for (int r = 0; r < b.h; r++) {
        const char *row = b.rows[r];
        for (int cix = 0; cix < b.w; cix++) {
            if (row[cix] == 'X') u8.drawBox(x + cix * scale, y + r * scale, scale, scale);
        }
    }
    u8.setDrawColor(1);
}

void drawChevron(U8G2 &u8, int x, int y, uint8_t color) {
    u8.setDrawColor(color);
    static const int8_t pts[7][2] = {{0,0},{1,1},{2,2},{3,3},{2,4},{1,5},{0,6}};
    for (int i = 0; i < 7; i++) {
        u8.drawPixel(x + pts[i][0], y + pts[i][1]);
        u8.drawPixel(x + pts[i][0] + (pts[i][0] < 3 ? 1 : 0), y + pts[i][1]);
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
    char tmp[64];
    int n = 0;
    // обрежем до градуса; границу проверяем: сюда попадают и длинные подписи
    // (кириллица - по 2 байта на символ), а не только короткие числа
    while (s[n] && (unsigned char)s[n] != 0xC2 && n < (int)sizeof(tmp) - 1) { tmp[n] = s[n]; n++; }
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

    char before[64];
    size_t blen = (size_t)(deg - s);
    if (blen >= sizeof(before)) blen = sizeof(before) - 1;
    memcpy(before, s, blen);
    before[blen] = '\0';

    int pen = drawText(u8, x, ybase, before, font, color);

    // кольцо градуса 3x3, верх на уровне верха заглавных букв
    int gy = ybase - ((font == u8g2_font_9x15_t_cyrillic) ? 12 : 9);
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
                         uint8_t color, int scale) {
    if (digit < 0 || digit > 10) return;   // 10 — '-'
    const char *const *g = BIG_GLYPHS[digit];
    const int clipH = 14 * scale;          // 13 строк глифа + 1 запасная
    u8.setDrawColor(color);
    for (int r = 0; r < 13; r++) {
        int yy = y + r * scale + dy;
        if (yy < y || yy + scale > y + clipH) continue;
        for (int cix = 0; cix < BIG_W; cix++) {
            if (g[r][cix] == 'X') {
                if (scale == 1) u8.drawPixel(x + cix, yy);
                else u8.drawBox(x + cix * scale, yy, scale, scale);
            }
        }
    }
    u8.setDrawColor(1);
}

int drawBigNumber(U8G2 &u8, int value, int x, int y,
                  int oldValue, float prog, uint8_t color, int scale,
                  int fieldDigits) {
    char snew[8], sold[8];
    if (fieldDigits < 3) fieldDigits = 3;
    if (fieldDigits > 4) fieldDigits = 4;
    const int vmax = (fieldDigits == 4) ? 9999 : 999;
    if (value < 0) {
        strcpy(snew, "---");
    } else {
        if (value > vmax) value = vmax;
        snprintf(snew, sizeof(snew), "%d", value);
    }
    int len = (int)strlen(snew);
    const int pitch = 12 * scale;
    int x0 = x + (fieldDigits - len) * pitch;

    if (oldValue < 0) {
        strcpy(sold, "---");
    } else {
        int ov = oldValue > vmax ? vmax : oldValue;
        snprintf(sold, sizeof(sold), "%d", ov);
    }
    int olen = (int)strlen(sold);
    // выравниваем старое вправо пробелами
    char oldpad[8];
    int pad = len - olen;
    if (pad >= 0) {
        for (int i = 0; i < pad; i++) oldpad[i] = ' ';
        strcpy(oldpad + pad, sold);
    } else {
        // старое число длиннее нового: берём его хвост (раньше здесь писали
        // в oldpad[-1...] - выход за начало массива)
        strcpy(oldpad, sold + (-pad));
    }

    bool rolling = (oldValue >= 0 || value < 0) && prog < 1.0f;
    bool inc = false;
    if (value >= 0 && oldValue >= 0) inc = value > oldValue;
    const int cellH = 14 * scale;

    for (int i = 0; i < len; i++) {
        int dx = x0 + i * pitch;
        char cn = snew[i], co = oldpad[i];
        int dn = (cn == '-') ? 10 : (cn - '0');
        int don = (co == ' ') ? -1 : ((co == '-') ? 10 : (co - '0'));
        if (rolling && cn != co) {
            if (inc) {
                drawBigDigit(u8, dx, y, don, (int)(-prog * cellH + 0.5f), color, scale);
                drawBigDigit(u8, dx, y, dn, (int)((1.0f - prog) * cellH + 0.5f), color, scale);
            } else {
                drawBigDigit(u8, dx, y, don, (int)(prog * cellH + 0.5f), color, scale);
                drawBigDigit(u8, dx, y, dn, (int)(-(1.0f - prog) * cellH + 0.5f), color, scale);
            }
        } else {
            drawBigDigit(u8, dx, y, dn, 0, color, scale);
        }
    }
    return x0 + len * pitch - 2 * scale;
}

void drawBigGlyph(U8G2 &u8, char ch, int x, int y, uint8_t color) {
    int idx = -1;
    if (ch >= '0' && ch <= '9') idx = ch - '0';
    else if (ch == '-') idx = 10;
    else if (ch == '%') idx = 11;
    else if (ch == 'Z') idx = 12;
    else if (ch == 'T') idx = 13;
    else if (ch == 'N') idx = 14;
    if (idx < 0) return;
    const char *const *g = BIG_GLYPHS[idx];
    u8.setDrawColor(color);
    for (int r = 0; r < BIG_H; r++) {
        for (int cix = 0; cix < BIG_W; cix++) {
            if (g[r][cix] == 'X') u8.drawPixel(x + cix, y + r);
        }
    }
    u8.setDrawColor(1);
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
