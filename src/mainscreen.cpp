#include "mainscreen.h"
#include <string.h>
#include <stdio.h>

/* ───────── мелкий шрифт 4x5 (шаг 5 px) ───────── */
struct SmallGlyph { char ch; const char *row[5]; };

static const SmallGlyph SMALL[] = {
    {'0', {".XX.", "X..X", "X..X", "X..X", ".XX."}},
    {'1', {"..X.", ".XX.", "..X.", "..X.", ".XXX"}},
    {'2', {".XX.", "X..X", "..X.", ".X..", "XXXX"}},
    {'3', {"XXX.", "...X", ".XX.", "...X", "XXX."}},
    {'4', {"..XX", ".X.X", "X..X", "XXXX", "...X"}},
    {'5', {"XXXX", "X...", "XXX.", "...X", "XXX."}},
    {'6', {".XXX", "X...", "XXX.", "X..X", ".XX."}},
    {'7', {"XXXX", "...X", "..X.", ".X..", ".X.."}},
    {'8', {".XX.", "X..X", ".XX.", "X..X", ".XX."}},
    {'9', {".XX.", "X..X", ".XXX", "...X", "XXX."}},
    {'A', {".XX.", "X..X", "XXXX", "X..X", "X..X"}},
    {'B', {"XXX.", "X..X", "XXX.", "X..X", "XXX."}},
    {'C', {".XXX", "X...", "X...", "X...", ".XXX"}},
    {'D', {"XXX.", "X..X", "X..X", "X..X", "XXX."}},
    {'E', {"XXXX", "X...", "XXX.", "X...", "XXXX"}},
    {'F', {"XXXX", "X...", "XXX.", "X...", "X..."}},
    {'G', {".XXX", "X...", "X.XX", "X..X", ".XXX"}},
    {'H', {"X..X", "X..X", "XXXX", "X..X", "X..X"}},
    {'I', {"XXX.", ".X..", ".X..", ".X..", "XXX."}},
    {'J', {"..XX", "...X", "...X", "X..X", ".XX."}},
    {'K', {"X..X", "X.X.", "XX..", "X.X.", "X..X"}},
    {'L', {"X...", "X...", "X...", "X...", "XXXX"}},
    {'M', {"X..X", "XXXX", "XXXX", "X..X", "X..X"}},
    {'N', {"X..X", "XX.X", "X.XX", "X..X", "X..X"}},
    {'O', {".XX.", "X..X", "X..X", "X..X", ".XX."}},
    {'P', {"XXX.", "X..X", "XXX.", "X...", "X..."}},
    {'Q', {".XX.", "X..X", "X..X", "X.XX", ".XXX"}},
    {'R', {"XXX.", "X..X", "XXX.", "X.X.", "X..X"}},
    {'S', {".XXX", "X...", ".XX.", "...X", "XXX."}},
    {'T', {"XXXX", ".X..", ".X..", ".X..", ".X.."}},
    {'U', {"X..X", "X..X", "X..X", "X..X", ".XX."}},
    {'V', {"X..X", "X..X", "X..X", ".XX.", ".XX."}},
    {'W', {"X..X", "X..X", "XXXX", "XXXX", "X..X"}},
    {'X', {"X..X", "X..X", ".XX.", "X..X", "X..X"}},
    {'Y', {"X..X", "X..X", ".XX.", ".X..", ".X.."}},
    {'Z', {"XXXX", "...X", ".XX.", "X...", "XXXX"}},
    {'.', {"....", "....", "....", "....", ".X.."}},
    {'-', {"....", "....", ".XX.", "....", "...."}},
    {'^', {".X..", "X.X.", ".X..", "....", "...."}},      // градус
    {'#', {"..X.", ".X..", "XXX.", ".X..", "X..."}},      // молния
};

static const SmallGlyph *findSmall(char c) {
    for (unsigned i = 0; i < sizeof(SMALL) / sizeof(SMALL[0]); i++)
        if (SMALL[i].ch == c) return &SMALL[i];
    return 0;
}

/* Рисует символ 4x5 в (x,y). Возвращает шаг по X. */
static int drawSmallChar(PixelFn px, void *ctx, int x, int y, char c) {
    const SmallGlyph *g = findSmall(c);
    if (g) {
        for (int r = 0; r < 5; r++)
            for (int k = 0; k < 4; k++)
                if (g->row[r][k] == 'X') px(ctx, x + k, y + r);
    }
    return 5;
}

static int drawSmallText(PixelFn px, void *ctx, int x, int y, const char *s) {
    while (*s) x += drawSmallChar(px, ctx, x, y, *s++);
    return x;
}

