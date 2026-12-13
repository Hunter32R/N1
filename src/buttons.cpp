#include "buttons.h"
#include "pins.h"
#include "config.h"
#include <string.h>

Buttons buttons;

Buttons::Buttons() {
    // Кнопка 1 (PB9) — «меньше» (DOWN), кнопка 2 (PB8) — «больше» (UP),
    // кнопка 3 (PB4) — Enter/Menu. Вся логика UI работает с UP/DOWN.
    memset(btn, 0, sizeof(btn));
    btn[BTN_ID_UP].pin    = PIN_BTN2;   // PB8, кнопка 2: больше / +
    btn[BTN_ID_DOWN].pin  = PIN_BTN1;   // PB9, кнопка 1: меньше / -
    btn[BTN_ID_ENTER].pin = PIN_BTN3;   // PB4, кнопка 3: Enter/Menu
    btn[BTN_ID_UP].autoRepeat = true;
    btn[BTN_ID_DOWN].autoRepeat = true;
    btn[BTN_ID_ENTER].autoRepeat = false;
}

void Buttons::begin() {
    // Кнопки: при нажатии подают +3.3V через общий резистор 1кОм
    // В покое: LOW (подтяжка к GND), при нажатии: HIGH
    for (int i = 0; i < BTN_COUNT; i++) {
        pinMode(btn[i].pin, INPUT_PULLDOWN);
        btn[i].stable = false;
        btn[i].lastRaw = false;
        btn[i].longSent = false;
        btn[i].changeMs = millis();
        btn[i].downMs = 0;
        btn[i].lastRepeatMs = 0;
        btn[i].repeats = 0;
        btn[i].event = BTN_EVENT_NONE;
    }
}

void Buttons::update() {
    uint32_t now = millis();

    for (int i = 0; i < BTN_COUNT; i++) {
        ButtonState &b = btn[i];
        bool raw = (digitalRead(b.pin) == HIGH);

        if (raw != b.lastRaw) {
            b.lastRaw = raw;
            b.changeMs = now;
        }

        // Антидребезг: уровень должен продержаться DEBOUNCE_MS.
        if (raw != b.stable && (now - b.changeMs) >= DEBOUNCE_MS) {
            b.stable = raw;
            if (b.stable) {
                b.downMs = now;
                b.lastRepeatMs = now;
                b.longSent = false;
                b.repeats = 0;
                if (b.autoRepeat) b.event = BTN_EVENT_PRESS;      // сразу
            } else {
                // отпускание: короткое нажатие ENTER, если не было долгого
                if (!b.autoRepeat && !b.longSent) b.event = BTN_EVENT_PRESS;
            }
        }

        if (b.stable) {
            uint32_t held = now - b.downMs;
            if (b.autoRepeat) {
                if (held >= BUTTON_REPEAT_START_MS) {
                    uint32_t interval = (held >= BUTTON_REPEAT_FAST_AFTER_MS)
                                            ? BUTTON_REPEAT_FAST_MS
                                            : BUTTON_REPEAT_SLOW_MS;
                    if ((now - b.lastRepeatMs) >= interval) {
                        b.lastRepeatMs = now;
                        if (b.repeats < 65535) b.repeats++;
                        if (b.event == BTN_EVENT_NONE) b.event = BTN_EVENT_REPEAT;
                    }
                }
            } else if (!b.longSent && held >= BUTTON_LONG_MS) {
                b.longSent = true;
                b.event = BTN_EVENT_LONG_PRESS;
            }
        }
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
    return btn[id].stable;
}

uint32_t Buttons::heldMs(ButtonId_t id) {
    if (id >= BTN_COUNT || !btn[id].stable) return 0;
    return millis() - btn[id].downMs;
}

uint16_t Buttons::repeatCount(ButtonId_t id) {
    if (id >= BTN_COUNT) return 0;
    return btn[id].repeats;
}
