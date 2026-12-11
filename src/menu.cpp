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
 * selected — строка инвертируется целиком. */
static void listRow(U8G2 &u8, uint8_t y, const uint8_t *ic,
                    const char *label, const char *value, bool selected) {
    uint8_t fg = selected ? 0 : 1;

    if (selected) {
        u8.drawBox(0, y, DISP_RIGHT - 2, 8);
    }

    drawIcon(u8, 1, y, ic, fg);

    u8.setDrawColor(fg);
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(11, y + 7, label);
    u8.drawUTF8(DISP_TEXT_RIGHT - 6 - u8.getUTF8Width(value), y + 7, value);

    u8.setDrawColor(1);
}

/* Экран редактирования: иконка + подпись сверху, крупное число 8x16. */
static void editScreen(U8G2 &u8, const uint8_t *ic, const char *label,
                       int value, const char *unit) {
    drawIcon(u8, 0, 0, ic, 1);

    u8.setFont(u8g2_font_5x7_t_cyrillic);
    u8.drawUTF8(11, 7, label);

    u8.setFont(u8g2_font_4x6_t_cyrillic);
    const char *hint = "УП/ВН";
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(hint), 7, hint);

    // крупное число 8x16 в нижней части экрана (y = 12..27)
    int w = drawBigNumber(value, 0, 12, u8Pixel, &u8);

    // единица измерения справа от числа
    int ux = w + 4;
    u8.setFont(u8g2_font_5x7_t_cyrillic);
    if (unit[0] == 'C' && unit[1] == '\0') {
        u8.drawBox(ux, 20, 2, 2);          // значок градуса
        u8.drawUTF8(ux, 27, "C");
    } else {
        u8.drawUTF8(ux, 27, unit);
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
    editTemp = 0;
    editSleepTemp = 0;
    editSleepTimeout = 0;
    editOffTimeout = 0;
    editCalTemp = 0;
    editBrightness = 200;
    sleepField = 0;
    editSleepValue = 0;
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
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                changeTarget(targetTemp, -TEMP_STEP, targetDirty, targetDirtyMs);
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SETTINGS: {
            const uint8_t items = 7;
            if (up == BTN_EVENT_PRESS) {
                if (menuCursor > 0) menuCursor--;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (menuCursor < items - 1) menuCursor++;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                beep();
                switch (menuCursor) {
                    case 0:
                        currentScreen = SCREEN_SET_TEMP;
                        editTemp = targetTemp;
                        break;
                    case 1:
                        currentScreen = SCREEN_SLEEP_CFG;
                        editSleepTemp = settings.data.sleepTemp;
                        editSleepTimeout = settings.data.sleepTimeout;
                        editOffTimeout = settings.data.offTimeout;
                        menuCursor = 0;
                        break;
                    case 2:
                        currentScreen = SCREEN_CALIBRATION;
                        calPointIndex = 0;
                        break;
                    case 3:
                        currentScreen = SCREEN_BRIGHT;
                        editBrightness = settings.data.brightness;
                        break;
                    case 4:
                        settings.data.buzzerEnabled = !settings.data.buzzerEnabled;
                        settings.save();
                        break;
                    case 5:
                        /* СБРОС выполняется только удержанием ENTER */
                        break;
                    case 6:
                        currentScreen = SCREEN_ABOUT;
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
                    currentScreen = SCREEN_MAIN;
                } else {
                    currentScreen = SCREEN_MAIN;
                    beep();
                }
            }
            break;
        }

        case SCREEN_SET_TEMP:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                editTemp += TEMP_STEP;
                if (editTemp > TEMP_MAX) editTemp = TEMP_MAX;
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editTemp -= TEMP_STEP;
                if (editTemp < TEMP_MIN) editTemp = TEMP_MIN;
            }
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                targetTemp = editTemp;
                settings.data.targetTemp = targetTemp;
                settings.save();
                targetDirty = false;
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SLEEP_CFG: {
            const uint8_t items = 3;
            if (up == BTN_EVENT_PRESS) {
                if (menuCursor > 0) menuCursor--;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (menuCursor < items - 1) menuCursor++;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                sleepField = menuCursor;
                if (sleepField == 0)      editSleepValue = editSleepTemp;
                else if (sleepField == 1) editSleepValue = editSleepTimeout / 60;
                else                      editSleepValue = editOffTimeout / 60;
                currentScreen = SCREEN_SLEEP_EDIT;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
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
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editSleepValue -= step;
                if (editSleepValue < lo) editSleepValue = lo;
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
                currentScreen = SCREEN_SLEEP_CFG;
                menuCursor = sleepField;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SLEEP_CFG;
                menuCursor = sleepField;
                beep();
            }
            break;
        }

        case SCREEN_CALIBRATION:
            if (up == BTN_EVENT_PRESS) {
                if (calPointIndex > 0) calPointIndex--;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                if (calPointIndex < 2) calPointIndex++;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                currentScreen = SCREEN_CAL_POINT;
                if (settings.data.calMask & (1 << calPointIndex)) {
                    editCalTemp = settings.data.calTemp[calPointIndex];
                } else {
                    // точка ещё не откалибрована: начинаем с текущих показаний
                    int t = ((int)currentTemp + 5) / 10 * 10;
                    editCalTemp = (t < 20) ? 100 : t;
                }
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 2;
                beep();
            }
            break;

        case SCREEN_CAL_POINT:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                editCalTemp += 10;
                if (editCalTemp > 500) editCalTemp = 500;
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                editCalTemp -= 10;
                if (editCalTemp < 20) editCalTemp = 20;
            }
            if (en == BTN_EVENT_PRESS) {
                // Запоминаем пару: ТЕКУЩИЙ отсчёт АЦП <-> температура по
                // образцовому термометру, которую ввёл пользователь.
                bool dup = false;
                for (uint8_t i = 0; i < 3; i++) {
                    if (i == calPointIndex) continue;
                    if (!(settings.data.calMask & (1 << i))) continue;
                    int d = (int)settings.data.calADC[i] - (int)adcTempRaw;
                    if (d < 5 && d > -5) dup = true;   // слишком близко к другой точке
                }
                if (!dup) {
                    settings.data.calTemp[calPointIndex] = editCalTemp;
                    settings.data.calADC[calPointIndex]  = adcTempRaw;
                    settings.data.calMask |= (1 << calPointIndex);
                    settings.save();
                }
                currentScreen = SCREEN_CALIBRATION;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_CALIBRATION;
                beep();
            }
            break;

        case SCREEN_BRIGHT:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                int v = editBrightness + 20;
                if (v > 255) v = 255;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                int v = editBrightness - 20;
                if (v < 40) v = 40;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
            }
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                settings.data.brightness = editBrightness;
                settings.save();
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 3;
                beep();
            }
            break;

        case SCREEN_ABOUT:
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                beep();
            }
            break;

        default:
            break;
    }
}

