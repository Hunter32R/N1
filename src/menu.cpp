#include "menu.h"
#include "mainscreen.h"
#include "display.h"
#include "buttons.h"
#include "settings.h"
#include "config.h"
#include "pins.h"
#include "icons.h"
#include "ui_draw.h"

#include <stdio.h>
#include <string.h>

Menu menu;

// Усреднённый отсчёт АЦП датчика температуры (обновляется в main.cpp)
extern uint16_t adcTempRaw;

/* ─────────────────────────── помощники ─────────────────────────── */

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

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float ease01(float p) { return p * p * (3.0f - 2.0f * p); }

static void rollUpdate(RollState &r, int target, uint32_t now) {
    if (target != r.to && (now - r.startMs >= 140 || r.from == r.to)) {
        r.from = r.to;
        r.to = target;
        r.startMs = now;
    }
}

static float rollProgress(const RollState &r, uint32_t now) {
    return clamp01((float)(now - r.startMs) / 150.0f);
}

/* Смещение бегущей строки: пауза у краёв, ход туда-сюда. */
static int marqueeOffset(int excess, uint32_t now) {
    if (excess <= 0) return 0;
    const uint32_t pauseMs = 700;
    const uint32_t stepMs = 90;
    uint32_t seg = (uint32_t)excess * stepMs;
    uint32_t cycle = pauseMs * 2 + seg * 2;
    uint32_t t = now % cycle;
    if (t < pauseMs) return 0;
    t -= pauseMs;
    if (t < seg) return (int)(t / stepMs);
    t -= seg;
    if (t < pauseMs) return excess;
    t -= pauseMs;
    return excess - (int)(t / stepMs);
}

/* Первая видимая строка списка (на экране две строки по 16 px). */
static uint8_t firstVisible2(uint8_t cursor, uint8_t total) {
    if (total <= 2) return 0;
    if (cursor == 0) return 0;
    uint8_t first = (uint8_t)(cursor - 1);
    if (first > total - 2) first = (uint8_t)(total - 2);
    return first;
}

/* Изменение цели с главного экрана: значение применяется сразу,
 * а в EEPROM пишется один раз после паузы (чтобы не изнашивать память). */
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

/* ─────────────────────────── класс ─────────────────────────── */

Menu::Menu()
    : currentScreen(SCREEN_SPLASH), menuCursor(0), calPointIndex(0),
      currentTemp(0), targetTemp(TEMP_DEFAULT), power(0), voltage(0),
      current(0), watts(0), sleeping(false), heatingOn(false), mode(0),
      vibro(0), fault(false), reached(false),
      editTemp(0), editSleepTemp(0), editSleepTimeout(0),
      editOffTimeout(0), editCalTemp(0), editBrightness(200),
      sleepField(0), editSleepValue(0),
      splashStartMs(0),
      transFrom(SCREEN_MAIN), transStartMs(0), transForward(true),
      transCaptured(false),
      animListId(0xFF), animCursor(0), animFirst(0), animStartMs(0),
      animFromFirst4(0), animFromHlY4(0),
      toggleFrom(true), toggleStartMs(0),
      holdActive(false), holdStartMs(0),
      shownTemp(0), rollTemp{0, 0, 0}, rollSet{0, 0, 0}, rollEdit{0, 0, 0},
      editRollScreen(SCREEN_COUNT),
      showSetpointNow(false), prevShowSet(false),
      wasReached(false), reachedStartMs(0), lastSetChangeMs(0),
      targetDirty(false), targetDirtyMs(0) {}

void Menu::begin() {
    targetTemp = settings.data.targetTemp;
    currentScreen = SCREEN_SPLASH;
    splashStartMs = millis();
}

void Menu::beep() {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, BUZZER_FREQ_HZ, BUZZER_BEEP_MS);
    }
}

void Menu::captureTransOld() {
    memcpy(transOld, display.getU8g2().getBufferPtr(), sizeof(transOld));
}

