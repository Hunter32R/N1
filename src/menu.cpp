#include "menu.h"
#include "mainscreen.h"
#include "display.h"
#include "buttons.h"
#include "settings.h"
#include "config.h"
#include "pins.h"
#include "icons.h"

#include <stdio.h>

Menu menu;

// Усреднённый отсчёт АЦП датчика температуры (обновляется в main.cpp)
extern uint16_t adcTempRaw;

static void u8Pixel(void *ctx, int x, int y);

/* ─────────────────────────── графика ─────────────────────────── */

static void drawIcon(U8G2 &u8, uint8_t x, uint8_t y,
                     const uint8_t *bmp, uint8_t color) {
    u8.setDrawColor(color);
    u8.drawXBMP(x, y, 8, 8, bmp);
    u8.setDrawColor(1);
}

static void fmtTime(char *buf, size_t n, uint16_t sec) {
    if (sec >= 3600)    snprintf(buf, n, "%dч", (int)(sec / 3600));
    else if (sec >= 60) snprintf(buf, n, "%dм", (int)(sec / 60));
    else                snprintf(buf, n, "%dс", (int)sec);
}

static int16_t approachI(int16_t v, int16_t target, int16_t step) {
    if (v < target) { v += step; if (v > target) v = target; }
    else if (v > target) { v -= step; if (v < target) v = target; }
    return v;
}

/* Индикатор прокрутки: пунктирная дорожка + бегунок. */
static void drawScrollbar(U8G2 &u8, uint8_t pos, uint8_t total) {
    if (total <= 2) return;

    for (uint8_t y = 0; y < DISP_VISIBLE_H; y += 2) {
        u8.drawPixel(DISP_RIGHT - 1, y);
    }

    uint8_t h = (uint16_t)DISP_VISIBLE_H * 2 / total;
    if (h < 3) h = 3;
    uint8_t y = (uint16_t)(DISP_VISIBLE_H - h) * pos / (total - 1);
    u8.drawBox(DISP_RIGHT - 2, y, 2, h);
}

/* Верхняя видимая строка списка (в кадр помещается DISP_LIST_ROWS строк). */
static uint8_t firstVisible(uint8_t cursor, uint8_t total) {
    const uint8_t vis = DISP_LIST_ROWS;
    if (total <= vis) return 0;
    if (cursor < vis) return 0;
    uint8_t first = cursor - vis + 1;
    if (first > total - vis) first = total - vis;
    return first;
}

/* Строка списка: [иконка] подпись ......... значение.
 * inv — выделенная строка (чёрным по белому). */
static void listRow(U8G2 &u8, uint8_t y, const uint8_t *ic,
                    const char *label, const char *value, bool inv) {
    uint8_t fg = inv ? 0 : 1;

    drawIcon(u8, 3, y, ic, fg);

    u8.setDrawColor(fg);
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(13, y + 7, label);
    u8.drawUTF8(DISP_TEXT_RIGHT - 8 - u8.getUTF8Width(value), y + 7, value);
    u8.setDrawColor(1);
}

/* Начало списка: анимированная подсветка (скользит между строками).
 * Возвращает первую видимую строку и Y подсветки. */
static uint8_t listBegin(U8G2 &u8, uint8_t cursor, uint8_t items,
                         int16_t &hl, uint8_t &hlFirst, int16_t &hy) {
    uint8_t first = firstVisible(cursor, items);

    int16_t target = (int16_t)((cursor - first) * 8 * 4);
    if (first != hlFirst) {
        hl = target;
        hlFirst = first;
    }
    hl = approachI(hl, target, 18);      // ~4 строки/сек при 30 мс на кадр
    hy = hl / 4;

    u8.drawBox(0, (uint8_t)hy, DISP_RIGHT - 5, 8);
    drawScrollbar(u8, cursor, items);
    return first;
}

