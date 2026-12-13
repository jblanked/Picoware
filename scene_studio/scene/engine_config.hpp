#pragma once
#include <cstdlib>
#include <cstring>
#define ENGINE_MAX_TRIANGLES_PER_SPRITE 2048
#define ENGINE_STORAGE_INCLUDE "asset_storage.hpp"
#define ENGINE_STORAGE_SIZE assetStorageSize
#define ENGINE_STORAGE_READ assetStorageRead
#define ENGINE_LCD_TEXTURED_TRIANGLE lcd::texturedTriangle
#define ENGINE_MEM_INCLUDE <new>
#define ENGINE_MEM_NEW new
#define ENGINE_MEM_DELETE delete
#define ENGINE_MEM_MALLOC malloc
#define ENGINE_MEM_FREE free
#define ENGINE_LOG_INFO(...)
#define ENGINE_FONT_INCLUDE <cstdint>
#define ENGINE_FONT_SIZE int
#define ENGINE_FONT_DEFAULT 10
#define ENGINE_LCD_INCLUDE "display.hpp"
#define ENGINE_LCD_WIDTH 320
#define ENGINE_LCD_HEIGHT 320
#define ENGINE_LCD_CLEAR lcd::clear
#define ENGINE_LCD_CIRCLE(...) lcd::circle(false, __VA_ARGS__)
#define ENGINE_LCD_FILL_CIRCLE(...) lcd::circle(true, __VA_ARGS__)
#define ENGINE_LCD_RECTANGLE(...) lcd::rect(false, __VA_ARGS__)
#define ENGINE_LCD_FILL_RECTANGLE(...) lcd::rect(true, __VA_ARGS__)
#define ENGINE_LCD_LINE lcd::line
#define ENGINE_LCD_PIXEL lcd::pixel
#define ENGINE_LCD_TEXT lcd::text
#define ENGINE_LCD_POLYGON(...) lcd::polygon(false, __VA_ARGS__)
#define ENGINE_LCD_FILL_POLYGON(...) lcd::polygon(true, __VA_ARGS__)
#define ENGINE_LCD_TRIANGLE(...) lcd::triangle(false, __VA_ARGS__)
#define ENGINE_LCD_FILL_TRIANGLE(...) lcd::triangle(true, __VA_ARGS__)
#define ENGINE_LCD_BLIT lcd::blit
#define ENGINE_LCD_BLIT_16BIT lcd::blit

#define ENGINE_LCD_BLIT_MASK lcd::masked
#define ENGINE_LCD_FILL_POLYGON_ALPHA lcd::polygonAlpha
