#pragma once
/*
 * Главный экран (128x32, полезная область 122 px):
 *
 *   [icon]SOL                SET320   верхняя строка: режим / уставка;
 *    ┌────────┐             3.9V     крупно температура (8x16);
 *    │ 320°C  │             0.0A     правый столбик: U / I / P;
 *    └────────┘   ((•))  ^   0W      снизу: вибро, нагрев, полоса прогрева.
 *   ▓▓▓▓▓░░░░░░░░
 *
 * Рисование идёт через функцию-«пиксель», поэтому модуль не зависит от U8g2
 * и его можно проверить на компьютере.
 */
#include <stdint.h>

enum MainMode : uint8_t {
    MODE_OFF = 0,     // нагрев выключен
    MODE_IDLE,        // ждёт касания/вибрации
    MODE_SOLDER,      // пайка (нагрев до уставки)
    MODE_SLEEP        // спящий режим (пониженная температура)
};

struct MainScreenData {
    float   temp;       // текущая (уже сглаженная) температура, °C
    int16_t target;     // уставка
    uint8_t mode;       // MainMode
    float   voltage;    // питание, В
    float   current;    // потребляемый ток, А
    int     watts;      // мощность, Вт
    uint8_t vibro;      // уровень датчика вибрации 0..3
    uint8_t power;      // скважность нагрева 0..100
    bool    heating;    // ключ греет
    bool    reached;    // температура достигла уставки
    bool    fault;      // нет датчика / перегрев
    uint32_t anim;      // millis() для анимаций
};

typedef void (*PixelFn)(void *ctx, int x, int y);

// Крупное число 8x16 (цифры 0..9, отрицательное значение — прочерки).
// Возвращает ширину нарисованного блока в пикселях.
int drawBigNumber(int value, int x, int y, PixelFn px, void *ctx);

void renderMainScreen(const MainScreenData &d, PixelFn px, void *ctx);