/* Попадает ли строка в подсвеченную полосу. */
static bool rowInv(uint8_t y, int16_t hy) {
    int16_t c = (int16_t)y + 4;
    return (c >= hy && c < hy + 8);
}

/* Маленькая стрелка вверх/вниз в редакторе. */
static void drawArrow(U8G2 &u8, int x, int y, bool up, bool filled) {
    for (int r = 0; r < 5; r++) {
        int k = up ? r : (4 - r);
        int half = (k == 0) ? 0 : (k == 1 ? 1 : 2);
        if (filled || k < 2) {
            for (int d = -half; d <= half; d++)
                u8.drawPixel(x + 2 + d, y + r);
        }
    }
    // «ножка» стрелки
    for (int r = 2; r < 5; r++) u8.drawPixel(x + 2, y + r);
}

/* Экран редактирования: иконка + подпись сверху, крупное число 8x16. */
static void editScreen(U8G2 &u8, const uint8_t *ic, const char *label,
                       int value, const char *unit) {
    drawIcon(u8, 0, 0, ic, 1);

    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(11, 7, label);

    u8.setFont(u8g2_font_4x6_t_cyrillic);
    const char *hint = "УП/ВН";
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(hint), 20, hint);

    // стрелки-подсказки справа сверху
    drawArrow(u8, 110, 0, true,  buttons.isPressed(BTN_ID_UP));
    drawArrow(u8, 110, 8, false, buttons.isPressed(BTN_ID_DOWN));

    // крупное число 8x16
    int w = drawBigNumber(value, 0, 9, u8Pixel, &u8);

    // единица измерения справа от числа
    int ux = w + 4;
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    if (unit[0] == 'C' && unit[1] == '\0') {
        u8.drawBox(ux, 12, 2, 2);
        u8.drawUTF8(ux, 24, "C");
    } else {
        u8.drawUTF8(ux, 24, unit);
    }
}

/* ─────────────────────────── класс ─────────────────────────── */

Menu::Menu() {
    mode = 0;
    currentScreen = SCREEN_MAIN;
    menuCursor = 0;
    calPointIndex = 0;
    currentTemp = 0;
    targetTemp = TEMP_DEFAULT;
    power = 0;
    voltage = 0;
    current = 0;
    watts = 0;
    sleeping = false;
    heatingOn = false;
    vibro = 0;
    fault = false;
    reached = false;
    editTemp = 0;
    editSleepTemp = 0;
    editSleepTimeout = 0;
    editOffTimeout = 0;
    editCalTemp = 0;
    editBrightness = 200;
    sleepField = 0;
    editSleepValue = 0;
    screenMs = 0;
    hl = 0;
    hlFirst = 0;
    shownTemp = 0;
    shownEdit = 0;
    popMs = 0;
    targetDirty = false;
    targetDirtyMs = 0;
}

void Menu::begin() {
    targetTemp = settings.data.targetTemp;
}

void Menu::beep() {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, BUZZER_FREQ_HZ, BUZZER_BEEP_MS);
    }
}

/* Переход на экран с анимацией «шторки». */
void Menu::go(Screen_t s) {
    if (s == currentScreen) return;
    currentScreen = s;
    screenMs = millis();
    shownEdit = 0;
}

/* Плавное «догоняние» значения редактора. */
static int16_t rollTo(int16_t &shown, int16_t target) {
    shown = approachI(shown, target, 14);
    return shown;
}

/* Изменение цели с главного экрана: значение применяется сразу,
 * а в EEPROM пишется один раз после паузы. */
static void changeTarget(int16_t &target, int16_t delta,
                         bool &dirty, uint32_t &dirtyMs) {
    int16_t v = target + delta;
    if (v > TEMP_MAX) v = TEMP_MAX;
    if (v < TEMP_MIN) v = TEMP_MIN;
    target = v;
    settings.data.targetTemp = v;
    dirty = true;
    dirtyMs = millis();
}

