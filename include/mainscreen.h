#pragma once
/*
 * Главный экран в стиле оригинальной прошивки (96x16, область 90 px):
 *
 *   SOL        SET320     слева три строки мелким шрифтом 4x5:
 *   ⚡12V   320°C         режим / напряжение питания / мощность;
 *   17W                   по центру крупно температура, справа вверху уставка.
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
    int16_t target;     // уставка, показываемая справа вверху
    uint8_t mode;       // MainMode
    float   voltage;    // питание, В
    int     watts;      // мощность, Вт
};

typedef void (*PixelFn)(void *ctx, int x, int y);

void renderMainScreen(const MainScreenData &d, PixelFn px, void *ctx);
