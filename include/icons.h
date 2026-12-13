#pragma once
#include <stdint.h>

// Пиксельные иконки (строки 'X' — светящийся пиксель).
// Основная сетка меню/состояний — 12x14, splash-пламя — 18x22.

struct Bitmap {
    const char *const *rows;
    uint8_t w;
    uint8_t h;
};

static const char *const ic_thermo_rows[] = {
    ".....XX.....",
    "....XXXX....",
    "....X..X....",
    "....X..X....",
    "....X..X....",
    "....X..X....",
    "....X..X....",
    "....X..X....",
    "....X..X....",
    "...X.XX.X...",
    "...XX..XX...",
    "...X.XX.X...",
    "....XXXX....",
    ".....XX.....",
};
static const Bitmap ic_thermo = {ic_thermo_rows, 12, 14};

static const char *const ic_moon_rows[] = {
    "....XXXX.X..",
    "..XX....XX..",
    ".XX.........",
    ".XX.....X...",
    "XX..........",
    "XX....XX....",
    "XX..........",
    ".XX.....X...",
    ".XX.........",
    "..XX....XX..",
    "....XXXX....",
    "............",
    "............",
    "............",
};
static const Bitmap ic_moon = {ic_moon_rows, 12, 14};

static const char *const ic_target_rows[] = {
    ".....XX.....",
    "...XX..XX...",
    "..X......X..",
    ".XX......XX.",
    ".X...XX...X.",
    "XX...XX...XX",
    "XX..XXXX..XX",
    "XX...XX...XX",
    ".X...XX...X.",
    ".XX......XX.",
    "..X......X..",
    "...XX..XX...",
    ".....XX.....",
    "............",
};
static const Bitmap ic_target = {ic_target_rows, 12, 14};

static const char *const ic_sun_rows[] = {
    ".....XX.....",
    ".X...XX...X.",
    "....XXXX....",
    "..XXXXXXXX..",
    ".XX.XXXX.XX.",
    ".XXXXXXXXXX.",
    "XXXXXXXXXXXX",
    ".XXXXXXXXXX.",
    ".XX.XXXX.XX.",
    "..XXXXXXXX..",
    "....XXXX....",
    ".X...XX...X.",
    ".....XX.....",
    "............",
};
static const Bitmap ic_sun = {ic_sun_rows, 12, 14};

static const char *const ic_sound_on_rows[] = {
    "....XX......",
    "...XXXX.....",
    "..XXXXX..X..",
    ".XXXXXX..X.X",
    "XXXXXX....X.",
    "XXXXXX...X..",
    "XXXXXX...X..",
    "XXXXXX....X.",
    ".XXXXXX..X.X",
    "..XXXXX..X..",
    "...XXXX.....",
    "....XX......",
    "............",
    "............",
};
static const Bitmap ic_sound_on = {ic_sound_on_rows, 12, 14};

static const char *const ic_sound_off_rows[] = {
    "....XX......",
    "...XXXX.....",
    "..XXXXX.X.X.",
    ".XXXXXX...XX",
    "XXXXXX....XX",
    "XXXXXX...XX.",
    "XXXXXX....XX",
    "XXXXXX...XX.",
    ".XXXXXX...XX",
    "..XXXXX.X.X.",
    "...XXXX.....",
    "....XX......",
    "............",
    "............",
};
static const Bitmap ic_sound_off = {ic_sound_off_rows, 12, 14};

static const char *const ic_trash_rows[] = {
    "...XXXXXX...",
    "..XXXXXXXX..",
    "..X......X..",
    "..X.XX..X...",
    "..X.XX..X...",
    "..X.XX..X...",
    "..X.XX..X...",
    "..X.XX..X...",
    "..X.XX..X...",
    "..XX....XX..",
    "..X......X..",
    "...XXXXXX...",
    "............",
    "............",
};
static const Bitmap ic_trash = {ic_trash_rows, 12, 14};

static const char *const ic_chip_rows[] = {
    ".X..X..X....",
    ".X..X..X....",
    ".XXXXXXXXX..",
    ".X.......X..",
    ".X.XXXXX.X..",
    ".X.X...X.X..",
    ".X.X.X.X.X..",
    ".X.X...X.X..",
    ".X.XXXXX.X..",
    ".X.......X..",
    ".XXXXXXXXX..",
    ".X..X..X....",
    ".X..X..X....",
    "............",
};
static const Bitmap ic_chip = {ic_chip_rows, 12, 14};

static const char *const ic_iron_rows[] = {
    "....XXXX....",
    "....XXXX....",
    "....X..X....",
    "....X..X....",
    "....XXXX....",
    ".....XX.....",
    ".....XX.....",
    "....XXXX....",
    "....XXXX....",
    "...XXXXXX...",
    "....XXXX....",
    ".....XX.....",
    ".....XX.....",
    "............",
};
static const Bitmap ic_iron = {ic_iron_rows, 12, 14};