void Menu::handleButtons() {
    ButtonEvent_t up = buttons.getEvent(BTN_ID_UP);
    ButtonEvent_t dn = buttons.getEvent(BTN_ID_DOWN);
    ButtonEvent_t en = buttons.getEvent(BTN_ID_ENTER);

    switch (currentScreen) {
        case SCREEN_MAIN:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                changeTarget(targetTemp, TEMP_STEP, targetDirty, targetDirtyMs);
                popMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                changeTarget(targetTemp, -TEMP_STEP, targetDirty, targetDirtyMs);
                popMs = millis();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS);
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SETTINGS: {
            const uint8_t items = 7;
            if (up == BTN_EVENT_PRESS) {
                if (menuCursor > 0) menuCursor--;
                popMs = millis();
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (menuCursor < items - 1) menuCursor++;
                popMs = millis();
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                beep();
                switch (menuCursor) {
                    case 0:
                        go(SCREEN_SET_TEMP);
                        editTemp = targetTemp;
                        break;
                    case 1:
                        go(SCREEN_SLEEP_CFG);
                        editSleepTemp = settings.data.sleepTemp;
                        editSleepTimeout = settings.data.sleepTimeout;
                        editOffTimeout = settings.data.offTimeout;
                        menuCursor = 0;
                        break;
                    case 2:
                        go(SCREEN_CALIBRATION);
                        calPointIndex = 0;
                        break;
                    case 3:
                        go(SCREEN_BRIGHT);
                        editBrightness = settings.data.brightness;
                        break;
                    case 4:
                        settings.data.buzzerEnabled = !settings.data.buzzerEnabled;
                        settings.save();
                        popMs = millis();
                        break;
                    case 5:
                        /* СБРОС выполняется только удержанием ENTER */
                        break;
                    case 6:
                        go(SCREEN_ABOUT);
                        break;
                }
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                if (menuCursor == 5) {
                    settings.resetToDefaults();
                    settings.save();
                    targetTemp = settings.data.targetTemp;
                    targetDirty = false;
                    display.setBrightness(settings.data.brightness);
                    if (settings.data.buzzerEnabled) {
                        tone(PIN_BUZZER, 1500, 300);
                    }
                    go(SCREEN_MAIN);
                } else {
                    go(SCREEN_MAIN);
                    beep();
                }
            }
            break;
        }

        case SCREEN_SET_TEMP:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                editTemp += TEMP_STEP;
                if (editTemp > TEMP_MAX) editTemp = TEMP_MAX;
                popMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editTemp -= TEMP_STEP;
                if (editTemp < TEMP_MIN) editTemp = TEMP_MIN;
                popMs = millis();
            }
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                targetTemp = editTemp;
                settings.data.targetTemp = targetTemp;
                settings.save();
                targetDirty = false;
                go(SCREEN_SETTINGS);
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SLEEP_CFG: {
            const uint8_t items = 3;
            if (up == BTN_EVENT_PRESS) {
                if (menuCursor > 0) menuCursor--;
                popMs = millis();
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (menuCursor < items - 1) menuCursor++;
                popMs = millis();
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                sleepField = menuCursor;
                if (sleepField == 0)      editSleepValue = editSleepTemp;
                else if (sleepField == 1) editSleepValue = editSleepTimeout / 60;
                else                      editSleepValue = editOffTimeout / 60;
                go(SCREEN_SLEEP_EDIT);
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS);
                menuCursor = 1;
                beep();
            }
            break;
        }

        case SCREEN_SLEEP_EDIT: {
            const int16_t step = (sleepField == 0) ? 10 : 1;
            const int16_t lo   = (sleepField == 0) ? 50 : 1;
            const int16_t hi   = (sleepField == 0) ? 300
                               : (sleepField == 1 ? 30 : 60);

            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                editSleepValue += step;
                if (editSleepValue > hi) editSleepValue = hi;
                popMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editSleepValue -= step;
                if (editSleepValue < lo) editSleepValue = lo;
                popMs = millis();
            }
            if (en == BTN_EVENT_PRESS) {
                if (sleepField == 0) {
                    editSleepTemp = editSleepValue;
                    settings.data.sleepTemp = editSleepValue;
                } else if (sleepField == 1) {
                    editSleepTimeout = editSleepValue * 60;
                    settings.data.sleepTimeout = editSleepTimeout;
                } else {
                    editOffTimeout = editSleepValue * 60;
                    settings.data.offTimeout = editOffTimeout;
                }
                settings.save();
                go(SCREEN_SLEEP_CFG);
                menuCursor = sleepField;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SLEEP_CFG);
                menuCursor = sleepField;
                beep();
            }
            break;
        }

        case SCREEN_CALIBRATION:
            if (up == BTN_EVENT_PRESS) {
                if (calPointIndex > 0) calPointIndex--;
                popMs = millis();
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (calPointIndex < 2) calPointIndex++;
                popMs = millis();
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                go(SCREEN_CAL_POINT);
                if (settings.data.calMask & (1 << calPointIndex)) {
                    editCalTemp = settings.data.calTemp[calPointIndex];
                } else {
                    int t = ((int)currentTemp + 5) / 10 * 10;
                    editCalTemp = (t < 20) ? 100 : t;
                }
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS);
                menuCursor = 2;
                beep();
            }
            break;

        case SCREEN_CAL_POINT:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                editCalTemp += 10;
                if (editCalTemp > 500) editCalTemp = 500;
                popMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editCalTemp -= 10;
                if (editCalTemp < 20) editCalTemp = 20;
                popMs = millis();
            }
            if (en == BTN_EVENT_PRESS) {
                bool dup = false;
                for (uint8_t i = 0; i < 3; i++) {
                    if (i == calPointIndex) continue;
                    if (!(settings.data.calMask & (1 << i))) continue;
                    int d = (int)settings.data.calADC[i] - (int)adcTempRaw;
                    if (d < 5 && d > -5) dup = true;
                }
                if (!dup) {
                    settings.data.calTemp[calPointIndex] = editCalTemp;
                    settings.data.calADC[calPointIndex]  = adcTempRaw;
                    settings.data.calMask |= (1 << calPointIndex);
                    settings.save();
                }
                go(SCREEN_CALIBRATION);
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_CALIBRATION);
                beep();
            }
            break;

        case SCREEN_BRIGHT:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                int v = editBrightness + 20;
                if (v > 255) v = 255;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
                popMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                int v = editBrightness - 20;
                if (v < 40) v = 40;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
                popMs = millis();
            }
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                settings.data.brightness = editBrightness;
                settings.save();
                go(SCREEN_SETTINGS);
                menuCursor = 3;
                beep();
            }
            break;

        case SCREEN_ABOUT:
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS);
                beep();
            }
            break;

        default:
            break;
    }
}