void Menu::go(Screen_t s, bool forward) {
    if (s == currentScreen) return;
    captureTransOld();
    transFrom = currentScreen;
    currentScreen = s;
    transStartMs = millis();
    transForward = forward;
    transCaptured = true;
}

int Menu::editValue() const {
    switch (currentScreen) {
        case SCREEN_SET_TEMP:  return editTemp;
        case SCREEN_SLEEP_EDIT: return editSleepValue;
        case SCREEN_CAL_POINT: return editCalTemp;
        case SCREEN_BRIGHT:
            return (int)((uint16_t)editBrightness * 100 / 255);
        default: return 0;
    }
}

void Menu::handleButtons() {
    ButtonEvent_t up = buttons.getEvent(BTN_ID_UP);
    ButtonEvent_t dn = buttons.getEvent(BTN_ID_DOWN);
    ButtonEvent_t en = buttons.getEvent(BTN_ID_ENTER);

    switch (currentScreen) {
        case SCREEN_SPLASH:
            if (up != BTN_EVENT_NONE || dn != BTN_EVENT_NONE ||
                en != BTN_EVENT_NONE) {
                go(SCREEN_MAIN, true);
            }
            break;

        case SCREEN_MAIN:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                changeTarget(targetTemp, TEMP_STEP, targetDirty, targetDirtyMs);
                lastSetChangeMs = millis();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                changeTarget(targetTemp, -TEMP_STEP, targetDirty, targetDirtyMs);
                lastSetChangeMs = millis();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, true);
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SETTINGS: {
            // В меню навигация наоборот: кнопка 1 (DN) — вверх по списку,
            // кнопка 2 (UP) — вниз. В редакторах UP/DOWN остаются +/−.
            const uint8_t items = 7;
            if (up == BTN_EVENT_PRESS) {
                menuCursor = (menuCursor + 1) % items;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                menuCursor = (menuCursor + items - 1) % items;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                beep();
                switch (menuCursor) {
                    case 0:
                        go(SCREEN_SET_TEMP, true);
                        editTemp = targetTemp;
                        break;
                    case 1:
                        go(SCREEN_SLEEP_CFG, true);
                        editSleepTemp = settings.data.sleepTemp;
                        editSleepTimeout = settings.data.sleepTimeout;
                        editOffTimeout = settings.data.offTimeout;
                        menuCursor = 0;
                        break;
                    case 2:
                        go(SCREEN_CALIBRATION, true);
                        calPointIndex = 0;
                        break;
                    case 3:
                        go(SCREEN_BRIGHT, true);
                        editBrightness = settings.data.brightness;
                        break;
                    case 4:
                        toggleFrom = settings.data.buzzerEnabled;
                        toggleStartMs = millis();
                        settings.data.buzzerEnabled =
                            !settings.data.buzzerEnabled;
                        settings.save();
                        break;
                    case 5:
                        /* СБРОС выполняется только удержанием ENTER */
                        break;
                    case 6:
                        go(SCREEN_ABOUT, true);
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
                    go(SCREEN_MAIN, false);
                } else {
                    go(SCREEN_MAIN, false);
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
                lastSetChangeMs = millis();
                go(SCREEN_SETTINGS, false);
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SLEEP_CFG: {
            // Навигация в меню: кнопка 1 (DN) — вверх, кнопка 2 (UP) — вниз.
            const uint8_t items = 3;
            if (up == BTN_EVENT_PRESS) {
                menuCursor = (menuCursor + 1) % items;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                menuCursor = (menuCursor + items - 1) % items;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                sleepField = menuCursor;
                if (sleepField == 0)      editSleepValue = editSleepTemp;
                else if (sleepField == 1) editSleepValue = editSleepTimeout / 60;
                else                      editSleepValue = editOffTimeout / 60;
                go(SCREEN_SLEEP_EDIT, true);
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, false);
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
                go(SCREEN_SLEEP_CFG, false);
                menuCursor = sleepField;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SLEEP_CFG, false);
                menuCursor = sleepField;
                beep();
            }
            break;
        }

        case SCREEN_CALIBRATION:
            // Навигация в меню: кнопка 1 (DN) — вверх, кнопка 2 (UP) — вниз.
            if (up == BTN_EVENT_PRESS) {
                calPointIndex = (calPointIndex + 1) % 3;
                beep();
            }
            if (dn == BTN_EVENT_PRESS) {
                calPointIndex = (calPointIndex + 2) % 3;
                beep();
            }
            if (en == BTN_EVENT_PRESS) {
                go(SCREEN_CAL_POINT, true);
                if (settings.data.calMask & (1 << calPointIndex)) {
                    editCalTemp = settings.data.calTemp[calPointIndex];
                } else {
                    int t = ((int)currentTemp + 5) / 10 * 10;
                    editCalTemp = (t < 20) ? 100 : t;
                }
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, false);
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
                bool dup = false;
                for (uint8_t i = 0; i < 3; i++) {
                    if (i == calPointIndex) continue;
                    if (!(settings.data.calMask & (1 << i))) continue;
                    int dd = (int)settings.data.calADC[i] - (int)adcTempRaw;
                    if (dd < 5 && dd > -5) dup = true;
                }
                if (!dup) {
                    settings.data.calTemp[calPointIndex] = editCalTemp;
                    settings.data.calADC[calPointIndex]  = adcTempRaw;
                    settings.data.calMask |= (1 << calPointIndex);
                    settings.save();
                }
                go(SCREEN_CALIBRATION, false);
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_CALIBRATION, false);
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
                go(SCREEN_SETTINGS, false);
                menuCursor = 3;
                beep();
            }
            break;

        case SCREEN_ABOUT:
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, false);
                beep();
            }
            break;

        default:
            break;
    }
}

