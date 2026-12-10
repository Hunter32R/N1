#include "menu.h"
#include "display.h"
#include "buttons.h"
#include "settings.h"
#include "config.h"
#include "pins.h"

Menu menu;

Menu::Menu() {
    currentScreen = SCREEN_MAIN;
    menuCursor = 0;
    calPointIndex = 0;
    currentTemp = 0;
    targetTemp = TEMP_DEFAULT;
    power = 0;
    voltage = 0;
    sleeping = false;
    heatingOn = false;
}

void Menu::begin() {
    targetTemp = settings.data.targetTemp;
}

void Menu::beep() {
    if (settings.data.buzzerEnabled) {
        tone(PIN_BUZZER, BUZZER_FREQ_HZ, BUZZER_BEEP_MS);
    }
}

void Menu::handleButtons() {
    ButtonEvent_t up = buttons.getEvent(BTN_ID_UP);
    ButtonEvent_t dn = buttons.getEvent(BTN_ID_DOWN);
    ButtonEvent_t en = buttons.getEvent(BTN_ID_ENTER);
    
    switch (currentScreen) {
        case SCREEN_MAIN:
            if (up == BTN_EVENT_PRESS || up == BTN_EVENT_REPEAT) {
                targetTemp += TEMP_STEP;
                if (targetTemp > TEMP_MAX) targetTemp = TEMP_MAX;
                settings.data.targetTemp = targetTemp;
                settings.save();
            }
            if (dn == BTN_EVENT_PRESS || dn == BTN_EVENT_REPEAT) {
                targetTemp -= TEMP_STEP;
                if (targetTemp < TEMP_MIN) targetTemp = TEMP_MIN;
                settings.data.targetTemp = targetTemp;
                settings.save();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 0;
                beep();
            }
            break;
            
        case SCREEN_SETTINGS: {
            const uint8_t items = 6;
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
                    case 0: // Температура
                        currentScreen = SCREEN_SET_TEMP;
                        editTemp = targetTemp;
                        break;
                    case 1: // Сон
                        currentScreen = SCREEN_SLEEP_CFG;
                        editSleepTemp = settings.data.sleepTemp;
                        editSleepTimeout = settings.data.sleepTimeout;
                        editOffTimeout = settings.data.offTimeout;
                        menuCursor = 0;
                        break;
                    case 2: // Калибровка
                        currentScreen = SCREEN_CALIBRATION;
                        calPointIndex = 0;
                        break;
                    case 3: // Яркость
                        settings.data.brightness += 50;
                        if (settings.data.brightness > 255) settings.data.brightness = 50;
                        display.setBrightness(settings.data.brightness);
                        settings.save();
                        break;
                    case 4: // Зуммер
                        settings.data.buzzerEnabled = !settings.data.buzzerEnabled;
                        settings.save();
                        break;
                    case 5: // Сброс
                        settings.resetToDefaults();
                        settings.save();
                        targetTemp = settings.data.targetTemp;
                        currentScreen = SCREEN_MAIN;
                        break;
                }
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_MAIN;
                beep();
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
                currentScreen = SCREEN_SETTINGS;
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
            if (up == BTN_EVENT_REPEAT) {
                if (menuCursor == 0) { editSleepTemp += 10; if (editSleepTemp > 300) editSleepTemp = 300; }
                if (menuCursor == 1) { editSleepTimeout += 30; if (editSleepTimeout > 1800) editSleepTimeout = 1800; }
                if (menuCursor == 2) { editOffTimeout += 60; if (editOffTimeout > 3600) editOffTimeout = 3600; }
            }
            if (dn == BTN_EVENT_REPEAT) {
                if (menuCursor == 0) { editSleepTemp -= 10; if (editSleepTemp < 50) editSleepTemp = 50; }
                if (menuCursor == 1) { if (editSleepTimeout > 30) editSleepTimeout -= 30; }
                if (menuCursor == 2) { if (editOffTimeout > 60) editOffTimeout -= 60; }
            }
            if (en == BTN_EVENT_PRESS) {
                settings.data.sleepTemp = editSleepTemp;
                settings.data.sleepTimeout = editSleepTimeout;
                settings.data.offTimeout = editOffTimeout;
                settings.save();
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 1;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                menuCursor = 1;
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
                editCalTemp = settings.data.calTemp[calPointIndex];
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
                settings.data.calTemp[calPointIndex] = editCalTemp;
                settings.save();
                currentScreen = SCREEN_CALIBRATION;
                beep();
            }
            if (en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_CALIBRATION;
                beep();
            }
            break;
            
        case SCREEN_ABOUT:
            if (en == BTN_EVENT_PRESS || en == BTN_EVENT_LONG_PRESS) {
                currentScreen = SCREEN_SETTINGS;
                beep();
            }
            break;
            
        default: break;
    }
}

void Menu::update() {
    handleButtons();
}

void Menu::draw() {
    auto& u8 = display.getU8g2();
    u8.clearBuffer();
    
    switch (currentScreen) {
        case SCREEN_MAIN:       drawMainScreen(); break;
        case SCREEN_SETTINGS:   drawSettingsMenu(); break;
        case SCREEN_SET_TEMP:   drawSetTempScreen(); break;
        case SCREEN_SLEEP_CFG:  drawSleepCfgScreen(); break;
        case SCREEN_CALIBRATION:
        case SCREEN_CAL_POINT:  drawCalibrationScreen(); break;
        case SCREEN_ABOUT:      drawAboutScreen(); break;
        default: break;
    }
    
    display.update();
}

