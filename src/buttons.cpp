#include "buttons.h"
#include "pins.h"
#include "config.h"

Buttons buttons;

Buttons::Buttons() {
    btn[BTN_ID_UP].pin    = PIN_BTN1;   // PB4
    btn[BTN_ID_DOWN].pin  = PIN_BTN2;   // PB8
    btn[BTN_ID_ENTER].pin = PIN_BTN3;   // PB9
}

void Buttons::begin() {
    // JTAG должен быть уже отключён в setup() до вызова этой функции!
    
    for (int i = 0; i < BTN_COUNT; i++) {
        // INPUT_PULLDOWN — внутренняя подтяжка к GND (~40 кОм)
        // В покое пин = LOW, при нажатии (подача +3.3V через резистор 1кОм) = HIGH
        pinMode(btn[i].pin, INPUT_PULLDOWN);
        
        btn[i].currentState = LOW;  // В покое — LOW
        btn[i].lastState = LOW;
        btn[i].eventConsumed = true;
        btn[i].pressTime = 0;
        btn[i].lastRepeatTime = 0;
        btn[i].event = BTN_EVENT_NONE;
    }
    
    // Отдельно для PA15 (датчик вибрации) — та же логика
    pinMode(PIN_VIBRO, INPUT_PULLDOWN);
}

void Buttons::update() {
    uint32_t now = millis();
    
    for (int i = 0; i < BTN_COUNT; i++) {
        bool raw = digitalRead(btn[i].pin);
        
        // Дебаунс
        if (raw != btn[i].lastState) {
            btn[i].pressTime = now;
        }
        
        if ((now - btn[i].pressTime) > DEBOUNCE_MS) {
            if (raw != btn[i].currentState) {
                btn[i].currentState = raw;
                
                if (raw == HIGH) {
                    // Нажата (подача +3.3V через резистор)
                    btn[i].pressTime = now;
                    btn[i].eventConsumed = false;
                } else {
                    // Отпущена (подтяжка к GND)
                    if (!btn[i].eventConsumed) {
                        btn[i].event = BTN_EVENT_PRESS;
                    }
                }
            }
            
            // Долгое нажатие и автоповтор
            if (btn[i].currentState == HIGH) {  // Изменено с LOW на HIGH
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
    return btn[id].currentState == HIGH;  // Изменено с LOW на HIGH
}
