#include "lib.h"
#include "../lcd/lcd_config.h"
#include "../font/font_mp.h"

#ifdef LCD_INCLUDE
#include LCD_INCLUDE
#endif

#include "../input/input_config.h"
#include "../input/input.h"
#include INPUT_MP_INCLUDE

#if defined(DESKTOP)
#define C_DELAY_INCLUDE "py/mphal.h"
#define C_DELAY_MS(ms) mp_hal_delay_ms(ms)
#elif defined(ESP_PLATFORM)
#define C_DELAY_INCLUDE "freertos/FreeRTOS.h"
#define C_DELAY_MS(ms) vTaskDelay(pdMS_TO_TICKS(ms))
#else
#define C_DELAY_INCLUDE "py/runtime.h"
#define C_DELAY_MS(ms) sleep_ms(ms)
#endif

#include C_DELAY_INCLUDE

void c_mp_lcd_char(uint16_t x, uint16_t y, char c, uint16_t color)
{
    LCD_MP_CHAR(x, y, c, color, FONT_DEFAULT);
}

void c_mp_lcd_circle(uint16_t x, uint16_t y, uint16_t radius, uint16_t color)
{
    LCD_MP_CIRCLE(x, y, radius, color);
}

void c_mp_lcd_fill(uint16_t color)
{
    LCD_MP_CLEAR(color);
}

void c_mp_lcd_fill_circle(uint16_t x, uint16_t y, uint16_t radius, uint16_t color)
{
    LCD_MP_FILL_CIRCLE(x, y, radius, color);
}

void c_mp_lcd_fill_rectangle(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    LCD_MP_FILL_RECTANGLE(x, y, width, height, color);
}

void c_mp_lcd_fill_round_rectangle(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t radius, uint16_t color)
{
    LCD_MP_FILL_ROUND_RECTANGLE(x, y, width, height, radius, color);
}

void c_mp_lcd_fill_triangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color)
{
    LCD_MP_FILL_TRIANGLE(x0, y0, x1, y1, x2, y2, color);
}

void c_mp_lcd_fill_triangle_alpha(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color, uint8_t alpha)
{
    LCD_MP_FILL_TRIANGLE_ALPHA(x0, y0, x1, y1, x2, y2, color, alpha);
}

void c_mp_lcd_blit(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *buffer)
{
    LCD_MP_BLIT(x, y, width, height, buffer);
}

void c_mp_lcd_blit_16bit(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint16_t *buffer)
{
    LCD_MP_BLIT_16BIT(x, y, width, height, buffer);
}

void c_mp_lcd_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    LCD_MP_LINE(x0, y0, x1, y1, color);
}

void c_mp_lcd_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    LCD_MP_PIXEL(x, y, color);
}

void c_mp_lcd_rectangle(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    LCD_MP_RECTANGLE(x, y, width, height, color);
}

void c_mp_lcd_swap(void)
{
    LCD_MP_SWAP();
}

void c_mp_lcd_text(uint16_t x, uint16_t y, const char *text, uint16_t color)
{
    LCD_MP_TEXT(x, y, text, color, FONT_DEFAULT);
}

void c_mp_lcd_triangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color)
{
    LCD_MP_TRIANGLE(x0, y0, x1, y1, x2, y2, color);
}

int c_mp_input_get_button(void)
{
    const int key_char = INPUT_MP_READ();
    return input_char_to_button(key_char);
}

char c_mp_input_get_char(int *was_capatilized)
{
    const int key_char = INPUT_MP_READ();
    if (was_capatilized)
        *was_capatilized = key_char >= 65 && key_char <= 90;
    return key_char;
}

void c_mp_get_input(int *was_capatilized, int *button, char *character)
{
    const int key_char = INPUT_MP_READ();
    if (was_capatilized)
        *was_capatilized = key_char >= 65 && key_char <= 90;
    if (character)
        *character = key_char;
    if (button)
        *button = input_char_to_button(key_char);
}

void c_mp_delay_ms(int milliseconds)
{
    C_DELAY_MS(milliseconds);
}
