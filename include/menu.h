#pragma once
#include <Arduino.h>

typedef enum {
    SCREEN_MAIN = 0,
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
    void setFault(bool f) { fault = f; }
    void setReached(bool r) { reached = r; }

private:
    void drawMainScreen();
    void drawSettingsMenu();
    void drawSetTempScreen();
    void drawSleepCfgScreen();
    void drawSleepEditScreen();
    void drawCalibrationScreen();
    void drawBrightScreen();
    void drawAboutScreen();
    void handleButtons();
    void beep();
    void go(Screen_t s);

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
    bool fault;
    bool reached;

    int16_t editTemp;
    int16_t editSleepTemp;
    uint16_t editSleepTimeout;
    uint16_t editOffTimeout;
    int16_t editCalTemp;
    uint8_t editBrightness;
    uint8_t sleepField;
    int16_t editSleepValue;

    // Анимации
    uint32_t screenMs;       // начало перехода между экранами
    int16_t  hl;             // позиция подсветки (в 1/4 px)
    uint8_t  hlFirst;        // первая видимая строка, к которой привязан hl
    int16_t  shownTemp;      // плавно «догоняющая» температура
    int16_t  shownEdit;      // плавно «догоняющее» значение редактора
    uint32_t popMs;          // вспышка изменённого значения

    // Цель меняется кнопками на главном экране: значение применяется сразу,
    // а EEPROM пишется один раз после паузы (чтобы не изнашивать память).
    bool targetDirty;
    uint32_t targetDirtyMs;
};

extern Menu menu;
