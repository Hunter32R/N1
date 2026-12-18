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
extern uint16_t temperatureToAdc(float temp);   // main.cpp: обратная калибровка

// Фиксированные температуры калибровочных точек.
static const int16_t CAL_TEMPS[3] = {CAL_POINT1_TEMP, CAL_POINT2_TEMP, CAL_POINT3_TEMP};

/* ─────────────────────────── помощники ─────────────────────────── */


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

/* Пункты списков (последний - всегда «НАЗАД»: круговой список, так что
 * выйти можно одним нажатием «−» с первого пункта). */
enum SettingsItem : uint8_t {
    SI_TARGET = 0, SI_SLEEP, SI_CALIB, SI_BRIGHT, SI_SOUND, SI_AUTOSTART,
    SI_RESET, SI_ABOUT, SI_BACK, SI_COUNT
};
enum SleepItem : uint8_t { SL_TEMP = 0, SL_SLEEP, SL_OFF, SL_BACK, SL_COUNT };
static const uint8_t CAL_COUNT = 4;          // три точки + «НАЗАД»

/* Шаг при удержании кнопки растёт вдвое после ~14 автоповторов. */
static int16_t stepFor(ButtonId_t id, int16_t base) {
    return (buttons.repeatCount(id) > 14) ? (int16_t)(base * 2) : base;
}

/* Склонение «минута» по-русски: 1 минута, 2-4 минуты, 5+ минут. */
static const char *minutesWord(int n) {
    int a = n % 100;
    int b = n % 10;
    if (a >= 11 && a <= 14) return "МИНУТ";
    if (b == 1) return "МИНУТА";
    if (b >= 2 && b <= 4) return "МИНУТЫ";
    return "МИНУТ";
}

static uint8_t calibratedCount() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < 3; i++) if (settings.data.calMask & (1 << i)) n++;
    return n;
}

/* ─────────────────────────── класс ─────────────────────────── */

Menu::Menu()
    : currentScreen(SCREEN_SPLASH), menuCursor(0), calPointIndex(0),
      currentTemp(0), targetTemp(TEMP_DEFAULT), power(0), voltage(0),
      current(0), watts(0), sleeping(false), heatingOn(false), mode(0),
      vibro(0), fault(0), reached(false),
      editTemp(0), editSleepTemp(0), editSleepTimeout(0),
      editOffTimeout(0), editCalAdc(0), editBrightness(200),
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
      targetDirty(false), targetDirtyMs(0) {
    lastInputMs = 0;
    calStableMs = 0;
    pendingCmd = CMD_NONE;
    toggleRow = 0xFF;
    toastText = nullptr;
    toastUntilMs = 0;
}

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
        case SCREEN_CAL_POINT: return editCalAdc;
        case SCREEN_BRIGHT:
            return (int)((uint16_t)editBrightness * 100 / 255);
        default: return 0;
    }
}

void Menu::errorBeep() {
    if (settings.data.buzzerEnabled) tone(PIN_BUZZER, 400, 250);
}

void Menu::showToast(const char *text, uint32_t ms) {
    toastText = text;
    toastUntilMs = millis() + ms;
    errorBeep();
}

/* Шаг подбора уровня АЦП: при удержании кнопки растёт, чтобы быстро
 * добраться до нужной области, а вблизи цели оставался точным (2). */
static int16_t adcStep(ButtonId_t id) {
    uint16_t r = buttons.repeatCount(id);
    return (r > 40) ? 24 : ((r > 14) ? 8 : 2);
}

/* Сохранение точки калибровки. Температура точки фиксирована (250/300/350),
 * пользователь подобрал уровень АЦП. Уровни обязаны расти вместе с температурой:
 * иначе перевод АЦП в градусы даст ерунду, а регулятор будет держать неверную
 * температуру. */