static const char *const ic_power_rows[] = {
    ".....XX.....",
    "....XXXX....",
    "....X..X....",
    "...X....X...",
    "..XX....XX..",
    ".XX......XX.",
    ".XX......XX.",
    ".XX......XX.",
    "..XX....XX..",
    "...X....X...",
    "....XXXX....",
    "............",
    "............",
    "............",
};
static const Bitmap ic_power = {ic_power_rows, 12, 14};

static const char *const ic_hourglass_rows[] = {
    ".XXXXXXXXXX.",
    "..XX....XX..",
    "...X....X...",
    "....X..X....",
    ".....XX.....",
    ".....XX.....",
    "....XXXX....",
    "...X....X...",
    "..XX....XX..",
    ".XXXXXXXXXX.",
    "............",
    "............",
    "............",
    "............",
};
static const Bitmap ic_hourglass = {ic_hourglass_rows, 12, 14};

static const char *const ic_warn_rows[] = {
    ".....XX.....",
    "....XXXX....",
    "....X..X....",
    "...X.XX.X...",
    "..XX.XX.XX..",
    "..X..XX..X..",
    ".XX..XX..XX.",
    ".X...XX...X.",
    ".XXXXXXXXXX.",
    "XX........XX",
    "............",
    "............",
    "............",
    "............",
};
static const Bitmap ic_warn = {ic_warn_rows, 12, 14};

static const char *const ic_flame_big_rows[] = {
    ".......X....",
    "......XX....",
    ".....XXX....",
    "....XXXXX...",
    "....XXXXXX..",
    "...XXXXXXX..",
    "...XXXXXXXX.",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "...XXXXXX...",
    "....XXXX....",
    ".....XX.....",
    "............",
};
static const Bitmap ic_flame_big = {ic_flame_big_rows, 12, 14};

static const char *const ic_flame_big2_rows[] = {
    "....X.......",
    "...XX.......",
    "...XXX.X....",
    "...XXXXX....",
    "...XXXXXX...",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "..XXXXXXXX..",
    "...XXXXXX...",
    "....XXXX....",
    ".....XX.....",
    "............",
};
static const Bitmap ic_flame_big2 = {ic_flame_big2_rows, 12, 14};

static const char *const ic_flame_small_rows[] = {
    "............",
    "............",
    "............",
    "............",
    "............",
    "............",
    "............",
    "..XXXXXXXX..",
    "....XXXX....",
    "....XXXX....",
    ".....XX.....",
    "............",
    "............",
    "............",
};
static const Bitmap ic_flame_small = {ic_flame_small_rows, 12, 14};

static const char *const ic_check_rows[] = {
    "............",
    "............",
    "..........XX",
    ".........XXX",
    "........XXXX",
    ".XX....XXX..",
    "..XXX.XXX...",
    "....XXXX....",
    ".....XX.....",
    ".....XX.....",
    "............",
    "............",
    "............",
    "............",
};
static const Bitmap ic_check = {ic_check_rows, 12, 14};

static const char *const ic_bolt_rows[] = {
    "....XXXX",
    "...XXXX.",
    "...XXX..",
    "..XXXX..",
    ".XXXX...",
    ".XXX....",
    "XXXXXXX.",
    "..XXXX..",
    "..XXX...",
    ".XX.....",
    "XX......",
};
static const Bitmap ic_bolt = {ic_bolt_rows, 8, 11};

static const char *const ic_flame_splash_rows[] = {
    ".......XX.........",
    "......XXXX........",
    ".....XXXXXX..X....",
    ".....XXXXXXXXX....",
    "....XXXXXXXXXX....",
    "....XXXXXXXXXX....",
    "...XXXXXXXXXXXX...",
    "...XXXXXXXXXXXX...",
    "..XXXXXXXXXXXXXX..",
    "..XXXXXXXXXXXXXX..",
    "..XXXXXXXXXXXXXX..",
    "...XXXXXXXXXXXX...",
    "....XXXXXXXXXX....",
    "....XXXXXXXXXX....",
    ".....XXXXXXXX.....",
    ".....XXXXXXXX.....",
    "......XXXXXX......",
    "......XXXXXX......",
    ".......XXXX.......",
    ".......XXXX.......",
    "........XX........",
    "........XX........",
};
static const Bitmap ic_flame_splash = {ic_flame_splash_rows, 18, 22};

static const char *const ic_back_rows[] = {
    "............",
    "............",
    "............",
    "....X.......",
    "...XX.......",
    "..XXX.......",
    ".XXXXXXXXXX.",
    ".XXXXXXXXXX.",
    "..XXX.......",
    "...XX.......",
    "....X.......",
    "............",
    "............",
    "............",
};
static const Bitmap ic_back = {ic_back_rows, 12, 14};

static const char *const ic_play_rows[] = {
    "............",
    "............",
    "...X........",
    "...XXX......",
    "...XXXXX....",
    "...XXXXXXX..",
    "...XXXXXXXX.",
    "...XXXXXXX..",
    "...XXXXX....",
    "...XXX......",
    "...X........",
    "............",
    "............",
    "............",
};
static const Bitmap ic_play = {ic_play_rows, 12, 14};