void Menu::update() {
    handleButtons();

    if (targetDirty && (millis() - targetDirtyMs) >= 800) {
        targetDirty = false;
        settings.save();
    }
}

void Menu::draw() {
    auto& u8 = display.getU8g2();
    u8.clearBuffer();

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

// Главный экран как в оригинальной прошивке (см. mainscreen.cpp).
void Menu::drawMainScreen() {
    auto& u8 = display.getU8g2();

    MainScreenData d;
    d.temp    = currentTemp;
    d.target  = sleeping ? settings.data.sleepTemp : targetTemp;
    d.mode    = mode;
    d.voltage = voltage;
    d.current = current;
    d.watts   = watts;

    U8G2 *base = &u8;
    renderMainScreen(d, u8Pixel, base);
}

void Menu::drawSettingsMenu() {
    auto& u8 = display.getU8g2();

    static const char *labels[] = {
        "ТЕМП", "СОН", "КАЛИБР", "ЯРКОСТЬ", "ЗВУК", "СБРОС", "СБОРКА"
    };
    static const uint8_t *icons[] = {
        ic_thermo, ic_moon, ic_target, ic_sun, ic_sound, ic_reset, ic_chip
    };
    const uint8_t items = 7;

    uint8_t first = firstVisible(menuCursor, items);
    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        char rowVal[12];
        switch (i) {
            case 0: snprintf(rowVal, sizeof(rowVal), "%d", (int)targetTemp); break;
            case 1: snprintf(rowVal, sizeof(rowVal), "%d", (int)settings.data.sleepTemp); break;
            case 2: snprintf(rowVal, sizeof(rowVal), "3"); break;
            case 3: snprintf(rowVal, sizeof(rowVal), "%d%%",
                             (int)((uint16_t)settings.data.brightness * 100 / 255)); break;
            case 4: snprintf(rowVal, sizeof(rowVal), "%s",
                             settings.data.buzzerEnabled ? "ВКЛ" : "ВЫКЛ"); break;
            case 5: snprintf(rowVal, sizeof(rowVal), "УДЕРЖ"); break;
            default: snprintf(rowVal, sizeof(rowVal), "v" FW_VERSION); break;
        }

        listRow(u8, r * 8, icons[i], labels[i], rowVal, i == menuCursor);
    }

    drawScrollbar(u8, menuCursor, items);
}