bool Menu::storeCalibrationPoint() {
    static char hint[96];     // кириллица - по 2 байта на символ
    uint16_t adc[3];
    bool have[3];
    for (uint8_t i = 0; i < 3; i++) {
        have[i] = (settings.data.calMask & (1 << i)) != 0;
        adc[i] = settings.data.calADC[i];
    }
    have[calPointIndex] = true;
    adc[calPointIndex] = editCalAdc;

    for (uint8_t i = 0; i < 3; i++) {
        for (uint8_t j = i + 1; j < 3; j++) {
            if (!have[i] || !have[j]) continue;
            if (adc[j] < adc[i] + 5) {                        // у более горячей точки АЦП должен быть выше
                bool editedHot = (calPointIndex == j);
                snprintf(hint, sizeof(hint), "ОШИБКА ТОЧКИ|АЦП %s ТОЧКИ %d",
                         editedHot ? "ВЫШЕ" : "НИЖЕ",
                         (int)CAL_TEMPS[editedHot ? i : j]);
                showToast(hint);
                return false;
            }
        }
    }
    settings.data.calTemp[calPointIndex] = CAL_TEMPS[calPointIndex];
    settings.data.calADC[calPointIndex]  = editCalAdc;
    settings.data.calMask |= (1 << calPointIndex);
    settings.save();
    return true;
}

