#pragma once
#include <Arduino.h>

typedef enum {
    SCREEN_MAIN = 0,
    SCREEN_SETTINGS,
    SCREEN_SET_TEMP,
    SCREEN_SLEEP_CFG,
    SCREEN_CALIBRATION,
    SCREEN_CAL_POINT,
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
    void setSleeping(bool s) { sleeping = s; }
    void setHeatingOn(bool h) { heatingOn = h; }
    
private:
    void drawMainScreen();
    void drawSettingsMenu();
    void drawSetTempScreen();
    void drawSleepCfgScreen();
    void drawCalibrationScreen();
    void drawAboutScreen();
    void handleButtons();
    void beep();
    
    Screen_t currentScreen;
    uint8_t menuCursor;
    uint8_t calPointIndex;
    
    float currentTemp;
    int16_t targetTemp;
    uint8_t power;
    float voltage;
    bool sleeping;
    bool heatingOn;
    
    // Временные значения для редактирования
    int16_t editTemp;
    int16_t editSleepTemp;
    uint16_t editSleepTimeout;
    uint16_t editOffTimeout;
    int16_t editCalTemp;
};

extern Menu menu;