void Menu::update() {
    uint32_t now = millis();
    handleButtons();

    if (currentScreen == SCREEN_SPLASH && now - splashStartMs >= 1600) {
        go(SCREEN_MAIN, true);
    }

    // Плавное «догоняние» температуры на главном экране + прокрутка цифр.
    int16_t t = (currentTemp > 0) ? (int16_t)(currentTemp + 0.5f) : 0;
    shownTemp = approachI(shownTemp, t, 6);
    rollUpdate(rollSet, targetTemp, now);   // анимация установки уставки

    // Регулировка на главном экране: покажем уставку и не дадим текущей
    // её перебить — окно 3 с после последнего изменения или пока держится
    // кнопка +/−. Текущая температура при этом растёт в фоне без прокрутки
    // (иначе цифры непрерывно сливаются в промежуточных кадрах), а по окончании
    // регулировки один раз прокручивается от уставки к текущей.
    bool showSet = currentScreen == SCREEN_MAIN &&
        ((lastSetChangeMs > 0 && (now - lastSetChangeMs) < 3000) ||
         buttons.isPressed(BTN_ID_UP) || buttons.isPressed(BTN_ID_DOWN));
    if (showSet) {
        // rollTemp заморожена
    } else if (prevShowSet) {
        rollTemp.from = rollSet.to;
        rollTemp.to = shownTemp;
        rollTemp.startMs = now;
    } else if (now - rollTemp.startMs >= 150) {
        rollTemp.from = rollTemp.to = shownTemp;
    } else {
        rollTemp.to = shownTemp;
    }
    prevShowSet = showSet;
    showSetpointNow = showSet;

    // Прокрутка значения редактора.
    if (currentScreen == SCREEN_SET_TEMP ||
        currentScreen == SCREEN_SLEEP_EDIT ||
        currentScreen == SCREEN_CAL_POINT ||
        currentScreen == SCREEN_BRIGHT) {
        if (editRollScreen != currentScreen) {
            editRollScreen = currentScreen;
            rollEdit.from = rollEdit.to = editValue();
            rollEdit.startMs = now;
        } else {
            rollUpdate(rollEdit, editValue(), now);
        }
    } else {
        editRollScreen = SCREEN_COUNT;
    }

    // Фронт достижения уставки — для «поп»-анимации галочки.
    if (reached && !wasReached) reachedStartMs = now;
    wasReached = reached;

    // Удержание ENTER на строке «СБРОС» — прогресс до события отпускания.
    if (currentScreen == SCREEN_SETTINGS && menuCursor == 5 &&
        buttons.isPressed(BTN_ID_ENTER)) {
        if (!holdActive) {
            holdActive = true;
            holdStartMs = now;
        }
    } else {
        holdActive = false;
    }

    if (targetDirty && (now - targetDirtyMs) >= 800) {
        targetDirty = false;
        settings.save();
    }
}

