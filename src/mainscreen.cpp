#include "mainscreen.h"
#include "display_hw.h"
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

/* ───────── крупные цифры 8x8 (рисуются в 16 px высотой) ───────── */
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
static const char *const BIG_DASH[8] = {"........", "........", "........", "........", ".XXXXXX.", "........", "........", "........"};

/* 8x8 -> 8x16: каждая строка рисуется дважды. */
static void drawTallGlyph(PixelFn px, void *ctx, int x, int y,
                          const char *const *g) {
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 8; k++)
            if (g[r][k] == 'X') {
                px(ctx, x + k, y + 2 * r);
                px(ctx, x + k, y + 2 * r + 1);
            }
}

int drawBigNumber(int value, int x, int y, PixelFn px, void *ctx) {
    if (value < 0) {
        for (int i = 0; i < 3; i++)
            drawTallGlyph(px, ctx, x + i * 9, y, BIG_DASH);
        return 3 * 9 - 1;
    }
    if (value > 999) value = 999;

    char s[6];
    snprintf(s, sizeof(s), "%d", value);
    int n = (int)strlen(s);
    for (int i = 0; i < n; i++)
        drawTallGlyph(px, ctx, x + i * 9, y, BIG[s[i] - '0']);
    return n * 9 - 1;
}

/* Полоса прогрева до уставки. */
static void drawProgress(PixelFn px, void *ctx, int x, int y, int w, int h,
                         int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    for (int i = 0; i < w; i++) { px(ctx, x + i, y); px(ctx, x + i, y + h - 1); }
    for (int i = 0; i < h; i++) { px(ctx, x, y + i); px(ctx, x + w - 1, y + i); }

    int fill = (w - 2) * pct / 100;
    for (int i = 0; i < fill; i++)
        for (int j = 0; j < h - 2; j++)
            px(ctx, x + 1 + i, y + 1 + j);
}

/* ───────── экран ───────── */
void renderMainScreen(const MainScreenData &d, PixelFn px, void *ctx) {
    char buf[20];

    /* верхняя строка: режим слева, уставка справа */
    const char *mode = "OFF";
    switch (d.mode) {
        case MODE_IDLE:   mode = "IDL"; break;
        case MODE_SOLDER: mode = "SOL"; break;
        case MODE_SLEEP:  mode = "SLP"; break;
        default:          mode = "OFF"; break;
    }
    drawSmallText(px, ctx, 0, 0, mode);

    snprintf(buf, sizeof(buf), "SET%d", (int)d.target);
    drawSmallText(px, ctx, DISP_TEXT_RIGHT - smallWidth(buf) + 1, 0, buf);

    /* крупная температура 8x16: x = 0..26, y = 6..21 */
    int t = (d.temp < 10.0f) ? -1 : (int)(d.temp + 0.5f);
    int tw = drawBigNumber(t, 0, 6, px, ctx);

    /* °C справа сверху от цифр */
    int ux = tw + 2;
    drawSmallChar(px, ctx, ux, 5, '^');
    drawSmallChar(px, ctx, ux + 1, 9, 'C');

    /* правый столбик: напряжение / ток / мощность */
    int v10 = (int)(d.voltage * 10.0f + 0.5f);
    if (v10 < 0) v10 = 0;
    if (v10 > 999) v10 = 999;
    snprintf(buf, sizeof(buf), "%d.%dV", v10 / 10, v10 % 10);
    drawSmallText(px, ctx, DISP_TEXT_RIGHT - smallWidth(buf) + 1, 11, buf);

    int c10 = (int)(d.current * 10.0f + 0.5f);
    if (c10 < 0) c10 = 0;
    if (c10 > 999) c10 = 999;
    snprintf(buf, sizeof(buf), "%d.%dA", c10 / 10, c10 % 10);
    drawSmallText(px, ctx, DISP_TEXT_RIGHT - smallWidth(buf) + 1, 18, buf);

    int w = d.watts;
    if (w < 0) w = 0;
    if (w > 999) w = 999;
    snprintf(buf, sizeof(buf), "%dW", w);
    drawSmallText(px, ctx, DISP_TEXT_RIGHT - smallWidth(buf) + 1, 25, buf);

    /* полоса прогрева: текущая температура к уставке */
    int pct = 0;
    if ((d.mode == MODE_SOLDER || d.mode == MODE_SLEEP) &&
        d.target > 0 && d.temp > 0) {
        pct = (int)(d.temp * 100.0f / (float)d.target);
    }
    drawProgress(px, ctx, 0, 24, 58, 6, pct);
}
