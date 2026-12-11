#include "mainscreen.h"
#include "ui_draw.h"
#include "icons.h"
#include <stdio.h>

void renderMainScreen(const MainScreenData &d, U8G2 &u8) {
    char buf[20];

    /* ── верхняя строка: режим слева, уставка справа ── */
    const char *mode = "OFF";
    switch (d.mode) {
        case MODE_IDLE:   mode = "IDL"; break;
        case MODE_SOLDER: mode = "SOL"; break;
        case MODE_SLEEP:  mode = "SLP"; break;
        default:          mode = "OFF"; break;
    }
    drawText(u8, 1, 10, mode, u8g2_font_7x13_t_cyrillic, 1);

    snprintf(buf, sizeof(buf), "SET%d", (int)d.target);
    drawTextR(u8, UI_RIGHT, 10, buf, u8g2_font_7x13_t_cyrillic, 1);
    if (d.setUnderline) {
        u8.setFont(u8g2_font_7x13_t_cyrillic);
        int sx = UI_RIGHT - u8.getUTF8Width(buf);
        u8.setDrawColor(1);
        u8.drawBox(sx - 1, 12, UI_RIGHT - sx + 2, 2);
        u8.setDrawColor(1);
    }

    /* ── левый столбик: молния + напряжение, ток ── */
    drawBitmap(u8, 0, 13, ic_bolt, 1, 8);
    int volts = (int)(d.voltage + 0.5f);
    if (volts < 0) volts = 0;
    snprintf(buf, sizeof(buf), "%dV", volts);
    drawText(u8, 13, 20, buf, u8g2_font_5x7_t_cyrillic, 1);

    float cur = d.current < 0.0f ? 0.0f : d.current;
    snprintf(buf, sizeof(buf), "%.1fA", (double)cur);
    drawText(u8, 1, 28, buf, u8g2_font_5x7_t_cyrillic, 1);

    /* ── крупная температура с прокруткой цифр ── */
    drawBigNumber(u8, d.fault ? -1 : d.tempShown, 34, 11,
                  d.rollFrom, d.rollProg, 1);
    drawDegreeC(u8, 70, 13, 1);

    /* ── иконка состояния справа от °C ── */
    const int ix = 84, iy = 13;
    if (d.fault) {
        if (((d.anim / 350) % 2) == 0) drawBitmap(u8, ix, iy, ic_warn, 1);
    } else if (d.mode == MODE_SOLDER && d.reached) {
        if (d.reachedAgoMs < 200) {
            // «поп»: увеличенная (дублированная) галочка
            drawBitmap(u8, ix, iy, ic_check, 1);
            drawBitmap(u8, ix + 1, iy, ic_check, 1);
            drawBitmap(u8, ix, iy + 1, ic_check, 1);
            drawBitmap(u8, ix + 1, iy + 1, ic_check, 1);
        } else {
            drawBitmap(u8, ix, iy, ic_check, 1);
        }
    } else if (d.mode == MODE_SLEEP) {
        drawBitmap(u8, ix, iy, ic_moon, 1);
        if (((d.anim / 700) % 2) == 0) {
            drawText(u8, ix + 9, iy + 6, "z", u8g2_font_5x7_t_cyrillic, 1);
        }
    } else if (d.mode == MODE_IDLE) {
        drawBitmap(u8, ix, iy, ic_hourglass, 1);
    } else if (d.mode == MODE_OFF) {
        drawBitmap(u8, ix, iy, ic_power, 1);
    } else {
        // SOL: пламя по мощности, иначе маленькая «капля»
        if (d.heating && d.power >= 40) {
            drawBitmap(u8, ix, iy,
                       ((d.anim / 150) % 2) ? ic_flame_big2 : ic_flame_big, 1);
        } else {
            drawBitmap(u8, ix + 2, iy + 2, ic_flame_small, 1);
        }
    }

    /* ── вибрация: тот же значок ((•)), но в покое — спокойный:
     * центральный столбик как обычно, дуги пунктирные и лишь медленно
     * меняют положение (800 мс), без расходящихся волн. ── */
    if (d.vibro == 0) {
        u8.setDrawColor(1);
        u8.drawBox(109, 14, 4, 10);
        if (((d.anim / 800) % 2) == 0) {
            for (int yy = 15; yy <= 22; yy += 2) {
                u8.drawBox(104, yy, 2, 1);
                u8.drawBox(115, yy, 2, 1);
            }
        } else {
            for (int yy = 15; yy <= 22; yy += 2) {
                u8.drawBox(102, yy, 2, 1);
                u8.drawBox(117, yy, 2, 1);
            }
        }
        u8.setDrawColor(1);
    } else {
        u8.setDrawColor(1);
        u8.drawBox(109, 14, 4, 10);
        uint32_t step = (d.vibro >= 3) ? 110 : ((d.vibro == 2) ? 170 : 260);
        uint32_t phase = (d.anim / step) % 3;
        if (phase == 0) {
            u8.drawBox(104, 15, 2, 8);
            u8.drawBox(115, 15, 2, 8);
        } else if (phase == 1) {
            static const int8_t arcL[7][2] = {{1,0},{0,1},{0,2},{0,3},{0,4},{0,5},{1,6}};
            static const int8_t arcR[7][2] = {{0,0},{1,1},{1,2},{1,3},{1,4},{1,5},{0,6}};
            for (int i = 0; i < 7; i++) {
                u8.drawPixel(102 + arcL[i][0], 15 + arcL[i][1]);
                u8.drawPixel(103 + arcL[i][0], 15 + arcL[i][1]);
                u8.drawPixel(117 + arcR[i][0], 15 + arcR[i][1]);
                u8.drawPixel(118 + arcR[i][0], 15 + arcR[i][1]);
            }
        } else {
            static const int8_t arcL[7][2] = {{2,0},{1,1},{0,2},{0,3},{0,4},{1,5},{2,6}};
            static const int8_t arcR[7][2] = {{0,0},{1,1},{2,2},{2,3},{2,4},{1,5},{0,6}};
            for (int i = 0; i < 7; i++) {
                u8.drawPixel(99 + arcL[i][0], 15 + arcL[i][1]);
                u8.drawPixel(118 + arcR[i][0], 15 + arcR[i][1]);
            }
        }
        u8.setDrawColor(1);
    }
}
