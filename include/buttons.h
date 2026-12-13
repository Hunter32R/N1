#pragma once
#include <Arduino.h>

typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_PRESS,        // UP/DOWN: сразу при нажатии; ENTER: по отпусканию (короткое)
    BTN_EVENT_LONG_PRESS,   // только ENTER: удержание дольше BUTTON_LONG_MS
    BTN_EVENT_REPEAT        // только UP/DOWN: автоповтор при удержании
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
    // Сколько мс кнопка удерживается (0, если не нажата).
    uint32_t heldMs(ButtonId_t id);
    // Сколько автоповторов выдано с момента нажатия (для ускорения шага).
    uint16_t repeatCount(ButtonId_t id);

private:
    struct ButtonState {
        uint8_t pin;
        bool autoRepeat;        // UP/DOWN: PRESS при нажатии + REPEAT
        bool stable;            // состояние после антидребезга (true = нажата)
        bool lastRaw;
        bool longSent;
        uint32_t changeMs;      // момент последнего изменения «сырого» уровня
        uint32_t downMs;        // момент нажатия
        uint32_t lastRepeatMs;
        uint16_t repeats;
        ButtonEvent_t event;
    };

    ButtonState btn[BTN_COUNT];
};

extern Buttons buttons;
