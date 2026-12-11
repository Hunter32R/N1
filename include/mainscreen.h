#pragma once
/*
 * Главный экран в стиле оригинальной прошивки (128x32, область 122 px):
 *
 *   SOL                  SET320   верхняя строка: режим / уставка;
 *   ┌──────────┐          12.4V   крупно температура (8x16), справа
 *   │ 320°C    │          3.2A    столбик: напряжение, ток, мощность;
 *   └──────────┘          45W     снизу слева — полоса прогрева до уставки.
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
    float   temp;       // текущая температура, °C (< 10 = нет данных)
    int16_t target;     // уставка
    uint8_t mode;       // MainMode
    float   voltage;    // питание, В
    float   current;    // потребляемый ток, А
    int     watts;      // мощность, Вт
};

typedef void (*PixelFn)(void *ctx, int x, int y);

// Крупное число 8x16 (цифры 0..9, отрицательное значение — прочерки).
// Возвращает ширину нарисованного блока в пикселях.
int drawBigNumber(int value, int x, int y, PixelFn px, void *ctx);

void renderMainScreen(const MainScreenData &d, PixelFn px, void *ctx);
