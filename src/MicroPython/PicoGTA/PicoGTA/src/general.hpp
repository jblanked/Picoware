#pragma once
#include "config.hpp"
#include ENGINE_LCD_INCLUDE

#if defined(ENGINE_USE_PSRAM) && defined(ENGINE_SPRITE3D_PSRAM_DEFAULT) && ENGINE_SPRITE3D_PSRAM_DEFAULT != 0
#define PICO_GTA_HAS_PSRAM 1
#endif

#ifndef ASSETS_FOLDER
#define ASSETS_FOLDER "assets/"
#endif

#define SPEED_SCALE(s) ((s) * (3600.0f / TICKS_PER_DAY))

#ifndef PLAYER_SPEED_HORIZONTAL
#define PLAYER_SPEED_HORIZONTAL SPEED_SCALE(0.1f)
#endif

#ifndef PLAYER_SPEED_VERTICAL
#define PLAYER_SPEED_VERTICAL SPEED_SCALE(1.0f)
#endif

#ifndef FIELD_OF_VIEW
#define FIELD_OF_VIEW 30 // see up to 30 around us
#define FIELD_OF_VIEW_SQUARED 900
#endif

#ifndef TICKS_PER_DAY
#define TICKS_PER_DAY 3600 // 60 seconds at 60fps
#endif

typedef enum
{
    PICO_GTA_TIME_DAY = 0,
    PICO_GTA_TIME_NIGHT = 1,
} PicoGTATimeOfDay;

// Blend two RGB565 colors; t = 0 keeps a, t = 1 keeps b.
static inline uint16_t PicoGTABlendRGB565(uint16_t a, uint16_t b, float t)
{
    if (t <= 0.0f)
        return a;
    if (t >= 1.0f)
        return b;
    const int r = (int)((a >> 11) & 0x1F) + (int)((((b >> 11) & 0x1F) - ((a >> 11) & 0x1F)) * t);
    const int g = (int)((a >> 5) & 0x3F) + (int)((((b >> 5) & 0x3F) - ((a >> 5) & 0x3F)) * t);
    const int blue = (int)(a & 0x1F) + (int)((b & 0x1F) - (a & 0x1F)) * t;
    return (uint16_t)((r << 11) | (g << 5) | blue);
}