void Menu::update() {
    handleButtons();

    // Плавное «догоняние» температуры на главном экране.
    int16_t t = (currentTemp > 0) ? (int16_t)(currentTemp + 0.5f) : 0;
    shownTemp = approachI(shownTemp, t, 6);

    if (targetDirty && (millis() - targetDirtyMs) >= 800) {
        targetDirty = false;
        settings.save();
    }
}

void Menu::draw() {
    auto& u8 = display.getU8g2();
    u8.clearBuffer();

    // Переход между экранами: «шторка» слева направо.
    uint32_t el = millis() - screenMs;
    if (el < 150) {
        display.setWipe((uint8_t)((el * (DISP_VISIBLE_W + 1)) / 150));
    } else {
        display.setWipe(DISP_VISIBLE_W);
    }

    switch (currentScreen) {
        case SCREEN_MAIN:        drawMainScreen(); break;
        case SCREEN_SETTINGS:    drawSettingsMenu(); break;
        case SCREEN_SET_TEMP:    drawSetTempScreen(); break;
        case SCREEN_SLEEP_CFG:   drawSleepCfgScreen(); break;
        case SCREEN_SLEEP_EDIT:  drawSleepEditScreen(); break;
        case SCREEN_CALIBRATION:
        case SCREEN_CAL_POINT:   drawCalibrationScreen(); break;
        case SCREEN_BRIGHT:      drawBrightScreen(); break;
        case SCREEN_ABOUT:       drawAboutScreen(); break;
        default: break;
    }

    display.update();
}

