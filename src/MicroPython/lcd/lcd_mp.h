/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/
#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#include "py/runtime.h"
#include "py/obj.h"
#include "py/objarray.h"
#include "py/mphal.h"
#include "lcd_config.h"

    typedef struct
    {
        mp_obj_base_t base;
        bool initialized;
        uint16_t width;
        uint16_t height;
        float scale_x;
        float scale_y;
        bool scale_set;
        bool scale_position;
        uint16_t _foreground;
        uint16_t _background;
        bool _use_lvgl;
    } lcd_mp_obj_t;

    extern const mp_obj_type_t lcd_mp_type;

    void lcd_mp_set_usb_video_callback(bool (*cb)(void));                                         // Register USB video stream callback, NULL to disable
    void lcd_mp_set_scale(lcd_mp_obj_t *self, float scale_x, float scale_y, bool scale_position); // set the scale for the LCD object

    void lcd_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);                    // print function for the LCD object
    mp_obj_t lcd_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args); // constructor for the LCD object
    mp_obj_t lcd_mp_del(mp_obj_t self_in);                                                                 // destructor for the LCD object
    void lcd_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination);                             // attribute handler for the LCD object (e.g., to access properties like width and height

    mp_obj_t lcd_mp_bmp(size_t n_args, const mp_obj_t *args);                             // draw a bitmap on the LCD
    mp_obj_t lcd_mp_char(size_t n_args, const mp_obj_t *args);                            // draw a character on the LCD
    mp_obj_t lcd_mp_char_vector(size_t n_args, const mp_obj_t *args);                     // draw a character using vector position on the LCD
    mp_obj_t lcd_mp_circle(size_t n_args, const mp_obj_t *args);                          // draw a circle on the LCD
    mp_obj_t lcd_mp_circle_vector(size_t n_args, const mp_obj_t *args);                   // draw a circle using vector position on the LCD
    mp_obj_t lcd_mp_clear(mp_obj_t self_in, mp_obj_t color);                              // clear the LCD framebuffer
    mp_obj_t lcd_mp_clear_vector(size_t n_args, const mp_obj_t *args, mp_map_t *kw_args); // fill a rectangular area using vector position, size and color
    mp_obj_t lcd_mp_deinit(mp_obj_t self_in);                                             // deinitialize the LCD object
    mp_obj_t lcd_mp_erase(mp_obj_t self_in);                                              // erase the display by filling with background color
    mp_obj_t lcd_mp_fill_circle(size_t n_args, const mp_obj_t *args);                     // fill a circle on the LCD
    mp_obj_t lcd_mp_fill_circle_vector(size_t n_args, const mp_obj_t *args);              // fill a circle using vector position on the LCD
    mp_obj_t lcd_mp_fill_screen(size_t n_args, const mp_obj_t *args);                     // fill the entire screen with a color
    mp_obj_t lcd_mp_fill_polygon(size_t n_args, const mp_obj_t *args);                    // fill a polygon on the LCD
    mp_obj_t lcd_mp_fill_polygon_vector(size_t n_args, const mp_obj_t *args);             // fill a polygon using a list of Vectors
    mp_obj_t lcd_mp_fill_polygon_alpha(size_t n_args, const mp_obj_t *args);              // fill a polygon with alpha blending
    mp_obj_t lcd_mp_fill_polygon_alpha_vector(size_t n_args, const mp_obj_t *args);       // fill a polygon with alpha blending using Vectors
    mp_obj_t lcd_mp_fill_rectangle(size_t n_args, const mp_obj_t *args);                  // fill a rectangle on the LCD
    mp_obj_t lcd_mp_fill_rectangle_vector(size_t n_args, const mp_obj_t *args);           // fill a rectangle using vector position and size
    mp_obj_t lcd_mp_fill_round_rectangle(size_t n_args, const mp_obj_t *args);            // fill a rounded rectangle on the LCD
    mp_obj_t lcd_mp_fill_round_rectangle_vector(size_t n_args, const mp_obj_t *args);     // fill a rounded rectangle using vector position and size
    mp_obj_t lcd_mp_fill_triangle(size_t n_args, const mp_obj_t *args);                   // fill a triangle
    mp_obj_t lcd_mp_fill_triangle_vector(size_t n_args, const mp_obj_t *args);            // fill a triangle using Vectors
    mp_obj_t lcd_mp_fill_triangle_alpha(size_t n_args, const mp_obj_t *args);             // fill a triangle with alpha blending
    mp_obj_t lcd_mp_fill_triangle_alpha_vector(size_t n_args, const mp_obj_t *args);      // fill a triangle with alpha blending using Vectors
    mp_obj_t lcd_mp_get_mode(mp_obj_t self_in);                                           // get the current LCD mode (PSRAM or HEAP)
    mp_obj_t lcd_mp_image_bytearray(size_t n_args, const mp_obj_t *args);                 // draw an image from a bytearray on the LCD
    mp_obj_t lcd_mp_image_bytearray_vector(size_t n_args, const mp_obj_t *args);          // draw an image from byte data using vector position and size
    mp_obj_t lcd_mp_image_bmp_vector(size_t n_args, const mp_obj_t *args);                // draw a BMP image using vector position and file path
    mp_obj_t lcd_mp_line(size_t n_args, const mp_obj_t *args);                            // draw a line on the LCD
    mp_obj_t lcd_mp_line_vector(size_t n_args, const mp_obj_t *args);                     // draw a line using vector position and size
    mp_obj_t lcd_mp_line_custom_vector(size_t n_args, const mp_obj_t *args);              // draw a line between two Vectors
    mp_obj_t lcd_mp_pixel(size_t n_args, const mp_obj_t *args);                           // draw a pixel on the LCD
    mp_obj_t lcd_mp_pixel_vector(size_t n_args, const mp_obj_t *args);                    // draw a pixel using vector position on the LCD
    mp_obj_t lcd_mp_polygon(size_t n_args, const mp_obj_t *args);                         // draw a polygon on the LCD
    mp_obj_t lcd_mp_polygon_vector(size_t n_args, const mp_obj_t *args);                  // draw a polygon using a list of Vectors
    mp_obj_t lcd_mp_psram(size_t n_args, const mp_obj_t *args);                           // draw a buffer from PSRAM
    mp_obj_t lcd_mp_psram_vector(size_t n_args, const mp_obj_t *args);                    // draw a buffer from PSRAM using vector position and size
    mp_obj_t lcd_mp_rect_vector(size_t n_args, const mp_obj_t *args);                     // draw a rectangle outline using vector position and size
    mp_obj_t lcd_mp_rectangle(size_t n_args, const mp_obj_t *args);                       // draw a rectangle on the LCD
    mp_obj_t lcd_mp_scale(size_t n_args, const mp_obj_t *args);                           // get a scaled value based on parameters
    mp_obj_t lcd_mp_scale_vector(size_t n_args, const mp_obj_t *args);                    // get a scaled Vector value based on parameters
    mp_obj_t lcd_mp_scale_x(size_t n_args, const mp_obj_t *args);                         // get a scaled X value based on parameters
    mp_obj_t lcd_mp_scale_y(size_t n_args, const mp_obj_t *args);                         // get a scaled Y value based on parameters
    mp_obj_t lcd_mp_screenshot(mp_obj_t self_in, mp_obj_t file_path);                     // take a screenshot of the LCD and save it to a file
    mp_obj_t lcd_mp_set_foreground(mp_obj_t self_in, mp_obj_t color);                     // set the foreground color of the LCD
    mp_obj_t lcd_mp_set_background(mp_obj_t self_in, mp_obj_t color);                     // set the background color of the LCD
    mp_obj_t lcd_mp_set_brightness(mp_obj_t self_in, mp_obj_t brightness);                // set the LCD backlight brightness
    mp_obj_t lcd_mp_set_rgb_led(size_t n_args, const mp_obj_t *args);                     // set the RGB LED color (Flipper Zero, LP5562)
    mp_obj_t lcd_mp_set_mode(mp_obj_t self_in, mp_obj_t mode);                            // set the LCD mode (PSRAM or HEAP)
    mp_obj_t lcd_mp_set_scaling(size_t n_args, const mp_obj_t *args);                     // set the LCD scaling parameters
    mp_obj_t lcd_mp_set_use_lvgl(mp_obj_t self_in, mp_obj_t state);                       // set whether to use LVGL mode for drawing
    mp_obj_t lcd_mp_swap(mp_obj_t self_in);                                               // swap function to update the display with the current framebuffer contents
    mp_obj_t lcd_mp_text(size_t n_args, const mp_obj_t *args);                            // draw text on the LCD
    mp_obj_t lcd_mp_text_vector(size_t n_args, const mp_obj_t *args);                     // draw text using vector position on the LCD
    mp_obj_t lcd_mp_triangle(size_t n_args, const mp_obj_t *args);                        // draw a triangle on the LCD
    mp_obj_t lcd_mp_triangle_vector(size_t n_args, const mp_obj_t *args);                 // draw a triangle using Vectors

#ifdef __cplusplus
}
#endif