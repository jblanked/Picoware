#pragma once

#include "lcd.h"
#include "../picoware_psram/picoware_psram_shared.h"
#include "../../font/font_mp.h"

#ifdef __cplusplus
extern "C"
{
#endif

// Display constants
#define DISPLAY_WIDTH 320
#define DISPLAY_HEIGHT 320
#define PALETTE_SIZE 256

    // Core display functions
    void picocalc_lcd_init(void);
    void lcd_deinit(void);
    void lcd_swap(void);

    // Framebuffer drawing functions
    void lcd_draw_pixel(uint16_t x, uint16_t y, uint16_t color);
    void lcd_fill(uint16_t color);
    void picocalc_lcd_blit(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *buffer);
    void lcd_blit_16bit(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint16_t *buffer);
    void lcd_blit_mask(int16_t dst_x, int16_t dst_y, uint16_t dst_w, uint16_t dst_h,
                       uint16_t src_w, uint16_t src_h, const uint8_t *buffer, const uint8_t *mask);

    // Shape drawing functions
    void lcd_draw_line(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color);
    void lcd_draw_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
    void lcd_fill_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
    void lcd_draw_circle(uint16_t center_x, uint16_t center_y, uint16_t radius, uint16_t color);
    void lcd_fill_circle(uint16_t center_x, uint16_t center_y, uint16_t radius, uint16_t color);
    void lcd_fill_triangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t x3, uint16_t y3, uint16_t color);
    void lcd_fill_triangle_alpha(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t x3, uint16_t y3, uint16_t color, uint8_t alpha);
    void lcd_fill_round_rectangle(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t radius, uint16_t color);
    void lcd_draw_triangle(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t x3, uint16_t y3, uint16_t color);

    // Polygon drawing functions
    void lcd_polygon(uint16_t x[], uint16_t y[], int count, uint16_t color);
    void lcd_fill_polygon(uint16_t x[], uint16_t y[], int count, uint16_t color);
    void lcd_fill_polygon_alpha(uint16_t x[], uint16_t y[], int count,
                                uint16_t color, uint8_t alpha);

    // Text rendering functions
    void lcd_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, FontSize size);
    void lcd_draw_text(uint16_t x, uint16_t y, const char *text, uint16_t color, FontSize size);

    void lcd_set_mode(uint8_t mode);
    uint8_t lcd_get_mode(void);

    // reads from a PSRAM address and writes to the LCD
    void lcd_psram(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint32_t addr);

    // reads one row of 16-bit pixels from a PSRAM address into a caller-provided buffer
    // returns true on success, false if PSRAM is not initialized
    bool lcd_psram_read_row(uint32_t addr, uint16_t row, uint16_t width, uint16_t *dst);

    // reads one row of the display framebuffer (RGB332, 1 byte/pixel) into dst
    // returns true on success
    bool lcd_read_row(uint16_t row, uint8_t *dst);

    // External PSRAM instance access
    extern psram_qspi_inst_t *picoware_get_psram_instance(void);

    // Inline helper to write pixel to PSRAM framebuffer
    void picoware_write_pixel_fb(psram_qspi_inst_t *psram, int x, int y, uint8_t color_index);

    // Batch write 16-bit RGB565 buffer to framebuffer (for LVGL) - converts to RGB332
    void picoware_write_buffer_fb_16(psram_qspi_inst_t *psram, int x, int y, int width, int height, const uint16_t *buffer);

    void picoware_lcd_swap_region(uint16_t x, uint16_t y, uint16_t width, uint16_t height);

#if defined(PICOCALC) && !defined(PICOCALC_ESP32_P4) && !defined(DESKTOP)
    bool lcd_set_texture_pixel_pairs(bool enabled);
#endif
    void lcd_textured_triangle(float x1, float y1, float u1, float v1,
                               float x2, float y2, float u2, float v2,
                               float x3, float y3, float u3, float v3,
                               const uint16_t *texture, uint16_t texture_width, uint16_t texture_height, uint16_t tint);
#ifdef __cplusplus
}
#endif