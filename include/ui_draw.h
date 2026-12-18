#pragma once
/*
 * ui_draw — общие примитивы интерфейса (U8g2, координаты полезной
 * области 122x32; сдвиг +6 на панель делается в Display::update()).
 *
 * Тексты рисуются шрифтами U8g2 (7x13 / 8x13 / 5x7 и др.), крупные
 * числа — собственными пиксельными цифрами 10x16 с прокруткой
 * («одометр») при смене значения, иконки — строковыми битмапами
 * из icons.h.
 */
#include <Arduino.h>
#include <U8g2lib.h>
#include "icons.h"

// Полезная ширина/правая граница кадра (панель 128, левые 6 колонок — сдвиг).
#define UI_W        122
#define UI_RIGHT    120

// Иконка строковой битмапой. color: 1 — светится, 0 — гасится.
void drawBitmap(U8G2 &u8, int x, int y, const Bitmap &b, uint8_t color,
                int maxRows = 255);

// Иконка, увеличенная в scale раз (пиксель -> квадрат scale x scale).
void drawBitmapScaled(U8G2 &u8, int x, int y, const Bitmap &b, int scale,
                      uint8_t color);

// Стрелка-шеврон «>» 4x7 (пункт открывает подменю).
void drawChevron(U8G2 &u8, int x, int y, uint8_t color);

// Иконка для строки прогресса удержания: пиксели левее splitX рисуются
// colorIn, правее — colorOut.
void drawBitmapSplit(U8G2 &u8, int x, int y, const Bitmap &b,
                     int splitX, uint8_t colorIn, uint8_t colorOut);

// Текст шрифтом font цветом color с базовой линией ybase.
// Возвращает x за последним символом.
int drawText(U8G2 &u8, int x, int ybase, const char *s,
             const uint8_t *font, uint8_t color);

// Тот же текст с выравниванием по правому краю xright.
int drawTextR(U8G2 &u8, int xright, int ybase, const char *s,
              const uint8_t *font, uint8_t color);

// Текст значения меню: символ '°' отсутствует в шрифтах U8g2,
// поэтому рисуется вручную кольцом 3x3 и в ширину не считается
// глифом шрифта (добавляется 5 px).
int valueTextWidth(const char *s, const uint8_t *font, U8G2 &u8);
int drawValueText(U8G2 &u8, int x, int ybase, const char *s,
                  const uint8_t *font, uint8_t color);
int drawValueTextR(U8G2 &u8, int xright, int ybase, const char *s,
                   const uint8_t *font, uint8_t color);

// Текст с пословной (поглифно) сменой цвета на границе splitX —
// для прогресса удержания «СБРОС».
void drawTextSplit(U8G2 &u8, int x, int ybase, const char *s,
                   const uint8_t *font, int splitX,
                   uint8_t colorIn, uint8_t colorOut);

// Крупное число цифрами 10x16. Поле из трёх разрядов начинается
// с x (короткие числа выравниваются вправо). При oldValue>=0 и
// prog<1 разряды «прокручиваются» от oldValue к value (увеличение —
// снизу вверх, уменьшение — вверх вниз), каждый разряд обрезан
// по высоте глифа (15 px). value<0 — прочерки «---».
// Возвращает x за последним разрядом.
// fieldDigits - сколько разрядов в поле (3 для температуры, 4 для уровня АЦП).
int drawBigNumber(U8G2 &u8, int value, int x, int y,
                  int oldValue, float prog, uint8_t color, int scale = 1,
                  int fieldDigits = 3);

// Символ «°C»: ромб-градус + буква C шрифтом 7x13, низ буквы
// на базовой линии y+13.
void drawDegreeC(U8G2 &u8, int x, int y, uint8_t color);

// Один крупный глиф (цифры, '-', '%', буквы Z/T/N) из той же таблицы,
// что и крупные числа, — для заставки и знака процента.
void drawBigGlyph(U8G2 &u8, char ch, int x, int y, uint8_t color);
