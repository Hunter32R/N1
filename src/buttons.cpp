#include "buttons.h"
#include "pins.h"
#include "config.h"

Buttons buttons;

Buttons::Buttons() {
    // Кнопка 1 (PB4) — «меньше» (DOWN), кнопка 2 (PB8) — «больше» (UP),
    // кнопка 3 (PB9) — Enter/Menu. Вся логика UI работает с UP/DOWN.
    btn[BTN_ID_UP].pin    = PIN_BTN2;   // PB8, кнопка 2: больше / +
    btn[BTN_ID_DOWN].pin  = PIN_BTN1;   // PB4, кнопка 1: меньше / -
    btn[BTN_ID_ENTER].pin = PIN_BTN3;   // PB9, кнопка 3: Enter/Menu
}

void Buttons::begin() {
    // Кнопки: при нажатии подают +3.3V через общий резистор 1кОм
    // В покое: LOW (подтяжка к GND), при нажатии: HIGH
    
    for (int i = 0; i < BTN_COUNT; i++) {
        pinMode(btn[i].pin, INPUT_PULLDOWN);
        
        btn[i].currentState = LOW;
        btn[i].lastState = LOW;
        btn[i].eventConsumed = true;
        btn[i].pressTime = 0;
        btn[i].lastRepeatTime = 0;
        btn[i].event = BTN_EVENT_NONE;
    }
}

void Buttons::update() {
    uint32_t now = millis();
    
    for (int i = 0; i < BTN_COUNT; i++) {
        bool raw = digitalRead(btn[i].pin);
        
        if (raw != btn[i].lastState) {
            btn[i].pressTime = now;
        }
        
        if ((now - btn[i].pressTime) > DEBOUNCE_MS) {
            if (raw != btn[i].currentState) {
                btn[i].currentState = raw;
                
                if (raw == HIGH) {
                    // Нажата (+3.3V через резистор)
                    btn[i].pressTime = now;
                    btn[i].eventConsumed = false;
                } else {
                    // Отпущена (подтяжка к GND)
                    if (!btn[i].eventConsumed) {
                        btn[i].event = BTN_EVENT_PRESS;
                    }
                }
            }
            
            if (btn[i].currentState == HIGH) {
                uint32_t held = now - btn[i].pressTime;
                
                if (held > 1000 && !btn[i].eventConsumed) {
                    btn[i].event = BTN_EVENT_LONG_PRESS;
                    btn[i].eventConsumed = true;
                    btn[i].lastRepeatTime = now;
                } else if (held > 1000 && btn[i].eventConsumed) {
                    if ((now - btn[i].lastRepeatTime) > BUTTON_REPEAT_MS) {
                        btn[i].event = BTN_EVENT_REPEAT;
                        btn[i].lastRepeatTime = now;
                    }
                }
            }
        }
        
        btn[i].lastState = raw;
    }
}

ButtonEvent_t Buttons::getEvent(ButtonId_t id) {
    if (id >= BTN_COUNT) return BTN_EVENT_NONE;
    ButtonEvent_t e = btn[id].event;
    btn[id].event = BTN_EVENT_NONE;
    return e;
}

bool Buttons::isPressed(ButtonId_t id) {
    if (id >= BTN_COUNT) return false;
    return btn[id].currentState == HIGH;
}