static int smallWidth(const char *s) {          // ширина без хвостового пробела
    int n = (int)strlen(s);
    return n ? n * 5 - 1 : 0;
}

/* ───────── крупные цифры 8x8 ───────── */
static const char *const BIG[10][8] = {
    {".XXXXXX.", "XX....XX", "XX....XX", "XX....XX", "XX....XX", "XX....XX", "XX....XX", ".XXXXXX."}, // 0
    {"...XX...", ".XXXX...", "...XX...", "...XX...", "...XX...", "...XX...", "...XX...", ".XXXXXX."}, // 1
    {".XXXXXX.", "XX....XX", "......XX", ".....XX.", "...XXX..", "..XX....", ".XX.....", "XXXXXXXX"}, // 2
    {".XXXXXX.", "XX....XX", "......XX", "..XXXXX.", "......XX", "......XX", "XX....XX", ".XXXXXX."}, // 3
    {"....XXX.", "...XXXX.", "..XX.XX.", ".XX..XX.", "XXXXXXXX", ".....XX.", ".....XX.", ".....XX."}, // 4
    {"XXXXXXXX", "XX......", "XX......", "XXXXXX..", "......XX", "......XX", "XX....XX", ".XXXXXX."}, // 5
    {"..XXXXX.", ".XX.....", "XX......", "XXXXXXX.", "XX....XX", "XX....XX", "XX....XX", ".XXXXXX."}, // 6
    {"XXXXXXXX", "......XX", ".....XX.", "....XX..", "...XX...", "...XX...", "..XX....", "..XX...."}, // 7
    {".XXXXXX.", "XX....XX", "XX....XX", ".XXXXXX.", "XX....XX", "XX....XX", "XX....XX", ".XXXXXX."}, // 8
    {".XXXXXX.", "XX....XX", "XX....XX", ".XXXXXXX", "......XX", ".....XX.", "....XX..", ".XXXX..."}, // 9
};
static const char *const BIG_DASH[8] = {"........", "........", "........", ".XXXXXX.", ".XXXXXX.", "........", "........", "........"};

static void drawBigGlyph(PixelFn px, void *ctx, int x, int y, const char *const *g) {
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 8; k++)
            if (g[r][k] == 'X') px(ctx, x + k, y + r);
}

/* ───────── экран ───────── */
void renderMainScreen(const MainScreenData &d, PixelFn px, void *ctx) {
    char buf[16];

    /* левая колонка: режим / питание / мощность (строки на y = 0, 6, 11) */
    const char *mode = "OFF";
    switch (d.mode) {
        case MODE_IDLE:   mode = "IDL"; break;
        case MODE_SOLDER: mode = "SOL"; break;
        case MODE_SLEEP:  mode = "SLP"; break;
        default:          mode = "OFF"; break;
    }
    drawSmallText(px, ctx, 0, 0, mode);

    int v = (int)(d.voltage + 0.5f);
    if (v < 0) v = 0;
    if (v > 99) v = 99;
    drawSmallChar(px, ctx, 0, 6, '#');
    snprintf(buf, sizeof(buf), "%dV", v);
    drawSmallText(px, ctx, 4, 6, buf);

    int w = d.watts;
    if (w < 0) w = 0;
    if (w > 999) w = 999;
    snprintf(buf, sizeof(buf), "%dW", w);
    drawSmallText(px, ctx, 0, 11, buf);

    /* температура крупно, выравнивание по правому краю трёх разрядов */
    const int bx = 26, by = 4;
    if (d.temp < 10.0f) {
        for (int i = 0; i < 3; i++) drawBigGlyph(px, ctx, bx + i * 9, by, BIG_DASH);
    } else {
        int t = (int)(d.temp + 0.5f);
        if (t > 999) t = 999;
        int hundreds = t / 100, tens = (t / 10) % 10, ones = t % 10;
        if (hundreds) drawBigGlyph(px, ctx, bx, by, BIG[hundreds]);
        if (hundreds || tens) drawBigGlyph(px, ctx, bx + 9, by, BIG[tens]);
        drawBigGlyph(px, ctx, bx + 18, by, BIG[ones]);
    }

    /* °C у нижнего края цифр */
    drawSmallChar(px, ctx, 54, 6, '^');
    drawSmallChar(px, ctx, 58, 7, 'C');

    /* уставка справа вверху */
    snprintf(buf, sizeof(buf), "SET%d", (int)d.target);
    drawSmallText(px, ctx, 89 - smallWidth(buf) + 1, 0, buf);
}
