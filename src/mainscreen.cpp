#include "mainscreen.h"
#include "ui_draw.h"
#include "icons.h"
#include <stdio.h>

/* Полноэкранное сообщение о неисправности: крупная мигающая иконка,
 * заголовок и подсказка, что делать (словами, без сокращений). */
static void renderFault(const MainScreenData &d, U8G2 &u8) {
    const char *title;
    const char *hint;
    switch (d.fault) {
        case FAULT_SENSOR:
            title = "НЕТ ДАТЧИКА";  hint = "ПРОВЕРЬТЕ ЖАЛО";  break;
        case FAULT_OVERTEMP:
            title = "ПЕРЕГРЕВ";     hint = "НАГРЕВ ОТКЛЮЧЕН"; break;
        default:
            title = "НЕТ НАГРЕВА";  hint = "НАЖМИТЕ ВВОД";    break;
    }
    if (((d.anim / 450) % 2) == 0) {
        drawBitmapScaled(u8, 4, 2, ic_warn, 2, 1);
    }
    drawText(u8, 36, 15, title, u8g2_font_7x13_t_cyrillic, 1);
    drawText(u8, 36, 28, hint, u8g2_font_5x7_t_cyrillic, 1);
}

void renderMainScreen(const MainScreenData &d, U8G2 &u8) {
    char buf[20];

    if (d.fault) {
        renderFault(d, u8);
        return;
    }

    /* ── строка состояния сверху по центру: слово слева, уставка справа ── */
    {
        const char *word = "ВЫКЛЮЧЕН";
        switch (d.mode) {
            case MODE_SOLDER: word = d.reached ? "ГОТОВО" : "НАГРЕВ"; break;
            case MODE_SLEEP:  word = "СОН"; break;
            case MODE_IDLE:   word = "ОЖИДАНИЕ"; break;
            default:          word = "ВЫКЛЮЧЕН"; break;
        }
        const uint8_t *f5 = u8g2_font_5x7_t_cyrillic;
        bool coldMode = (d.mode == MODE_IDLE || d.mode == MODE_OFF);
        if (coldMode && d.tempShown > 55 && ((d.anim / 1500) % 2) == 1) {
            // нагрев выключен, но жало ещё горячее: предупреждаем об ожоге
            drawText(u8, 33, 7, "ЖАЛО ГОРЯЧЕЕ", f5, 1);
        } else if (!d.calibrated && coldMode && ((d.anim / 2500) % 2) == 1) {
            // подсказка вместо слова: температура без калибровки неточна
            drawText(u8, 33, 7, "НУЖНА КАЛИБРОВКА", f5, 1);
        } else {
            drawText(u8, 33, 7, word, f5, 1);
            snprintf(buf, sizeof(buf), "%d", (int)d.target);
            u8.setFont(f5);
            int tw = u8.getUTF8Width(buf);
            int tx = 96 - tw;
            drawText(u8, tx, 7, buf, f5, 1);
            // маленькая стрелка «→» перед уставкой
            u8.setDrawColor(1);
            u8.drawHLine(tx - 6, 4, 4);
            u8.drawPixel(tx - 4, 3);
            u8.drawPixel(tx - 4, 5);
        }
    }

    /* ── слева сверху: только показания напряжения и тока, без значков
     * и без сокращений (верхнее число — вольты, нижнее — амперы) ── */
    int volts = (int)(d.voltage + 0.5f);
    if (volts < 0) volts = 0;
    snprintf(buf, sizeof(buf), "%d", volts);
    drawText(u8, 1, 9, buf, u8g2_font_7x13_t_cyrillic, 1);

    float cur = d.current < 0.0f ? 0.0f : d.current;
    snprintf(buf, sizeof(buf), "%.1f", (double)cur);
    drawText(u8, 1, 20, buf, u8g2_font_7x13_t_cyrillic, 1);

    {
        /* ── по центру: текущая температура ── */
        drawBigNumber(u8, d.tempShown, 34, 11,
                      d.rollFrom, d.rollProg, 1);
        // без °C: только сами цифры температуры

        /* ── иконка состояния справа от температуры ── */
        const int ix = 84, iy = 13;
        if (d.mode == MODE_SOLDER && d.reached) {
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
        snprintf(buf, sizeof(buf), "%d", fillPower);   // только число над шкалой
        drawTextR(u8, UI_RIGHT, 26, buf, u8g2_font_7x13_t_cyrillic, 1);
    }
    u8.setDrawColor(1);
}