void Menu::draw() {
    auto &u8 = display.getU8g2();
    display.setWipe(DISP_VISIBLE_W);
    u8.clearBuffer();

    switch (currentScreen) {
        case SCREEN_SPLASH:      drawSplash(); break;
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

    // Слайд-переход: новый экран уже в буфере, компонуется со старым
    // сдвигом по колонкам (байт = колонка внутри страницы).
    if (transCaptured) {
        uint32_t el = millis() - transStartMs;
        if (el < 250) {
            memcpy(transNew, u8.getBufferPtr(), sizeof(transNew));
            uint8_t *buf = u8.getBufferPtr();
            int dx = (int)((uint64_t)el * DISP_VISIBLE_W / 250);
            for (int page = 0; page < DISP_VISIBLE_H / 8; page++) {
                const uint8_t *oldP = transOld + page * DISP_VISIBLE_W;
                const uint8_t *newP = transNew + page * DISP_VISIBLE_W;
                uint8_t *outP = buf + page * DISP_VISIBLE_W;
                for (int col = 0; col < DISP_VISIBLE_W; col++) {
                    uint8_t v = 0;
                    if (transForward) {
                        if (col + dx < DISP_VISIBLE_W) v |= oldP[col + dx];
                        int nc = col - (DISP_VISIBLE_W - dx);
                        if (nc >= 0) v |= newP[nc];
                    } else {
                        if (col - dx >= 0) v |= oldP[col - dx];
                        if (col + (DISP_VISIBLE_W - dx) < DISP_VISIBLE_W)
                            v |= newP[col + (DISP_VISIBLE_W - dx)];
                    }
                    outP[col] = v;
                }
            }
        } else {
            transCaptured = false;
        }
    }

    display.update();
}

/* ─────────────────────────── экраны ─────────────────────────── */

void Menu::drawSplash() {
    auto &u8 = display.getU8g2();
    uint32_t t = millis() - splashStartMs;

    if (t >= 250) drawBitmap(u8, 2, 5, ic_flame_splash, 1);

    static const uint16_t letterTimes[5] = {300, 450, 600, 750, 900};
    int n = 0;
    for (int i = 0; i < 5; i++) {
        if (t >= letterTimes[i]) n = i + 1;
    }
    if (n > 0) {
        const char *title = "ZT-N1";
        for (int i = 0; i < n; i++) {
            drawBigGlyph(u8, title[i], 24 + i * 12, 9, 1);
        }
    }
    if (t >= 900) {
        drawTextR(u8, UI_RIGHT, 11, "v" FW_VERSION,
                  u8g2_font_7x13_t_cyrillic, 1);
    }

    const int bx = 24;
    const int bw = UI_RIGHT - bx;
    u8.setDrawColor(1);
    for (int xx = bx; xx < bx + bw; xx += 2) u8.drawPixel(xx, 30);
    uint32_t te = t > 1600 ? 1600 : t;
    int fw = (int)((uint64_t)bw * te / 1600);
    if (fw > 0) u8.drawBox(bx, 29, fw, 2);
    u8.setDrawColor(1);
}

void Menu::drawMainScreen() {
    auto &u8 = display.getU8g2();
    uint32_t now = millis();

    // Пока идёт регулировка, по центру — уставка с прокруткой цифр,
    // иначе текущая температура (см. update()).
    bool showSet = showSetpointNow;

    MainScreenData d;
    if (showSet) {
        d.tempShown = rollSet.to;
        d.rollFrom = rollSet.from;
        d.rollProg = rollProgress(rollSet, now);
    } else {
        d.tempShown = shownTemp;
        d.rollFrom = rollTemp.from;
        d.rollProg = rollProgress(rollTemp, now);
    }
    d.showSetpoint = showSet;
    d.mode    = mode;
    d.voltage = voltage;
    d.current = current;
    d.vibro   = vibro;
    d.power   = power;
    d.heating = heatingOn;
    d.reached = reached;
    d.fault   = fault;
    d.reachedAgoMs = reached ? (now - reachedStartMs) : 100000;
    d.anim    = now;

    renderMainScreen(d, u8);
}

void Menu::drawList(uint8_t listId, const ListRow *rows, uint8_t total,
                    uint8_t cursor) {
    auto &u8 = display.getU8g2();
    uint32_t now = millis();

    uint8_t first = firstVisible2(cursor, total);

    // Запуск анимации при смене курсора/первой строки этого списка.
    if (animListId != listId || animCursor != cursor || animFirst != first) {
        if (animListId == listId) {
            animFromHlY4 = (int16_t)((animCursor - animFirst) * 64);
            int diff = (int)animFirst - (int)first;
            if (diff < 0) diff = -diff;
            // Перемотка через край: строки прыгают, подсветка скользит.
            animFromFirst4 = (diff <= 1) ? (int16_t)(animFirst * 4)
                                         : (int16_t)(first * 4);
        } else {
            animFromFirst4 = (int16_t)(first * 4);
            animFromHlY4 = (int16_t)((cursor - first) * 64);
        }
        animListId = listId;
        animCursor = cursor;
        animFirst = first;
        animStartMs = now;
    }

    float p = clamp01((float)(now - animStartMs) / 160.0f);
    float e = ease01(p);
    int16_t first4;
    int16_t hlY4;
    if (animFromFirst4 != (int16_t)(first * 4)) {
        first4 = (int16_t)(animFromFirst4 +
                           e * (float)((int)first * 4 - animFromFirst4));
        hlY4 = (int16_t)((cursor * 4 - first4) * 16);
    } else {
        first4 = (int16_t)(first * 4);
        hlY4 = (int16_t)(animFromHlY4 +
                         e * (float)((int)(cursor - first) * 64 - animFromHlY4));
    }
    int hlY = hlY4 / 4;

    // Подсветка выбранной строки.
    u8.setDrawColor(1);
    u8.drawBox(0, hlY, 118, 16);
    u8.setDrawColor(1);

    float holdProg = 0.0f;
    if (holdActive) {
        holdProg = clamp01((float)(now - holdStartMs) / 1000.0f);
    }
    float toggleProg = clamp01((float)(now - toggleStartMs) / 160.0f);

    for (uint8_t i = 0; i < total; i++) {
        int y = (i * 4 - first4) * 4;
        if (y <= -16 || y >= 32) continue;
        bool inv = (y + 8 >= hlY && y + 8 < hlY + 16);
        uint8_t fg = inv ? 0 : 1;
        const ListRow &row = rows[i];

        if (row.kind == LIST_HOLD && holdProg > 0.0f && cursor == i) {
            int fw = (int)(118 * holdProg + 0.5f);
            u8.setDrawColor(0);
            u8.drawBox(0, y, 118, 16);
            u8.setDrawColor(1);
            if (fw > 0) u8.drawBox(0, y, fw, 16);
            u8.setDrawColor(1);
            drawBitmapSplit(u8, 1, y + 1, *row.icon, fw, 0, 1);
            drawTextSplit(u8, 16, y + 14, row.label,
                          u8g2_font_9x15_t_cyrillic, fw, 0, 1);
            u8.setFont(u8g2_font_9x15_t_cyrillic);
            int vx = 114 - u8.getUTF8Width(row.value);
            drawTextSplit(u8, vx, y + 14, row.value,
                          u8g2_font_9x15_t_cyrillic, fw, 0, 1);
            continue;
        }

        drawBitmap(u8, 1, y + 1, *row.icon, fg);
        {
            // Подпись влево, значение вправо, зазор между ними >= 8 px.
            // Не влезает — подпись бежит туда-сюда в своей зоне (прокрутка).
            const uint8_t *font = u8g2_font_9x15_t_cyrillic;
            int zoneX = (row.kind == LIST_TOGGLE)
                            ? 98
                            : 114 - valueTextWidth(row.value, font, u8);
            int avail = zoneX - 16 - 6;
            u8.setFont(font);
            int labelW = u8.getUTF8Width(row.label);
            if (labelW <= avail) {
                drawText(u8, 16, y + 14, row.label, font, fg);
            } else {
                int off = marqueeOffset(labelW - avail, now);
                int cy0 = y < 0 ? 0 : y;
                int cy1 = y + 15 > 31 ? 31 : y + 15;
                u8.setClipWindow(16, (uint8_t)cy0, (uint8_t)(zoneX - 9),
                                 (uint8_t)cy1);
                drawText(u8, 16 - off, y + 14, row.label, font, fg);
                u8.setClipWindow(0, 0, 127, 31);
            }
        }

        if (row.kind == LIST_TOGGLE) {
            bool on = settings.data.buzzerEnabled;
            const int tx = 98, ty = y + 4;
            u8.setDrawColor(fg);
            u8.drawFrame(tx, ty, 17, 9);
            int xOn = tx + 1, xOff = tx + 10;
            int x0 = toggleFrom ? xOn : xOff;
            int x1 = on ? xOn : xOff;
            int kx = x0 + (int)((x1 - x0) * toggleProg + 0.5f);
            if (x1 < x0) kx = x0 + (int)((x1 - x0) * toggleProg - 0.5f);
            u8.drawBox(kx, ty + 1, 6, 7);
            u8.setDrawColor(1);
        } else {
            drawValueTextR(u8, 114, y + 14, row.value,
                           u8g2_font_9x15_t_cyrillic, fg);
        }
    }

    // Полоса прокрутки: пунктирная дорожка + бегунок.
    u8.setDrawColor(1);
    for (int yy = 0; yy < 32; yy += 2) u8.drawPixel(120, yy);
    if (total > 2) {
        int hh = 32 * 2 / total;
        if (hh < 4) hh = 4;
        int yy = (total > 1) ? (32 - hh) * cursor / (total - 1) : 0;
        u8.drawBox(119, yy, 2, hh);
    }
    u8.setDrawColor(1);
}

void Menu::drawSettingsMenu() {
    char vals[7][16];
    snprintf(vals[0], sizeof(vals[0]), "%d°>", (int)targetTemp);
    snprintf(vals[1], sizeof(vals[1]), "%d°>", (int)settings.data.sleepTemp);
    uint8_t ncal = 0;
    for (uint8_t k = 0; k < 3; k++) {
        if (settings.data.calMask & (1 << k)) ncal++;
    }
    snprintf(vals[2], sizeof(vals[2]), "%d/3>", (int)ncal);
    snprintf(vals[3], sizeof(vals[3]), "%d%%>",
             (int)((uint16_t)settings.data.brightness * 100 / 255));
    snprintf(vals[6], sizeof(vals[6]), "v%s>", FW_VERSION);

    const ListRow rows[7] = {
        {&ic_thermo, "ТЕМП", vals[0], LIST_TEXT},
        {&ic_moon, "СОН", vals[1], LIST_TEXT},
        {&ic_target, "КАЛИБР", vals[2], LIST_TEXT},
        {&ic_sun, "ЯРКОСТЬ", vals[3], LIST_TEXT},
        {settings.data.buzzerEnabled ? &ic_sound_on : &ic_sound_off,
         "ЗВУК", "", LIST_TOGGLE},
        {&ic_trash, "СБРОС", "УДЕРЖ", LIST_HOLD},
        {&ic_chip, "СБОРКА", vals[6], LIST_TEXT},
    };
    drawList(0, rows, 7, menuCursor);
}

static void drawTriUp(U8G2 &u8, int x, int y, bool filled) {
    u8.setDrawColor(1);
    if (filled) {
        for (int r = 0; r < 5; r++) {
            for (int cc = 0; cc < 7; cc++) {
                int dd = cc - 3;
                if (dd < 0) dd = -dd;
                if (dd <= r) u8.drawPixel(x + cc, y + r);
            }
        }
    } else {
        static const int8_t pts[10][2] = {{3,0},{2,1},{4,1},{1,2},{5,2},
                                          {0,3},{6,3},{0,4},{6,4},{3,4}};
        for (int i = 0; i < 10; i++) u8.drawPixel(x + pts[i][0], y + pts[i][1]);
    }
    u8.setDrawColor(1);
}

static void drawTriDn(U8G2 &u8, int x, int y, bool filled) {
    u8.setDrawColor(1);
    if (filled) {
        for (int r = 0; r < 5; r++) {
            for (int cc = 0; cc < 7; cc++) {
                int dd = cc - 3;
                if (dd < 0) dd = -dd;
                if (dd <= 4 - r) u8.drawPixel(x + cc, y + r);
            }
        }
    } else {
        static const int8_t pts[14][2] = {{0,0},{1,0},{2,0},{3,0},{4,0},
                                          {5,0},{6,0},{0,1},{6,1},{1,2},
                                          {5,2},{2,3},{4,3},{3,4}};
        for (int i = 0; i < 14; i++) u8.drawPixel(x + pts[i][0], y + pts[i][1]);
    }
    u8.setDrawColor(1);
}

void Menu::drawEditor(const Bitmap &icon, const char *label, int value,
                      const char *unit, int barMin, int barMax,
                      const char *labelRight) {
    auto &u8 = display.getU8g2();
    uint32_t now = millis();

    drawBitmap(u8, 1, 11, icon, 1);

    // Поле из трёх разрядов: правый край 64, выравнивание внутри — в drawBigNumber.
    drawBigNumber(u8, rollEdit.to, 30, 11, rollEdit.from,
                  rollProgress(rollEdit, now), 1);

    if (unit[0] == 'C' && unit[1] == '\0') {
        drawDegreeC(u8, 68, 13, 1);
    } else if (unit[0] == '%' && unit[1] == '\0') {
        // Знак % — крупный глиф из той же таблицы, что и цифры.
        drawBigGlyph(u8, '%', 68, 11, 1);
    } else if (unit[0] != '\0') {
        drawText(u8, 68, 26, unit, u8g2_font_7x13_t_cyrillic, 1);
    }

    const char *lab = labelRight ? labelRight : label;
    if (strlen(lab) > 5) {
        drawTextR(u8, UI_RIGHT, 10, lab, u8g2_font_6x13B_t_cyrillic, 1);
    } else {
        drawTextR(u8, UI_RIGHT, 13, lab, u8g2_font_9x15_t_cyrillic, 1);
    }

    // Полоса значения: заполнение слева, пустой остаток — только рамка.
    const int bx = 80, by = 15, bw = UI_RIGHT - bx;
    int pct = 0;
    if (barMax > barMin) pct = (value - barMin) * 100 / (barMax - barMin);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int fillw = (bw - 2) * pct / 100;
    u8.setDrawColor(1);
    u8.drawHLine(bx, by, bw);
    u8.drawHLine(bx, by + 3, bw);
    u8.drawVLine(bx, by + 1, 2);
    u8.drawVLine(bx + bw - 1, by + 1, 2);
    if (fillw > 0) u8.drawBox(bx + 1, by, fillw, 4);
    u8.setDrawColor(1);

    drawTriUp(u8, 90, 24, buttons.isPressed(BTN_ID_UP));
    drawTriDn(u8, 108, 24, buttons.isPressed(BTN_ID_DOWN));
}

void Menu::drawSetTempScreen() {
    drawEditor(ic_thermo, "ЦЕЛЬ", editTemp, "C", TEMP_MIN, TEMP_MAX, nullptr);
}

void Menu::drawSleepCfgScreen() {
    char vals[3][16];
    snprintf(vals[0], sizeof(vals[0]), "%d°>", (int)editSleepTemp);
    fmtTime(vals[1], sizeof(vals[1]), editSleepTimeout);
    char tmp[16];
    fmtTime(tmp, sizeof(tmp), editSleepTimeout);
    snprintf(vals[1], sizeof(vals[1]), "%s>", tmp);
    fmtTime(tmp, sizeof(tmp), editOffTimeout);
    snprintf(vals[2], sizeof(vals[2]), "%s>", tmp);

    const ListRow rows[3] = {
        {&ic_thermo, "ТЕМП", vals[0], LIST_TEXT},
        {&ic_moon, "СОН", vals[1], LIST_TEXT},
        {&ic_power, "ВЫКЛ", vals[2], LIST_TEXT},
    };
    drawList(1, rows, 3, menuCursor);
}

void Menu::drawSleepEditScreen() {
    static const char *labels[] = {"ТЕМП", "СОН", "ВЫКЛ"};
    static const char *units[] = {"C", "м", "м"};
    static const Bitmap *icons[] = {&ic_thermo, &ic_moon, &ic_power};
    static const int barMins[] = {50, 1, 1};
    static const int barMaxs[] = {300, 30, 60};

    uint8_t f = sleepField;
    if (f > 2) f = 2;
    drawEditor(*icons[f], labels[f], editSleepValue, units[f],
               barMins[f], barMaxs[f], nullptr);
}

void Menu::drawCalibrationScreen() {
    auto &u8 = display.getU8g2();

    if (currentScreen == SCREEN_CAL_POINT) {
        char lab[16];
        snprintf(lab, sizeof(lab), "T%d A%d", calPointIndex + 1,
                 (int)adcTempRaw);
        drawEditor(ic_target, "", editCalTemp, "C", 20, 500, lab);
        return;
    }

    char vals[3][16];
    char labs[3][16];
    for (uint8_t i = 0; i < 3; i++) {
        snprintf(labs[i], sizeof(labs[i]), "ТОЧКА%d", i + 1);
        if (settings.data.calMask & (1 << i)) {
            snprintf(vals[i], sizeof(vals[i]), "%d°>",
                     (int)settings.data.calTemp[i]);
        } else {
            snprintf(vals[i], sizeof(vals[i]), "-->");
        }
    }
    const ListRow rows[3] = {
        {&ic_target, labs[0], vals[0], LIST_TEXT},
        {&ic_target, labs[1], vals[1], LIST_TEXT},
        {&ic_target, labs[2], vals[2], LIST_TEXT},
    };
    (void)u8;
    drawList(2, rows, 3, calPointIndex);
}

void Menu::drawBrightScreen() {
    int pct = (int)((uint16_t)editBrightness * 100 / 255);
    drawEditor(ic_sun, "ЯРК", pct, "%", 0, 100, nullptr);
}

void Menu::drawAboutScreen() {
    auto &u8 = display.getU8g2();
    char buf[24];

    drawBitmap(u8, 1, 1, ic_chip, 1);
    drawText(u8, 15, 13, "ZT-N1", u8g2_font_7x13_t_cyrillic, 1);
    drawTextR(u8, UI_RIGHT, 11, "v" FW_VERSION,
              u8g2_font_7x13_t_cyrillic, 1);

    drawBitmap(u8, 1, 17, ic_iron, 1);
    drawText(u8, 15, 29, "ПАЯЛЬНИК", u8g2_font_7x13_t_cyrillic, 1);
    snprintf(buf, sizeof(buf), "%.1fВ", (double)voltage);
    drawTextR(u8, UI_RIGHT, 28, buf, u8g2_font_7x13_t_cyrillic, 1);
}
