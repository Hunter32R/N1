#pragma once
#include <Arduino.h>

typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_PRESS,
    BTN_EVENT_LONG_PRESS,
    BTN_EVENT_REPEAT
} ButtonEvent_t;

typedef enum {
    BTN_ID_UP = 0,
    BTN_ID_DOWN,
    BTN_ID_ENTER,
    BTN_COUNT
} ButtonId_t;

class Buttons {
public:
    Buttons();
    void begin();
    void update();
    ButtonEvent_t getEvent(ButtonId_t id);
    bool isPressed(ButtonId_t id);
    
private:
    struct ButtonState {
        uint8_t pin;
        bool currentState;
        bool lastState;
        bool eventConsumed;
        uint32_t pressTime;
        uint32_t lastRepeatTime;
        ButtonEvent_t event;
    };
    
    ButtonState btn[BTN_COUNT];
};

extern Buttons buttons;