/* ─────────────────────────── экраны ─────────────────────────── */

static void u8Pixel(void *ctx, int x, int y) {
    ((U8G2 *)ctx)->drawPixel(x, y);
}

void Menu::drawMainScreen() {
    auto& u8 = display.getU8g2();

    MainScreenData d;
    d.temp    = (float)shownTemp;
    d.target  = sleeping ? settings.data.sleepTemp : targetTemp;
    d.mode    = mode;
    d.voltage = voltage;
    d.current = current;
    d.watts   = watts;
    d.vibro   = vibro;
    d.power   = power;
    d.heating = heatingOn;
    d.reached = reached;
    d.fault   = fault;
    d.anim    = millis();

    U8G2 *base = &u8;
    renderMainScreen(d, u8Pixel, base);
}

void Menu::drawSettingsMenu() {
    auto& u8 = display.getU8g2();

    static const char *labels[] = {
        "ТЕМП", "СОН", "КАЛИБР", "ЯРК", "ЗВУК", "СБРОС", "СБОРКА"
    };
    static const uint8_t *icons[] = {
        ic_thermo, ic_moon, ic_target, ic_sun, ic_sound, ic_reset, ic_chip
    };
    const uint8_t items = 7;

    int16_t hy;
    uint8_t first = listBegin(u8, menuCursor, items, hl, hlFirst, hy);
    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        char rowVal[12];
        switch (i) {
            case 0: snprintf(rowVal, sizeof(rowVal), "%d", (int)targetTemp); break;
            case 1: snprintf(rowVal, sizeof(rowVal), "%dC", (int)settings.data.sleepTemp); break;
            case 2: {
                uint8_t n = 0;
                for (uint8_t k = 0; k < 3; k++)
                    if (settings.data.calMask & (1 << k)) n++;
                snprintf(rowVal, sizeof(rowVal), "%d/3", n);
                break;
            }
            case 3: snprintf(rowVal, sizeof(rowVal), "%d%%",
                             (int)((uint16_t)settings.data.brightness * 100 / 255)); break;
            case 4: snprintf(rowVal, sizeof(rowVal), "%s",
                             settings.data.buzzerEnabled ? "ВКЛ" : "ВЫКЛ"); break;
            case 5: snprintf(rowVal, sizeof(rowVal), "УДЕРЖ"); break;
            default: snprintf(rowVal, sizeof(rowVal), "v" FW_VERSION); break;
        }

        listRow(u8, r * 8, icons[i], labels[i], rowVal, rowInv(r * 8, hy));
    }
}

void Menu::drawSetTempScreen() {
    editScreen(display.getU8g2(), ic_thermo, "ЦЕЛЬ",
               rollTo(shownEdit, editTemp), "C");
}

void Menu::drawSleepCfgScreen() {
    auto& u8 = display.getU8g2();

    static const char *labels[] = {"ТЕМП", "СОН", "ВЫКЛ"};
    static const uint8_t *icons[] = {ic_thermo, ic_moon, ic_power};
    const uint8_t items = 3;

    char val[12];
    int16_t hy;
    uint8_t first = listBegin(u8, menuCursor, items, hl, hlFirst, hy);

    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        if (i == 0)      snprintf(val, sizeof(val), "%dC", (int)editSleepTemp);
        else if (i == 1) fmtTime(val, sizeof(val), editSleepTimeout);
        else             fmtTime(val, sizeof(val), editOffTimeout);

        listRow(u8, r * 8, icons[i], labels[i], val, rowInv(r * 8, hy));
    }
}