void Menu::drawSetTempScreen() {
    editScreen(display.getU8g2(), ic_thermo, "ЦЕЛЬ", editTemp, "C");
}

void Menu::drawSleepCfgScreen() {
    auto& u8 = display.getU8g2();

    static const char *labels[] = {"ТЕМП", "СОН", "ВЫКЛ"};
    static const uint8_t *icons[] = {ic_thermo, ic_moon, ic_power};
    const uint8_t items = 3;

    char val[12];
    uint8_t first = firstVisible(menuCursor, items);

    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        if (i == 0)      snprintf(val, sizeof(val), "%d", (int)editSleepTemp);
        else if (i == 1) fmtTime(val, sizeof(val), editSleepTimeout);
        else             fmtTime(val, sizeof(val), editOffTimeout);

        listRow(u8, r * 8, icons[i], labels[i], val, i == menuCursor);
    }

    drawScrollbar(u8, menuCursor, items);
}

void Menu::drawSleepEditScreen() {
    static const char *labels[] = {"ТЕМП", "СОН", "ВЫКЛ"};
    static const char *units[]  = {"C", "м", "м"};
    static const uint8_t *icons[] = {ic_thermo, ic_moon, ic_power};

    uint8_t f = sleepField;
    if (f > 2) f = 2;

    editScreen(display.getU8g2(), icons[f], labels[f], editSleepValue, units[f]);
}

void Menu::drawCalibrationScreen() {
    auto& u8 = display.getU8g2();

    if (currentScreen == SCREEN_CAL_POINT) {
        char lab[16];
        snprintf(lab, sizeof(lab), "T%d A%d", calPointIndex + 1, (int)adcTempRaw);
        editScreen(u8, ic_target, lab, editCalTemp, "C");
        return;
    }

    const uint8_t items = 3;
    char val[12];
    uint8_t first = firstVisible(calPointIndex, items);

    for (uint8_t r = 0; r < DISP_LIST_ROWS; r++) {
        uint8_t i = first + r;
        if (i >= items) break;

        char lab[16];
        snprintf(lab, sizeof(lab), "ТОЧКА%d", i + 1);
        if (settings.data.calMask & (1 << i))
            snprintf(val, sizeof(val), "%d", (int)settings.data.calTemp[i]);
        else
            snprintf(val, sizeof(val), "--");
        listRow(u8, r * 8, ic_target, lab, val, i == calPointIndex);
    }

    drawScrollbar(u8, calPointIndex, items);
}

void Menu::drawBrightScreen() {
    uint8_t pct = (uint8_t)((uint16_t)editBrightness * 100 / 255);
    editScreen(display.getU8g2(), ic_sun, "ЯРК", pct, "%");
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

    drawIcon(u8, 0, 8, ic_thermo, 1);
    u8.drawUTF8(11, DISP_LINE2_BASELINE, "ПАЯЛЬНИК");

    snprintf(buf, sizeof(buf), "U %.1fВ", voltage);
    u8.drawUTF8(0, DISP_LINE3_BASELINE, buf);
    snprintf(buf, sizeof(buf), "I %.1fА", current);
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(buf),
                DISP_LINE3_BASELINE, buf);

    snprintf(buf, sizeof(buf), "P %dВт", watts);
    u8.drawUTF8(0, DISP_LINE4_BASELINE, buf);
    snprintf(buf, sizeof(buf), "%.0f C", (double)currentTemp);
    u8.drawUTF8(DISP_TEXT_RIGHT - u8.getUTF8Width(buf),
                DISP_LINE4_BASELINE, buf);
}
