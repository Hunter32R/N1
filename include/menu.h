#pragma once
#include <Arduino.h>
#include "ui_draw.h"

typedef enum {
    SCREEN_SPLASH = 0,
    SCREEN_MAIN,
    SCREEN_SETTINGS,
    SCREEN_SET_TEMP,
    SCREEN_SLEEP_CFG,
    SCREEN_SLEEP_EDIT,
    SCREEN_CALIBRATION,
    SCREEN_CAL_POINT,
    SCREEN_BRIGHT,
    SCREEN_ABOUT,
    SCREEN_COUNT
} Screen_t;

// Вид строки списка по макету (две строки на экране, высота 16).
enum ListKind : uint8_t {
    LIST_TEXT = 0,    // подпись + текстовое значение
    LIST_TOGGLE,      // подпись + графический тумблер
    LIST_HOLD         // подпись + «УДЕРЖ», прогресс при удержании
};

struct ListRow {
    const Bitmap *icon;
    const char *label;
    const char *value;   // текстовое значение (для LIST_TEXT/LIST_HOLD), может быть ""
    uint8_t kind;
    bool chevron;        // стрелка «>»: пункт открывает подменю
    bool on;             // состояние тумблера (LIST_TOGGLE)
};

// Команды главному автомату (main.cpp), которые выдаёт интерфейс.
enum MenuCmd : uint8_t {
    CMD_NONE = 0,
    CMD_TOGGLE_HEAT,     // короткое ENTER на главном экране: включить / выключить нагрев
    CMD_WAKE             // любая кнопка в режиме сна: проснуться (уставку не менять)
};

// Прокрутка крупного числа («одометр»)
struct RollState {
    int from;
    int to;
    uint32_t startMs;
};

class Menu {
public:
    Menu();
    void begin();
    void update();
    void draw();

    void setCurrentTemp(float t) { currentTemp = t; }
    void setTargetTemp(int16_t t) { targetTemp = t; }
    void setPower(uint8_t p) { power = p; }
    void setVoltage(float v) { voltage = v; }
    void setCurrent(float a) { current = a; }
    void setWatts(int w) { watts = w; }
    void setSleeping(bool s) { sleeping = s; }
    void setHeatingOn(bool h) { heatingOn = h; }
    void setMode(uint8_t m) { mode = m; }          // MainMode из mainscreen.h
    void setVibro(uint8_t v) { vibro = v; }
    void setFault(uint8_t f) { fault = f; }          // FaultCode из mainscreen.h
    void setReached(bool r) { reached = r; }
    MenuCmd takeCommand() { MenuCmd c = pendingCmd; pendingCmd = CMD_NONE; return c; }
    bool isMainScreen() const { return currentScreen == SCREEN_MAIN; }
    // Калибровка: пока открыт редактор точки, регулятор держит уровень АЦП
    // calibrationTargetAdc() (независимо от состояния нагрева).
    bool isCalibrating() const { return currentScreen == SCREEN_CAL_POINT; }
    uint16_t calibrationTargetAdc() const { return editCalAdc; }

private:
    void drawSplash();
    void drawMainScreen();
    void drawSettingsMenu();
    void drawSetTempScreen();
    void drawSleepCfgScreen();
    void drawSleepEditScreen();
    void drawCalibrationScreen();
    void drawBrightScreen();
    void drawAboutScreen();
    void drawEditor(const Bitmap &icon, const char *label, int value,
                    const char *unit, int barMin, int barMax,
                    const char *labelRight, RollState *roll = nullptr);
    void drawList(uint8_t listId, const ListRow *rows, uint8_t total,
                  uint8_t cursor);
    void handleButtons();
    void beep();
    void errorBeep();
    void showToast(const char *text, uint32_t ms = 1600);
    void drawToast();
    bool storeCalibrationPoint();
    void go(Screen_t s, bool forward = true);
    void captureTransOld();
    int editValue() const;

    Screen_t currentScreen;
    uint8_t menuCursor;
    uint8_t calPointIndex;

    float currentTemp;
    int16_t targetTemp;
    uint8_t power;
    float voltage;
    float current;
    int watts;
    bool sleeping;
    bool heatingOn;
    uint8_t mode;
    uint8_t vibro;
    uint8_t fault;
    bool reached;
    MenuCmd pendingCmd;

    int16_t editTemp;
    int16_t editSleepTemp;
    uint16_t editSleepTimeout;
    uint16_t editOffTimeout;
    uint16_t editCalAdc;      // уровень АЦП, который подбирает пользователь
    uint32_t lastInputMs;     // последнее нажатие любой кнопки
    uint32_t calStableMs;     // с какого момента АЦП держится на цели (0 - не держится)
    uint8_t editBrightness;
    uint8_t sleepField;
    int16_t editSleepValue;

    // Заставка
    uint32_t splashStartMs;

    // Переход между экранами (слайд): снимки старого/нового кадра
    // в буфере U8g2 (512 байт), сдвиг — по колонкам внутри страниц.
    Screen_t transFrom;
    uint32_t transStartMs;
    bool transForward;
    bool transCaptured;
    uint8_t transOld[512];
    uint8_t transNew[512];

    // Анимация списка: скольжение подсветки и прокрутка строк
    uint8_t animListId;
    uint8_t animCursor;
    uint8_t animFirst;
    uint32_t animStartMs;
    int16_t animFromFirst4;  // первая строка *4 в начале анимации
    int16_t animFromHlY4;    // Y подсветки *4 в начале анимации

    // Тумблеры (звук, автостарт): какая строка переключена последней
    uint8_t toggleRow;
    bool toggleFrom;
    uint32_t toggleStartMs;

    // Всплывающее сообщение (ошибка ввода и т.п.)
    const char *toastText;
    uint32_t toastUntilMs;

    // Удержание «СБРОС»
    bool holdActive;
    uint32_t holdStartMs;

    // Плавная температура главного экрана и прокрутки цифр
    int16_t shownTemp;
    RollState rollTemp;
    RollState rollSet;    // прокрутка уставки при регулировке с главного экрана
    RollState rollEdit;
    Screen_t editRollScreen;   // для какого экрана инициализирована rollEdit

    // Пока идёт регулировка на главном экране, в центре — уставка;
    // текущая температура её не перебивает (окно 3 с + удержание кнопок).
    bool showSetpointNow;
    bool prevShowSet;

    // Достижение уставки («поп» галочки) и подчёркивание SET
    bool wasReached;
    uint32_t reachedStartMs;
    uint32_t lastSetChangeMs;

    // Цель меняется кнопками на главном экране: значение применяется сразу,
    // а EEPROM пишется один раз после паузы (чтобы не изнашивать память).
    bool targetDirty;
    uint32_t targetDirtyMs;
};

extern Menu menu;