void Menu::drawSleepEditScreen() {
    static const char *labels[] = {"ТЕМП", "СОН", "ВЫКЛ"};
    static const char *units[]  = {"C", "м", "м"};
    static const uint8_t *icons[] = {ic_thermo, ic_moon, ic_power};

    uint8_t f = sleepField;
    if (f > 2) f = 2;

    editScreen(display.getU8g2(), icons[f], labels[f],
               rollTo(shownEdit, editSleepValue), units[f]);
}

void Menu::drawCalibrationScreen() {
    auto& u8 = display.getU8g2();

    if (currentScreen == SCREEN_CAL_POINT) {
        char lab[16];
        snprintf(lab, sizeof(lab), "T%d A%d", calPointIndex + 1, (int)adcTempRaw);
        editScreen(u8, ic_target, lab, rollTo(shownEdit, editCalTemp), "C");
        return;
    }

    const uint8_t items = 3;
    char val[12];
    int16_t hy;
    uint8_t first = listBegin(u8, calPointIndex, items, hl, hlFirst, hy);

    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        char lab[16];
        if (settings.data.calMask & (1 << i)) {
            snprintf(lab, sizeof(lab), "ТОЧКА%d", i + 1);
            snprintf(val, sizeof(val), "%d", (int)settings.data.calTemp[i]);
        } else {
            snprintf(lab, sizeof(lab), "ТОЧКА%d", i + 1);
            snprintf(val, sizeof(val), "--");
        }
        listRow(u8, r * 8, ic_target, lab, val, rowInv(r * 8, hy));
    }
}

void Menu::drawBrightScreen() {
    uint8_t pct = (uint8_t)((uint16_t)editBrightness * 100 / 255);
    editScreen(display.getU8g2(), ic_sun, "ЯРК",
               rollTo(shownEdit, pct), "%");

    // шкала яркости под числом
    auto& u8 = display.getU8g2();
    u8.drawFrame(0, 28, DISP_TEXT_RIGHT, 3);
    uint8_t w = (uint8_t)((uint16_t)(DISP_TEXT_RIGHT - 2) * pct / 100);
    if (w) u8.drawBox(1, 29, w, 1);
}

void Menu::drawAboutScreen() {
    auto& u8 = display.getU8g2();
    char buf[24];

    drawIcon(u8, 0, 0, ic_chip, 1);
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(11, DISP_LINE1_BASELINE, "ZT-N1");

    const char *ver = "v" FW_VERSION;
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(ver),
                DISP_LINE1_BASELINE, ver);

    // температура и состояние датчика вибрации
    drawIcon(u8, 0, 8, ic_thermo, 1);
    snprintf(buf, sizeof(buf), "%dC", (int)currentTemp);
    u8.drawUTF8(11, DISP_LINE2_BASELINE, buf);

    const char *vs = (vibro > 0) ? "В РУКЕ" : "ПОКОЙ";
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(vs),
                DISP_LINE2_BASELINE, vs);

    snprintf(buf, sizeof(buf), "U%.1fВ", (double)voltage);
    u8.drawUTF8(0, DISP_LINE3_BASELINE, buf);
    snprintf(buf, sizeof(buf), "I%.1fА", (double)current);
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(buf),
                DISP_LINE3_BASELINE, buf);

    snprintf(buf, sizeof(buf), "P%dВт", watts);
    u8.drawUTF8(0, DISP_LINE4_BASELINE, buf);
    const char *st = fault ? "ДАТЧИК!" : (heatingOn ? "НАГРЕВ" : "ГОТОВ");
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(st),
                DISP_LINE4_BASELINE, st);
}