void Menu::handleButtons() {
    ButtonEvent_t up = buttons.getEvent(BTN_ID_UP);
    ButtonEvent_t dn = buttons.getEvent(BTN_ID_DOWN);
    ButtonEvent_t en = buttons.getEvent(BTN_ID_ENTER);
    const bool upGo = (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT);
    const bool dnGo = (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT);

    switch (currentScreen) {
        case SCREEN_SPLASH:
            if (up != BTN_EVENT_NONE || dn != BTN_EVENT_NONE ||
                en != BTN_EVENT_NONE) {
                go(SCREEN_MAIN, true);
            }
            break;

        case SCREEN_MAIN:
            // Режим сна: любое нажатие только будит (уставку не трогаем).
            if (mode == MODE_SLEEP &&
                (up != BTN_EVENT_NONE || dn != BTN_EVENT_NONE ||
                 en != BTN_EVENT_NONE)) {
                pendingCmd = CMD_WAKE;
                break;
            }
            if (upGo) {
                changeTarget(targetTemp, stepFor(BTN_ID_UP, TEMP_STEP),
                             targetDirty, targetDirtyMs);
                lastSetChangeMs = millis();
            }
            if (dnGo) {
                changeTarget(targetTemp, -stepFor(BTN_ID_DOWN, TEMP_STEP),
                             targetDirty, targetDirtyMs);
                lastSetChangeMs = millis();
            }
            if (en == BTN_EVENT_PRESS) {
                if (showSetpointNow) {
                    lastSetChangeMs = 0;                 // закрыть редактор уставки
                } else {
                    pendingCmd = CMD_TOGGLE_HEAT;        // включить / выключить нагрев
                }
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, true);
                menuCursor = 0;
                beep();
            }
            break;

        case SCREEN_SETTINGS: {
            // «+» (UP, кнопка 2) - вниз по списку, «−» (DOWN, кнопка 1) - вверх.
            if (upGo) { menuCursor = (menuCursor + 1) % SI_COUNT; beep(); }
            if (dnGo) { menuCursor = (menuCursor + SI_COUNT - 1) % SI_COUNT; beep(); }
            if (en == BTN_EVENT_PRESS) {
                beep();
                switch (menuCursor) {
                    case SI_TARGET:
                        go(SCREEN_SET_TEMP, true);
                        editTemp = targetTemp;
                        break;
                    case SI_SLEEP:
                        go(SCREEN_SLEEP_CFG, true);
                        editSleepTemp = settings.data.sleepTemp;
                        editSleepTimeout = settings.data.sleepTimeout;
                        editOffTimeout = settings.data.offTimeout;
                        menuCursor = 0;
                        break;
                    case SI_CALIB:
                        go(SCREEN_CALIBRATION, true);
                        calPointIndex = 0;
                        break;
                    case SI_BRIGHT:
                        go(SCREEN_BRIGHT, true);
                        editBrightness = settings.data.brightness;
                        break;
                    case SI_SOUND:
                        toggleRow = SI_SOUND;
                        toggleFrom = settings.data.buzzerEnabled;
                        toggleStartMs = millis();
                        settings.data.buzzerEnabled = !settings.data.buzzerEnabled;
                        settings.save();
                        break;
                    case SI_AUTOSTART:
                        toggleRow = SI_AUTOSTART;
                        toggleFrom = !settings.data.manualStart;
                        toggleStartMs = millis();
                        settings.data.manualStart = settings.data.manualStart ? 0 : 1;
                        settings.save();
                        break;
                    case SI_RESET:
                        /* СБРОС выполняется только удержанием ENTER */
                        break;
                    case SI_ABOUT:
                        go(SCREEN_ABOUT, true);
                        break;
                    case SI_BACK:
                        go(SCREEN_MAIN, false);
                        break;
                }
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                if (menuCursor == SI_RESET) {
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
            if (upGo) {
                editTemp += stepFor(BTN_ID_UP, TEMP_STEP);
                if (editTemp > TEMP_MAX) editTemp = TEMP_MAX;
            }
            if (dnGo) {
                editTemp -= stepFor(BTN_ID_DOWN, TEMP_STEP);
                if (editTemp < TEMP_MIN) editTemp = TEMP_MIN;
            }
            if (en == BTN_EVENT_PRESS) {                 // сохранить
                targetTemp = editTemp;
                settings.data.targetTemp = targetTemp;
                settings.save();
                targetDirty = false;
                lastSetChangeMs = 0;
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_TARGET;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {            // отмена
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_TARGET;
                beep();
            }
            break;

        case SCREEN_SLEEP_CFG:
            if (upGo) { menuCursor = (menuCursor + 1) % SL_COUNT; beep(); }
            if (dnGo) { menuCursor = (menuCursor + SL_COUNT - 1) % SL_COUNT; beep(); }
            if (en == BTN_EVENT_PRESS) {
                beep();
                if (menuCursor == SL_BACK) {
                    go(SCREEN_SETTINGS, false);
                    menuCursor = SI_SLEEP;
                } else {
                    sleepField = menuCursor;
                    if (sleepField == SL_TEMP)       editSleepValue = editSleepTemp;
                    else if (sleepField == SL_SLEEP) editSleepValue = editSleepTimeout / 60;
                    else                             editSleepValue = editOffTimeout / 60;
                    go(SCREEN_SLEEP_EDIT, true);
                }
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_SLEEP;
                beep();
            }
            break;

        case SCREEN_SLEEP_EDIT: {
            // Выключение должно наступать позже сна, иначе сон никогда не включится.
            const int16_t sleepMin = (int16_t)(editSleepTimeout / 60);
            const int16_t step = (sleepField == SL_TEMP) ? 10 : 1;
            const int16_t lo = (sleepField == SL_TEMP) ? 50
                             : (sleepField == SL_SLEEP ? 1 : sleepMin + 1);
            const int16_t hi = (sleepField == SL_TEMP) ? 300
                             : (sleepField == SL_SLEEP ? 30 : 60);
            if (upGo) {
                editSleepValue += stepFor(BTN_ID_UP, step);
                if (editSleepValue > hi) editSleepValue = hi;
            }
            if (dnGo) {
                editSleepValue -= stepFor(BTN_ID_DOWN, step);
                if (editSleepValue < lo) editSleepValue = lo;
            }
            if (en == BTN_EVENT_PRESS) {
                if (sleepField == SL_TEMP) {
                    editSleepTemp = editSleepValue;
                    settings.data.sleepTemp = editSleepValue;
                } else if (sleepField == SL_SLEEP) {
                    editSleepTimeout = editSleepValue * 60;
                    settings.data.sleepTimeout = editSleepTimeout;
                    if (editOffTimeout <= editSleepTimeout) {      // подвинуть выключение
                        editOffTimeout = editSleepTimeout + 60;
                        settings.data.offTimeout = editOffTimeout;
                    }
                } else {
                    editOffTimeout = editSleepValue * 60;
                    settings.data.offTimeout = editOffTimeout;
                }
                settings.save();
                go(SCREEN_SLEEP_CFG, false);
                menuCursor = sleepField;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {            // отмена
                go(SCREEN_SLEEP_CFG, false);
                menuCursor = sleepField;
                beep();
            }
            break;
        }

        case SCREEN_CALIBRATION:
            if (upGo) { calPointIndex = (calPointIndex + 1) % CAL_COUNT; beep(); }
            if (dnGo) { calPointIndex = (calPointIndex + CAL_COUNT - 1) % CAL_COUNT; beep(); }
            if (en == BTN_EVENT_PRESS) {
                if (calPointIndex == CAL_COUNT - 1) {            // «НАЗАД»
                    go(SCREEN_SETTINGS, false);
                    menuCursor = SI_CALIB;
                } else {
                    go(SCREEN_CAL_POINT, true);
                    // Старт: сохранённый уровень или оценка по текущей калибровке.
                    int start = (settings.data.calMask & (1 << calPointIndex))
                                    ? (int)settings.data.calADC[calPointIndex]
                                    : (int)temperatureToAdc((float)CAL_TEMPS[calPointIndex]);
                    if (start < CAL_ADC_MIN) start = CAL_ADC_MIN;
                    if (start > CAL_ADC_MAX) start = CAL_ADC_MAX;
                    editCalAdc = (uint16_t)start;
                    lastInputMs = millis();
                    calStableMs = 0;
                }
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_CALIB;
                beep();
            }
            break;

        case SCREEN_CAL_POINT:
            if (upGo) {
                int v = (int)editCalAdc + adcStep(BTN_ID_UP);
                editCalAdc = (uint16_t)(v > CAL_ADC_MAX ? CAL_ADC_MAX : v);
            }
            if (dnGo) {
                int v = (int)editCalAdc - adcStep(BTN_ID_DOWN);
                editCalAdc = (uint16_t)(v < CAL_ADC_MIN ? CAL_ADC_MIN : v);
            }
            if (en == BTN_EVENT_PRESS) {
                if (storeCalibrationPoint()) {
                    go(SCREEN_CALIBRATION, false);
                    beep();
                }                                                // иначе остаёмся: тост с причиной
            }
            if (en == BTN_EVENT_LONG_PRESS) {            // отмена
                go(SCREEN_CALIBRATION, false);
                beep();
            }
            break;

        case SCREEN_BRIGHT:
            if (upGo) {
                int v = editBrightness + 26;                 // шаг ~10 %
                if (v > 255) v = 255;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
            }
            if (dnGo) {
                int v = editBrightness - 26;
                if (v < 26) v = 26;
                editBrightness = (uint8_t)v;
                display.setBrightness(editBrightness);
            }
            if (en == BTN_EVENT_PRESS) {                     // сохранить
                settings.data.brightness = editBrightness;
                settings.save();
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_BRIGHT;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {                // отмена
                display.setBrightness(settings.data.brightness);
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_BRIGHT;
                beep();
            }
            break;

        case SCREEN_ABOUT:
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS ||
                up != BTN_EVENT_NONE || dn != BTN_EVENT_NONE) {
                go(SCREEN_SETTINGS, false);
                menuCursor = SI_ABOUT;
                beep();
            }
            break;

        default:
            break;
    }
}

void Menu::update() {
    uint32_t now = millis();
    if (buttons.isPressed(BTN_ID_UP) || buttons.isPressed(BTN_ID_DOWN) ||
        buttons.isPressed(BTN_ID_ENTER)) {
        lastInputMs = now;
    }
    handleButtons();

    // Калибровка: «вышли на уровень» и защита от забытого включённого нагрева.
    if (currentScreen == SCREEN_CAL_POINT) {
        int diff = (int)adcTempRaw - (int)editCalAdc;
        if (diff < 0) diff = -diff;
        if (diff <= CAL_ADC_STABLE) { if (!calStableMs) calStableMs = now; }
        else                        calStableMs = 0;
        if (now - lastInputMs > CAL_TIMEOUT_MS) {
            go(SCREEN_CALIBRATION, false);
            showToast("ПРЕРВАНО|НЕТ НАЖАТИЙ 2 МИНУТЫ");
        }
    } else {
        calStableMs = 0;
    }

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
    if (currentScreen == SCREEN_SETTINGS && menuCursor == SI_RESET &&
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

    drawToast();
    display.update();
}

/* Всплывающее сообщение: «Заголовок|подсказка» в инвертированной плашке. */
void Menu::drawToast() {
    if (!toastText || millis() >= toastUntilMs) { toastText = nullptr; return; }
    auto &u8 = display.getU8g2();
    char title[64], hint[64];
    const char *bar = strchr(toastText, '|');
    size_t tl = bar ? (size_t)(bar - toastText) : strlen(toastText);
    if (tl >= sizeof(title)) tl = sizeof(title) - 1;
    memcpy(title, toastText, tl);
    title[tl] = '\0';
    snprintf(hint, sizeof(hint), "%s", bar ? bar + 1 : "");

    u8.setDrawColor(0);
    u8.drawBox(2, 3, 120, 26);
    u8.setDrawColor(1);
    u8.drawBox(4, 5, 116, 22);
    u8.setFont(u8g2_font_7x13_t_cyrillic);
    int tw = u8.getUTF8Width(title);
    drawText(u8, 4 + (116 - tw) / 2, bar ? 16 : 20, title, u8g2_font_7x13_t_cyrillic, 0);
    if (bar) {
        u8.setFont(u8g2_font_5x7_t_cyrillic);
        int hw = u8.getUTF8Width(hint);
        drawText(u8, 4 + (116 - hw) / 2, 25, hint, u8g2_font_5x7_t_cyrillic, 0);
    }
    u8.setDrawColor(1);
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
        drawTextR(u8, UI_RIGHT, 11, FW_VERSION,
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

    // Пока идёт регулировка, главный экран показывает редактор уставки —
    // точно такой же, как в меню (см. update() про окно и удержание).
    if (showSetpointNow) {
        drawEditor(ic_thermo, "УСТАВКА", targetTemp, "",
                   TEMP_MIN, TEMP_MAX, nullptr, &rollSet);
        return;
    }

    MainScreenData d;
    d.tempShown = shownTemp;
    d.rollFrom = rollTemp.from;
    d.rollProg = rollProgress(rollTemp, now);
    d.mode    = mode;
    d.voltage = voltage;
    d.current = current;
    d.vibro   = vibro;
    d.power   = power;
    d.heating = heatingOn;
    d.reached = reached;
    d.fault   = fault;
    {
        int16_t sl = settings.data.sleepTemp;
        d.target = sleeping ? (sl < targetTemp ? sl : targetTemp) : targetTemp;
    }
    d.calibrated = (calibratedCount() >= 2);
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
        holdProg = clamp01((float)(now - holdStartMs) / (float)BUTTON_LONG_MS);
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

        // Подпись влево, значение (или тумблер) вправо. Не влезает - выбранная
        // строка «бежит» туда-сюда, остальные аккуратно обрезаются по символу.
        const uint8_t *font = u8g2_font_9x15_t_cyrillic;
        const bool hasValue = row.value && row.value[0];
        const int valueRight = row.chevron ? 107 : 114;
        int zoneX;
        if (row.kind == LIST_TOGGLE)  zoneX = 102;
        else if (hasValue)            zoneX = valueRight - valueTextWidth(row.value, font, u8);
        else                          zoneX = row.chevron ? 110 : 118;
        const int avail = zoneX - 16 - (row.chevron || hasValue || row.kind == LIST_TOGGLE ? 4 : 2);
        u8.setFont(font);
        int labelW = valueTextWidth(row.label, font, u8);
        if (labelW <= avail) {
            if (strstr(row.label, "°")) drawValueTextR(u8, 16 + labelW, y + 14, row.label, font, fg);
            else                        drawText(u8, 16, y + 14, row.label, font, fg);
        } else if (i == cursor) {
            int off = marqueeOffset(labelW - avail, now);
            int cy0 = y < 0 ? 0 : y;
            int cy1 = y + 15 > 31 ? 31 : y + 15;
            u8.setClipWindow(16, (uint8_t)cy0, (uint8_t)(zoneX - 5), (uint8_t)cy1);
            drawText(u8, 16 - off, y + 14, row.label, font, fg);
            u8.setClipWindow(0, 0, 127, 31);
        } else {
            char cut[28];
            int n = 0, w = 0;
            const char *p = row.label;
            while (*p && n < 24) {
                int len = ((unsigned char)*p >= 0xC0) ? 2 : 1;
                char one[3] = {0, 0, 0};
                for (int k = 0; k < len && p[k]; k++) one[k] = p[k];
                int cw = u8.getUTF8Width(one);
                if (w + cw > avail) break;
                for (int k = 0; k < len && p[k]; k++) cut[n++] = p[k];
                w += cw;
                p += len;
            }
            cut[n] = '\0';
            drawText(u8, 16, y + 14, cut, font, fg);
        }

        if (row.chevron) drawChevron(u8, 110, y + 4, fg);

        if (row.kind == LIST_TOGGLE) {
            // Тумблер: ВКЛ - залитая дорожка и ползунок справа, ВЫКЛ - рамка и
            // ползунок слева. Анимируется только что переключённая строка.
            const bool animating = (toggleRow == i) && toggleProg < 1.0f;
            const bool on = row.on;
            const bool from = animating ? (bool)toggleFrom : on;
            const int tx = 102, ty = y + 4;
            const int xL = tx + 1, xR = tx + 7;
            int x0 = from ? xR : xL;
            int x1 = on ? xR : xL;
            int kx = x0 + (int)((x1 - x0) * toggleProg + (x1 >= x0 ? 0.5f : -0.5f));
            bool fillTrack = animating ? (toggleProg >= 0.5f ? on : from) : on;
            u8.setDrawColor(fg);
            if (fillTrack) {
                u8.drawBox(tx, ty, 13, 9);
                u8.setDrawColor(fg ? 0 : 1);
                u8.drawBox(kx, ty + 1, 5, 7);
            } else {
                u8.drawFrame(tx, ty, 13, 9);
                u8.drawBox(kx, ty + 1, 5, 7);
            }
            u8.setDrawColor(1);
        } else if (hasValue) {
            drawValueTextR(u8, valueRight, y + 14, row.value, font, fg);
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
    char vTarget[12], vBright[12];
    snprintf(vTarget, sizeof(vTarget), "%d", (int)targetTemp);
    snprintf(vBright, sizeof(vBright), "%d%%",
             (int)((uint16_t)settings.data.brightness * 100 / 255));

    const ListRow rows[SI_COUNT] = {
        /* SI_TARGET    */ {&ic_thermo, "УСТАВКА", vTarget, LIST_TEXT, false, false},
        /* SI_SLEEP     */ {&ic_moon, "СОН", "", LIST_TEXT, true, false},
        /* SI_CALIB     */ {&ic_target, "КАЛИБРОВКА", "", LIST_TEXT, true, false},
        /* SI_BRIGHT    */ {&ic_sun, "ЯРКОСТЬ", vBright, LIST_TEXT, false, false},
        /* SI_SOUND     */ {settings.data.buzzerEnabled ? &ic_sound_on : &ic_sound_off,
                            "ЗВУК", "", LIST_TOGGLE, false,
                            (bool)settings.data.buzzerEnabled},
        /* SI_AUTOSTART */ {&ic_play, "АВТОСТАРТ", "", LIST_TOGGLE, false,
                            !settings.data.manualStart},
        /* SI_RESET     */ {&ic_trash, "СБРОС", "ДЕРЖИ", LIST_HOLD, false, false},
        /* SI_ABOUT     */ {&ic_chip, "О ПРИБОРЕ", "", LIST_TEXT, true, false},
        /* SI_BACK      */ {&ic_back, "НАЗАД", "", LIST_TEXT, false, false},
    };
    drawList(0, rows, SI_COUNT, menuCursor);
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
                      const char *labelRight, RollState *roll) {
    auto &u8 = display.getU8g2();
    uint32_t now = millis();

    drawBitmap(u8, 1, 11, icon, 1);

    RollState &rollRef = roll ? *roll : rollEdit;
    // Поле из трёх разрядов: правый край 64, выравнивание внутри — в drawBigNumber.
    const bool wide = (currentScreen == SCREEN_CAL_POINT);   // уровень АЦП: до 4 цифр
    drawBigNumber(u8, rollRef.to, wide ? 16 : 30, 11, rollRef.from,
                  rollProgress(rollRef, now), 1, 1, wide ? 4 : 3);

    if (unit[0] == 'C' && unit[1] == '\0') {
        drawDegreeC(u8, 68, 13, 1);
    } else if (unit[0] == '%' && unit[1] == '\0') {
        // Знак % — крупный глиф из той же таблицы, что и цифры.
        drawBigGlyph(u8, '%', 68, 11, 1);
    } else if (unit[0] != '\0') {
        drawText(u8, 68, 26, unit, u8g2_font_5x7_t_cyrillic, 1);
    }

    const char *lab = labelRight ? labelRight : label;
    drawValueTextR(u8, UI_RIGHT, 10, lab, u8g2_font_7x13_t_cyrillic, 1);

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

    drawTriUp(u8, 101, 24, buttons.isPressed(BTN_ID_UP));
    drawTriDn(u8, 113, 24, buttons.isPressed(BTN_ID_DOWN));

    // Подсказка по управлению (мелко, внизу слева), фразы сменяют друг друга.
    const uint8_t *hf = u8g2_font_4x6_t_cyrillic;
    const char *hint;
    uint32_t ph = now / 2300;
    if (roll) {
        hint = "ВВОД: ГОТОВО";
    } else if (currentScreen == SCREEN_CAL_POINT) {
        static char calHint[32];
        bool stable = calStableMs && (now - calStableMs) >= 2500;
        switch (ph % 4) {
            case 0:  hint = stable ? "СВЕРЬТЕ С ТЕРМОМЕТРОМ" : "ЖДИТЕ: ЖАЛО НАГРЕВАЕТСЯ"; break;
            case 1:
                snprintf(calHint, sizeof(calHint), "СЕЙЧАС АЦП %d", (int)adcTempRaw);
                hint = calHint;
                break;
            case 2:  hint = "ВВОД: СОХРАНИТЬ"; break;
            default: hint = "УДЕРЖИ ВВОД: ОТМЕНА"; break;
        }
    } else {
        static const char *std[2] = {"ВВОД: СОХРАНИТЬ", "УДЕРЖИ ВВОД: ОТМЕНА"};
        hint = std[ph % 2];
    }
    drawText(u8, 1, 31, hint, hf, 1);
}

void Menu::drawSetTempScreen() {
    drawEditor(ic_thermo, "УСТАВКА", editTemp, "", TEMP_MIN, TEMP_MAX, nullptr);
}

void Menu::drawSleepCfgScreen() {
    // Без значений в списке: длинные слова плюс значение не помещаются в
    // 118 пикселей. Значения крупно показывает сам редактор.
    const ListRow rows[SL_COUNT] = {
        {&ic_thermo, "ТЕМПЕРАТУРА", "", LIST_TEXT, false, false},
        {&ic_moon, "СОН", "", LIST_TEXT, false, false},
        {&ic_power, "ВЫКЛЮЧЕНИЕ", "", LIST_TEXT, false, false},
        {&ic_back, "НАЗАД", "", LIST_TEXT, false, false},
    };
    drawList(1, rows, SL_COUNT, menuCursor);
}

void Menu::drawSleepEditScreen() {
    static const char *labels[] = {"ТЕМПЕРАТУРА", "СОН", "ВЫКЛЮЧЕНИЕ"};
    static const char *units[] = {"", "", ""};
    static const Bitmap *icons[] = {&ic_thermo, &ic_moon, &ic_power};
    static const int barMins[] = {50, 1, 1};
    static const int barMaxs[] = {300, 30, 60};

    uint8_t f = sleepField;
    if (f > 2) f = 2;
    const char *unit = (f == 0) ? units[f] : minutesWord(editSleepValue);
    int lo = (f == 2) ? (int)(editSleepTimeout / 60) + 1 : barMins[f];
    drawEditor(*icons[f], labels[f], editSleepValue, unit,
               lo, barMaxs[f], nullptr);
}

void Menu::drawCalibrationScreen() {
    if (currentScreen == SCREEN_CAL_POINT) {
        char lab[12];
        snprintf(lab, sizeof(lab), "%d°", (int)CAL_TEMPS[calPointIndex]);
        drawEditor(ic_target, "", editCalAdc, "", CAL_ADC_MIN, CAL_ADC_MAX, lab);
        return;
    }

    // Три фиксированные температуры; справа - уровень АЦП, который подобрал
    // пользователь ("--" - точка ещё не откалибрована).
    char labs[3][8];
    char vals[3][12];
    for (uint8_t i = 0; i < 3; i++) {
        snprintf(labs[i], sizeof(labs[i]), "%d°", (int)CAL_TEMPS[i]);
        if (settings.data.calMask & (1 << i)) {
            snprintf(vals[i], sizeof(vals[i]), "%d", (int)settings.data.calADC[i]);
        } else {
            snprintf(vals[i], sizeof(vals[i]), "--");
        }
    }
    const ListRow rows[CAL_COUNT] = {
        {&ic_target, labs[0], vals[0], LIST_TEXT, false, false},
        {&ic_target, labs[1], vals[1], LIST_TEXT, false, false},
        {&ic_target, labs[2], vals[2], LIST_TEXT, false, false},
        {&ic_back, "НАЗАД", "", LIST_TEXT, false, false},
    };
    drawList(2, rows, CAL_COUNT, calPointIndex);
}

void Menu::drawBrightScreen() {
    int pct = (int)((uint16_t)editBrightness * 100 / 255);
    drawEditor(ic_sun, "ЯРКОСТЬ", pct, "%", 10, 100, nullptr);
}

void Menu::drawAboutScreen() {
    auto &u8 = display.getU8g2();
    char buf[24];

    drawBitmap(u8, 1, 1, ic_chip, 1);
    drawText(u8, 15, 13, "ZT-N1", u8g2_font_7x13_t_cyrillic, 1);
    drawTextR(u8, UI_RIGHT, 11, FW_VERSION,
              u8g2_font_7x13_t_cyrillic, 1);

    drawBitmap(u8, 1, 17, ic_iron, 1);
    drawText(u8, 15, 29, "ПАЯЛЬНИК", u8g2_font_7x13_t_cyrillic, 1);
    snprintf(buf, sizeof(buf), "%.1f В", (double)voltage);
    drawTextR(u8, UI_RIGHT, 28, buf, u8g2_font_7x13_t_cyrillic, 1);
}
