#include "mainscreen.h"
#include "ui_draw.h"
#include "icons.h"
#include <stdio.h>

void renderMainScreen(const MainScreenData &d, U8G2 &u8) {
    char buf[20];

    /* ── слева сверху: молния + напряжение, ниже ток (шрифт 7x13) ── */
    drawBitmap(u8, 0, 0, ic_bolt, 1);
    int volts = (int)(d.voltage + 0.5f);
    if (volts < 0) volts = 0;
    snprintf(buf, sizeof(buf), "%dV", volts);
    drawText(u8, 10, 9, buf, u8g2_font_7x13_t_cyrillic, 1);

    float cur = d.current < 0.0f ? 0.0f : d.current;
    snprintf(buf, sizeof(buf), "%.1fA", (double)cur);
    drawText(u8, 1, 20, buf, u8g2_font_7x13_t_cyrillic, 1);

    if (d.showSetpoint) {
        /* ── установка: уставка крупно (x2) по центру, без лишнего ── */
        drawBigNumber(u8, d.fault ? -1 : d.tempShown, 32, 1,
                      d.rollFrom, d.rollProg, 1, 2);
    } else {
        /* ── по центру: текущая температура ── */
        drawBigNumber(u8, d.fault ? -1 : d.tempShown, 34, 9,
                      d.rollFrom, d.rollProg, 1);
        drawDegreeC(u8, 70, 11, 1);

        /* ── иконка состояния справа от температуры ── */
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

        /* ── вибрация сверху справа: значок ((•)) строго симметричен
         * (центр 108..111, ось между колонками, зеркало x -> 219-x) ── */
        const int cx = 108;
        u8.setDrawColor(1);
        u8.drawBox(cx, 2, 4, 9);
        if (d.vibro == 0) {
            // покой: дуги пунктирные, медленно меняют положение (800 мс)
            int base = (((d.anim / 800) % 2) == 0) ? 104 : 102;
            for (int yy = 3; yy <= 9; yy += 2) {
                u8.drawBox(base, yy, 2, 1);
                u8.drawBox(219 - (base + 1), yy, 2, 1);
            }
        } else {
            uint32_t step = (d.vibro >= 3) ? 110 : ((d.vibro == 2) ? 170 : 260);
            uint32_t phase = (d.anim / step) % 3;
            if (phase == 0) {
                u8.drawBox(104, 3, 2, 7);
                u8.drawBox(219 - 105, 3, 2, 7);
            } else if (phase == 1) {
                static const int8_t arcL[7][2] = {{1,0},{0,1},{0,2},{0,3},{0,4},{0,5},{1,6}};
                for (int i = 0; i < 7; i++) {
                    int x1 = 102 + arcL[i][0];
                    int yy = 3 + arcL[i][1];
                    u8.drawPixel(x1, yy);
                    u8.drawPixel(x1 + 1, yy);
                    u8.drawPixel(219 - x1, yy);
                    u8.drawPixel(219 - (x1 + 1), yy);
                }
            } else {
                static const int8_t arcL[7][2] = {{2,0},{1,1},{0,2},{0,3},{0,4},{1,5},{2,6}};
                for (int i = 0; i < 7; i++) {
                    int x1 = 98 + arcL[i][0];
                    int yy = 3 + arcL[i][1];
                    u8.drawPixel(x1, yy);
                    u8.drawPixel(219 - x1, yy);
                }
            }
        }
        u8.setDrawColor(1);
    }

    /* ── шкала мощности внизу ── */
    int fillPower = d.heating ? (int)d.power : 0;
    u8.setDrawColor(1);
    u8.drawHLine(0, 28, UI_W);
    u8.drawHLine(0, 31, UI_W);
    u8.drawVLine(0, 29, 2);
    u8.drawVLine(UI_W - 1, 29, 2);
    if (fillPower > 0) {
        int fw = (UI_W - 2) * fillPower / 100;
        if (fw > 0) u8.drawBox(1, 29, fw, 2);
        if (!d.showSetpoint) {   // при установке цифры крупные — текст % не нужен
            snprintf(buf, sizeof(buf), "%d%%", fillPower);
            drawTextR(u8, UI_RIGHT, 26, buf, u8g2_font_7x13_t_cyrillic, 1);
        }
    }
    u8.setDrawColor(1);
}