void Menu::drawMainScreen() {
    auto& u8 = display.getU8g2();
    
    // Верхняя строка (y=7): текущая температура
    u8.setFont(u8g2_font_9x15_tr);
    char buf[16];
    if (currentTemp < 0) {
        snprintf(buf, sizeof(buf), "---");
    } else {
        snprintf(buf, sizeof(buf), "%3d", (int)currentTemp);
    }
    u8.drawStr(0, 13, buf);
    
    // Целевая температура поменьше справа
    u8.setFont(u8g2_font_5x7_tr);
    snprintf(buf, sizeof(buf), "/%d", targetTemp);
    u8.drawStr(32, 13, buf);
    
    // Индикатор нагрева
    if (heatingOn && (millis() / 250) % 2) {
        u8.drawFrame(58, 4, 7, 9);
        u8.drawBox(60, 6, 3, 5);
    }
    
    // Индикатор сна
    if (sleeping) {
        u8.drawStr(70, 13, "SLP");
    }
    
    // Нижняя строка (y=16 не влезет — используем ту же строку, но правее)
    // Для 16-строчного экрана нижнюю строку рисуем в той же области,
    // но можно сделать двухстраничную анимацию. Пока просто компактно:
    // Показываем мощность и напряжение в одной строке с температурой — 
    // чередуем каждые 2 секунды.
    static uint32_t lastSwitch = 0;
    static bool showExtra = false;
    if (millis() - lastSwitch > 2000) {
        showExtra = !showExtra;
        lastSwitch = millis();
    }
    
    if (!showExtra) {
        // Режим 1: мощность и напряжение внизу
        u8.setFont(u8g2_font_4x6_tr);
        snprintf(buf, sizeof(buf), "%d%%", (int)(heater.getPower() / 10));
        u8.drawStr(0, 16, buf);  // 16 = вторая строка для 4x6 шрифта
        
        snprintf(buf, sizeof(buf), "%.1fV", voltage);
        u8.drawStr(30, 16, buf);
    } else {
        u8.setFont(u8g2_font_4x6_tr);
        snprintf(buf, sizeof(buf), "SET:%d", targetTemp);
        u8.drawStr(0, 16, buf);
    }
}

void Menu::drawSettingsMenu() {
    auto& u8 = display.getU8g2();
    u8.setFont(u8g2_font_5x7_tr);
    
    const char* items[] = {
        "Temp", "Sleep", "Cal",
        "Bright", "Buzzer", "Reset"
    };
    
    // Заголовок
    u8.drawStr(0, 7, "SETTINGS");
    
    // Показываем 2 пункта вокруг курсора
    int prev = menuCursor > 0 ? menuCursor - 1 : 0;
    int next = menuCursor;
    
    char buf[20];
    snprintf(buf, sizeof(buf), "%s%s", prev == menuCursor ? ">" : " ", items[prev]);
    u8.drawStr(0, 16, buf);
    
    if (next != prev && next < 6) {
        snprintf(buf, sizeof(buf), "%s%s", next == menuCursor ? ">" : " ", items[next]);
        u8.drawStr(48, 16, buf);
    }
}

void Menu::drawSetTempScreen() {
    auto& u8 = display.getU8g2();
    char buf[20];
    
    u8.setFont(u8g2_font_5x7_tr);
    u8.drawStr(0, 7, "SET TEMP:");
    
    u8.setFont(u8g2_font_9x15_tr);
    snprintf(buf, sizeof(buf), "%3d", editTemp);
    u8.drawStr(20, 16, buf);  // на второй строке крупно
}

void Menu::drawSleepCfgScreen() {
    auto& u8 = display.getU8g2();
    u8.setFont(u8g2_font_5x7_tr);
    
    char buf[20];
    const char* c0 = (menuCursor == 0) ? ">" : " ";
    const char* c1 = (menuCursor == 1) ? ">" : " ";
    const char* c2 = (menuCursor == 2) ? ">" : " ";
    
    // Показываем только текущий редактируемый параметр
    switch (menuCursor) {
        case 0:
            snprintf(buf, sizeof(buf), "%sSleep T:%3dC", c0, editSleepTemp);
            u8.drawStr(0, 7, buf);
            u8.drawStr(0, 16, "UP/DN to change");
            break;
        case 1:
            snprintf(buf, sizeof(buf), "%sSleep t:%3ds", c1, editSleepTimeout);
            u8.drawStr(0, 7, buf);
            u8.drawStr(0, 16, "UP/DN to change");
            break;
        case 2:
            snprintf(buf, sizeof(buf), "%sOff t: %3ds", c2, editOffTimeout);
            u8.drawStr(0, 7, buf);
            u8.drawStr(0, 16, "UP/DN to change");
            break;
    }
}

void Menu::drawCalibrationScreen() {
    auto& u8 = display.getU8g2();
    u8.setFont(u8g2_font_5x7_tr);
    char buf[20];
    
    if (currentScreen == SCREEN_CAL_POINT) {
        snprintf(buf, sizeof(buf), "CAL P%d", calPointIndex + 1);
        u8.drawStr(0, 7, buf);
        snprintf(buf, sizeof(buf), "%3d C", editCalTemp);
        u8.drawStr(20, 16, buf);
    } else {
        u8.drawStr(0, 7, "CALIBRATION");
        const char* c = (calPointIndex == 0) ? ">" : " ";
        snprintf(buf, sizeof(buf), "%sP1:%3d", c, settings.data.calTemp[0]);
        u8.drawStr(0, 16, buf);
    }
}

void Menu::drawAboutScreen() {
    auto& u8 = display.getU8g2();
    u8.setFont(u8g2_font_5x7_tr);
    u8.drawStr(0, 7, "ZT-N1 v" FW_VERSION);
    u8.drawStr(0, 16, FW_DATE);
}
