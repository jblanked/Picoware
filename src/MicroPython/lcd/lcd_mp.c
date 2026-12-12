#include "lcd_mp.h"
#include "py/mperrno.h"
#include "../vector/vector_mp.h"
#include "../log/log_mp.h"
#include "../engine/memory.h"

bool mp_engine_gc_ready = false;

#ifndef PRINT
#define PRINT(...) LOG_MESSAGE(__VA_ARGS__)
#endif

#ifdef LCD_INCLUDE
#include LCD_INCLUDE
#endif

#if defined(PICOCALC_ESP32_P4)
#include "../PicoCalc/sd/storage.h"
#elif defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(POOM)
#include "../sd/storage.h"
#elif defined(FLIPPER_ZERO)
#include "../Flipper/sd/storage.h"
#endif

bool (*_lcd_usb_video_cb)(void) = NULL; // USB video streaming callback, set by usb_video module

void lcd_mp_set_usb_video_callback(bool (*cb)(void))
{
    _lcd_usb_video_cb = cb;
}

const mp_obj_type_t lcd_mp_type;

static uint16_t lcd_scale_x(lcd_mp_obj_t *self, uint16_t v)
{
    return self->scale_set ? (uint16_t)(v * self->scale_x) : v;
}
static uint16_t lcd_scale_y(lcd_mp_obj_t *self, uint16_t v)
{
    return self->scale_set ? (uint16_t)(v * self->scale_y) : v;
}
static inline int lcd_obj_to_int(mp_obj_t arg)
{
    if (mp_obj_is_exact_type(arg, &mp_type_bool))
    {
        return mp_obj_is_true(arg) ? 1 : 0;
    }
    else if (mp_obj_is_int(arg))
    {
        return mp_obj_get_int(arg);
    }
    else if (mp_obj_is_float(arg))
    {
        return (int)mp_obj_get_float(arg); // truncates toward zero
    }
    LOG_MESSAGE("lcd_obj_to_int: expected int, float, or bool but got %s", mp_obj_get_type_str(arg));
    return 0;
}

// Resolve an optional color argument, falling back to the foreground color when unset or None
static inline uint16_t lcd_color_arg(lcd_mp_obj_t *self, mp_obj_t color)
{
    if (color == MP_OBJ_NULL)
    {
        return self->_foreground;
    }
    return lcd_obj_to_int(color);
}

// Read a Vector argument, raising a TypeError when it is not a Vector
static inline vector_mp_obj_t *lcd_vector_arg(mp_obj_t arg)
{
    vector_mp_obj_t *vector = vector_mp_get(arg);
    if (!vector)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector"));
    }
    return vector;
}

// Convert a sequence of Vector objects into the tuple of (x, y) tuples the raw polygon primitives expect
static mp_obj_t lcd_points_tuple(mp_obj_t points)
{
    size_t num_items;
    mp_obj_t *items;

    if (mp_obj_is_type(points, &mp_type_list))
    {
        mp_obj_list_t *list = MP_OBJ_TO_PTR(points);
        num_items = list->len;
        items = list->items;
    }
    else if (mp_obj_is_type(points, &mp_type_tuple))
    {
        mp_obj_tuple_t *tuple = MP_OBJ_TO_PTR(points);
        num_items = tuple->len;
        items = tuple->items;
    }
    else
    {
        mp_raise_ValueError(MP_ERROR_TEXT("points must be a list or tuple of Vectors"));
    }

    mp_obj_t *pairs = m_new(mp_obj_t, num_items + 1);
    for (size_t i = 0; i < num_items; i++)
    {
        vector_mp_obj_t *point = vector_mp_get(items[i]);
        if (!point)
        {
            m_del(mp_obj_t, pairs, num_items + 1);
            mp_raise_TypeError(MP_ERROR_TEXT("each point must be a Vector"));
        }
        mp_obj_t xy[2] = {mp_obj_new_int((mp_int_t)point->x), mp_obj_new_int((mp_int_t)point->y)};
        pairs[i] = mp_obj_new_tuple(2, xy);
    }

    mp_obj_t result = mp_obj_new_tuple(num_items, pairs);
    m_del(mp_obj_t, pairs, num_items + 1);
    return result;
}

#if defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(PICOCALC_ESP32_P4) || defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(FLIPPER_ZERO) || defined(POOM)
static inline uint16_t lcd_u16_le(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t lcd_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool lcd_storage_read_exact(void *handle, void *buffer, size_t size)
{
    return storage_file_read_file_chunk(handle, buffer, size) == size;
}

static bool lcd_storage_skip(void *handle, size_t size)
{
    uint8_t discard[32];
    while (size > 0)
    {
        size_t chunk = size > sizeof(discard) ? sizeof(discard) : size;
        if (storage_file_read_file_chunk(handle, discard, chunk) != chunk)
        {
            return false;
        }
        size -= chunk;
    }
    return true;
}

static void lcd_bmp_cleanup(void *file, uint8_t *src_row, size_t src_row_len, uint8_t *batch_buf, size_t batch_buf_len)
{
    if (batch_buf)
    {
        m_del(uint8_t, batch_buf, batch_buf_len);
        batch_buf = NULL;
    }
    if (src_row)
    {
        m_del(uint8_t, src_row, src_row_len);
        src_row = NULL;
    }
    if (file)
    {
        storage_file_close(file);
    }
}
#endif

void lcd_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_print_str(print, "LCD(");
    if (self->initialized)
    {
        mp_print_str(print, "width=");
        mp_obj_print_helper(print, mp_obj_new_int(self->width), PRINT_REPR);
        mp_print_str(print, ", height=");
        mp_obj_print_helper(print, mp_obj_new_int(self->height), PRINT_REPR);
    }
    else
    {
        mp_print_str(print, "uninitialized");
    }
    mp_print_str(print, ")");
}

mp_obj_t lcd_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // Arguments: (scale_x, scale_y, scale_position, lcd_mode)
    if (n_args > 4)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("LCD constructor takes at most 4 arguments: scale_x, scale_y, scale_position, and lcd_mode"));
    }
    mp_engine_gc_ready = true;
    lcd_mp_obj_t *self = mp_obj_malloc_with_finaliser(lcd_mp_obj_t, &lcd_mp_type);
    self->base.type = &lcd_mp_type;
    self->width = LCD_MP_WIDTH;
    self->height = LCD_MP_HEIGHT;
    self->scale_x = n_args >= 1 ? mp_obj_get_float(args[0]) : 1.0f;
    self->scale_y = n_args >= 2 ? mp_obj_get_float(args[1]) : 1.0f;
    self->scale_set = self->scale_x != 1.0f || self->scale_y != 1.0f;
    self->scale_position = n_args >= 3 ? mp_obj_is_true(args[2]) : false;
    self->_foreground = 0xFFFF;
    self->_background = 0x0000;
    self->_use_lvgl = false;
    LCD_MP_INIT();
#ifdef LCD_MP_SET_MODE
    if (n_args == 4)
    {
        LCD_MP_SET_MODE((uint8_t)mp_obj_get_int(args[3]));
    }
#endif
    self->initialized = true;
    return MP_OBJ_FROM_PTR(self);
}

mp_obj_t lcd_mp_del(mp_obj_t self_in)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self && self->initialized)
    {
#ifdef LCD_MP_DEINIT
        LCD_MP_DEINIT();
#endif
        self->initialized = false;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_mp_del_obj, lcd_mp_del);

void lcd_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (destination[0] == MP_OBJ_NULL)
    {
        // load attribute
        if (attribute == MP_QSTR_width)
        {
            destination[0] = mp_obj_new_int(self->width);
        }
        else if (attribute == MP_QSTR_height)
        {
            destination[0] = mp_obj_new_int(self->height);
        }
        else if (attribute == MP_QSTR_scale_set)
        {
            destination[0] = mp_obj_new_bool(self->scale_set);
        }
        else if (attribute == MP_QSTR_scale_position)
        {
            destination[0] = mp_obj_new_bool(self->scale_position);
        }
        else if (attribute == MP_QSTR_mode)
        {
#ifdef LCD_GET_MODE
            destination[0] = mp_obj_new_int(LCD_GET_MODE());
#else
            destination[0] = mp_obj_new_int(0); // PSRAM
#endif
        }
        else if (attribute == MP_QSTR__foreground || attribute == MP_QSTR_foreground)
        {
            destination[0] = mp_obj_new_int(self->_foreground);
        }
        else if (attribute == MP_QSTR__background || attribute == MP_QSTR_background)
        {
            destination[0] = mp_obj_new_int(self->_background);
        }
        else if (attribute == MP_QSTR__use_lvgl || attribute == MP_QSTR_use_lvgl)
        {
            destination[0] = mp_obj_new_bool(self->_use_lvgl);
        }
        else if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&lcd_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL; // indicate attribute not found
        }
    }
    else if (destination[1] != MP_OBJ_NULL)
    {
        if (attribute == MP_QSTR_scale_position)
        {
            self->scale_position = mp_obj_is_true(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR__foreground || attribute == MP_QSTR_foreground)
        {
            self->_foreground = lcd_obj_to_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR__background || attribute == MP_QSTR_background)
        {
            self->_background = lcd_obj_to_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR__use_lvgl || attribute == MP_QSTR_use_lvgl)
        {
            self->_use_lvgl = mp_obj_is_true(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
    }
}

mp_obj_t lcd_mp_bmp(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, file_path
    if (n_args != 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("bmp requires 4 arguments: self, x, y, file_path"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    const char *file_path = mp_obj_str_get_str(args[3]);

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }

#if defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(PICOCALC_ESP32_P4) || defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(FLIPPER_ZERO) || defined(POOM)
    void *file = storage_file_open(file_path);
    if (!file)
    {
        mp_raise_OSError(MP_ENOENT);
    }

    uint8_t file_hdr[14];
    uint8_t dib_size_raw[4];
    uint8_t dib_info[36];

    uint8_t *src_row = NULL;
    uint8_t *batch_buf = NULL;
    size_t src_row_len = 0;
    size_t batch_buf_len = 0;

    if (!lcd_storage_read_exact(file, file_hdr, sizeof(file_hdr)))
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_OSError(MP_EIO);
    }
    if (file_hdr[0] != 'B' || file_hdr[1] != 'M')
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_ValueError(MP_ERROR_TEXT("invalid or unsupported BMP file"));
    }

    uint32_t data_offset = lcd_u32_le(&file_hdr[10]);

    if (!lcd_storage_read_exact(file, dib_size_raw, sizeof(dib_size_raw)))
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_OSError(MP_EIO);
    }

    uint32_t dib_size = lcd_u32_le(dib_size_raw);
    if (dib_size < 40)
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_ValueError(MP_ERROR_TEXT("invalid or unsupported BMP file"));
    }

    if (!lcd_storage_read_exact(file, dib_info, sizeof(dib_info)))
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_OSError(MP_EIO);
    }

    int32_t bmp_w = (int32_t)lcd_u32_le(&dib_info[0]);
    int32_t bmp_h = (int32_t)lcd_u32_le(&dib_info[4]);
    uint16_t planes = lcd_u16_le(&dib_info[8]);
    uint16_t bits_per_pixel = lcd_u16_le(&dib_info[10]);
    uint32_t compression = lcd_u32_le(&dib_info[12]);

    if (bmp_w <= 0 || bmp_h == 0 || planes != 1 || bits_per_pixel != 24 || compression != 0)
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_ValueError(MP_ERROR_TEXT("invalid or unsupported BMP file"));
    }

    if (dib_size > 40 && !lcd_storage_skip(file, dib_size - 40))
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_OSError(MP_EIO);
    }

    uint32_t header_end = 14U + dib_size;
    if (data_offset < header_end)
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_ValueError(MP_ERROR_TEXT("invalid or unsupported BMP file"));
    }
    if (data_offset > header_end && !lcd_storage_skip(file, data_offset - header_end))
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        mp_raise_OSError(MP_EIO);
    }

    int32_t abs_h = bmp_h < 0 ? -bmp_h : bmp_h;
    bool bottom_up = bmp_h > 0;

    uint32_t row_bytes = (uint32_t)bmp_w * 3U;
    uint32_t padded_row = (row_bytes + 3U) & ~3U;

    int32_t dst_x0 = (int32_t)x;
    int32_t src_x0 = 0;
    int32_t draw_w = bmp_w;
    if (dst_x0 < 0)
    {
        src_x0 = -dst_x0;
        draw_w -= src_x0;
        dst_x0 = 0;
    }
    if (dst_x0 + draw_w > (int32_t)self->width)
    {
        draw_w = (int32_t)self->width - dst_x0;
    }

    int32_t dst_y0 = (int32_t)y;
    if (dst_y0 < 0)
    {
        dst_y0 = 0;
    }
    int32_t dst_y1 = (int32_t)y + abs_h;
    if (dst_y1 > (int32_t)self->height)
    {
        dst_y1 = (int32_t)self->height;
    }
    int32_t draw_h = dst_y1 - dst_y0;

    if (draw_w <= 0 || draw_h <= 0)
    {
        lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
        return mp_const_none;
    }

    int32_t src_y0 = dst_y0 - (int32_t)y;
    int32_t src_y1 = src_y0 + draw_h;

    src_row_len = (size_t)padded_row;
    src_row = m_new(uint8_t, src_row_len);

    const int32_t batch_rows = 16;
    batch_buf_len = (size_t)draw_w * (size_t)batch_rows;
    batch_buf = m_new(uint8_t, batch_buf_len);

    int32_t batch_count = 0;
    int32_t batch_start_y = 0;
    int32_t batch_end_y = 0;

    for (int32_t file_row = 0; file_row < abs_h; file_row++)
    {
        if (!lcd_storage_read_exact(file, src_row, padded_row))
        {
            lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
            mp_raise_OSError(MP_EIO);
        }

        int32_t src_y = bottom_up ? (abs_h - 1 - file_row) : file_row;
        if (src_y < src_y0 || src_y >= src_y1)
        {
            continue;
        }

        int32_t dst_y = (int32_t)y + src_y;
        uint8_t *dst_row = NULL;
        if (bottom_up)
        {
            dst_row = batch_buf + (size_t)(batch_rows - 1 - batch_count) * (size_t)draw_w;
        }
        else
        {
            dst_row = batch_buf + (size_t)batch_count * (size_t)draw_w;
        }

        for (int32_t dx = 0; dx < draw_w; dx++)
        {
            uint32_t src_idx = (uint32_t)(src_x0 + dx) * 3U;
            uint8_t b = src_row[src_idx + 0U];
            uint8_t g = src_row[src_idx + 1U];
            uint8_t r = src_row[src_idx + 2U];
            dst_row[dx] = (uint8_t)((r & 0xE0U) | ((g >> 3) & 0x1CU) | (b >> 6));
        }

        if (batch_count == 0)
        {
            batch_start_y = dst_y;
            batch_end_y = dst_y;
        }
        else
        {
            batch_end_y = dst_y;
        }
        batch_count++;

        if (batch_count == batch_rows)
        {
            if (bottom_up)
            {
                LCD_MP_BLIT((uint16_t)dst_x0, (uint16_t)batch_end_y, (uint16_t)draw_w, (uint16_t)batch_count, batch_buf);
            }
            else
            {
                LCD_MP_BLIT((uint16_t)dst_x0, (uint16_t)batch_start_y, (uint16_t)draw_w, (uint16_t)batch_count, batch_buf);
            }
            batch_count = 0;
        }
    }

    if (batch_count > 0)
    {
        if (bottom_up)
        {
            uint8_t *tail = batch_buf + (size_t)(batch_rows - batch_count) * (size_t)draw_w;
            LCD_MP_BLIT((uint16_t)dst_x0, (uint16_t)batch_end_y, (uint16_t)draw_w, (uint16_t)batch_count, tail);
        }
        else
        {
            LCD_MP_BLIT((uint16_t)dst_x0, (uint16_t)batch_start_y, (uint16_t)draw_w, (uint16_t)batch_count, batch_buf);
        }
    }

    lcd_bmp_cleanup(file, src_row, src_row_len, batch_buf, batch_buf_len);
#else
    (void)x;
    (void)y;
    (void)file_path;
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_bmp_obj, 4, 4, lcd_mp_bmp);

mp_obj_t lcd_mp_image_bmp_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), file_path (str)
    if (n_args != 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("image_bmp_vector requires 3 arguments: self, position_vector, file_path"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    const char *file_path = mp_obj_str_get_str(args[2]);

#if defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(PICOCALC_ESP32_P4) || defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(FLIPPER_ZERO) || defined(POOM)
    // Report a missing file instead of raising, matching the previous Python behavior
    void *probe = storage_file_open(file_path);
    if (!probe)
    {
        LOG_MESSAGE("Error loading BMP: %s", file_path);
        return mp_const_none;
    }
    storage_file_close(probe);
#endif

    mp_obj_t bmp_args[4] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y), args[2]};
    return lcd_mp_bmp(4, bmp_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_image_bmp_vector_obj, 3, 3, lcd_mp_image_bmp_vector);

mp_obj_t lcd_mp_char(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, char, color, font_size (optional)
    if (n_args < 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("char requires at least 5 arguments: self, x, y, char, color, [font_size]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);

    const char *str = mp_obj_str_get_str(args[3]);
    if (strlen(str) != 1)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("char requires a single character string"));
    }
    char c = str[0];

    uint16_t color = mp_obj_get_int(args[4]);
    uint8_t font_size = FONT_DEFAULT;
    if (n_args == 6)
    {
        font_size = mp_obj_get_int(args[5]);
    }

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }

    LCD_MP_CHAR(x, y, c, color, font_size);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_char_obj, 5, 6, lcd_mp_char);

mp_obj_t lcd_mp_char_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), char, color (optional), font_size (optional)
    if (n_args < 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("char_vector requires at least 3 arguments: self, position_vector, char"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = vector_mp_get(args[1]);
    if (!position)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    }
    uint16_t pos_x = (uint16_t)position->x;
    uint16_t pos_y = (uint16_t)position->y;

    const char *str = mp_obj_str_get_str(args[2]);
    if (strlen(str) != 1)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("char_vector requires a single character string"));
    }
    char c = str[0];

    uint16_t color = self->_foreground;
    if (n_args >= 4)
    {
        color = mp_obj_get_int(args[3]);
    }

    uint8_t font_size = FONT_DEFAULT;
    if (n_args == 5)
    {
        font_size = mp_obj_get_int(args[4]);
    }

    if (self->scale_position)
    {
        pos_x = lcd_scale_x(self, pos_x);
        pos_y = lcd_scale_y(self, pos_y);
    }

    LCD_MP_CHAR(pos_x, pos_y, c, color, font_size);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_char_vector_obj, 3, 5, lcd_mp_char_vector);

mp_obj_t lcd_mp_circle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, center_x, center_y, radius, color
    if (n_args != 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("circle requires 5 arguments: self, center_x, center_y, radius, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t center_x = lcd_obj_to_int(args[1]);
    uint16_t center_y = lcd_obj_to_int(args[2]);
    uint16_t radius = lcd_obj_to_int(args[3]);
    uint16_t color = mp_obj_get_int(args[4]);

    if (self->scale_position)
    {
        center_x = lcd_scale_x(self, center_x);
        center_y = lcd_scale_y(self, center_y);
    }
    // Scale radius by the average of both axes to keep circles reasonable
    if (self->scale_set)
    {
        radius = (uint16_t)(radius * (self->scale_x + self->scale_y) * 0.5f);
    }

    LCD_MP_CIRCLE(center_x, center_y, radius, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_circle_obj, 5, 5, lcd_mp_circle);

mp_obj_t lcd_mp_circle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), radius (int), color (int - Optional)
    if (n_args < 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("circle_vector requires at least 3 arguments: self, position_vector, radius"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = vector_mp_get(args[1]);
    if (!position)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    }
    uint16_t pos_x = (uint16_t)position->x;
    uint16_t pos_y = (uint16_t)position->y;
    uint16_t radius = lcd_obj_to_int(args[2]);
    uint16_t color = (n_args >= 4) ? lcd_obj_to_int(args[3]) : self->_foreground;

    if (self->scale_position)
    {
        pos_x = lcd_scale_x(self, pos_x);
        pos_y = lcd_scale_y(self, pos_y);
    }
    if (self->scale_set)
    {
        radius = (uint16_t)(radius * (self->scale_x + self->scale_y) * 0.5f);
    }

    LCD_MP_CIRCLE(pos_x, pos_y, radius, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_circle_vector_obj, 3, 4, lcd_mp_circle_vector);

mp_obj_t lcd_mp_clear(mp_obj_t self_in, mp_obj_t color)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    uint16_t clr = mp_obj_get_int(color);
    LCD_MP_CLEAR(clr);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_clear_obj, lcd_mp_clear);

enum
{
    CLEAR_POSITION,
    CLEAR_SIZE,
    CLEAR_COLOR,
    CLEAR_NUM_ARGS,
};
static const mp_arg_t lcd_mp_clear_args[] = {
    {MP_QSTR_position, MP_ARG_OBJ, {.u_obj = MP_OBJ_NULL}}, // position (Vector) - optional, defaults to (0, 0)
    {MP_QSTR_size, MP_ARG_OBJ, {.u_obj = MP_OBJ_NULL}},     // size (Vector) - optional, defaults to the full display
    {MP_QSTR_color, MP_ARG_OBJ, {.u_obj = MP_OBJ_NULL}},    // color (int) - optional, defaults to background
};

mp_obj_t lcd_mp_clear_vector(size_t n_args, const mp_obj_t *args, mp_map_t *kw_args)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    size_t n_kw = kw_args->used;
    mp_arg_check_num(n_args, n_kw, 1, CLEAR_NUM_ARGS + 1, true);

    mp_arg_val_t vals[CLEAR_NUM_ARGS];
    mp_arg_parse_all_kw_array(n_args - 1, n_kw, args + 1, CLEAR_NUM_ARGS, lcd_mp_clear_args, vals);

    // clear defaults to the background color, matching erase
    uint16_t color = (vals[CLEAR_COLOR].u_obj == MP_OBJ_NULL) ? self->_background : lcd_obj_to_int(vals[CLEAR_COLOR].u_obj);

    vector_mp_obj_t *position = vector_mp_get(vals[CLEAR_POSITION].u_obj);
    vector_mp_obj_t *size = vector_mp_get(vals[CLEAR_SIZE].u_obj);

    uint16_t pos_x = (position) ? (uint16_t)position->x : 0;
    uint16_t pos_y = (position) ? (uint16_t)position->y : 0;
    uint16_t width = (size) ? (uint16_t)size->x : self->width;
    uint16_t height = (size) ? (uint16_t)size->y : self->height;

    // Covering the whole display is a full framebuffer clear
    if (pos_x == 0 && pos_y == 0 && width >= self->width && height >= self->height)
    {
        LCD_MP_CLEAR(color);
        return mp_const_none;
    }

    if (self->scale_position)
    {
        pos_x = lcd_scale_x(self, pos_x);
        pos_y = lcd_scale_y(self, pos_y);
    }

    LCD_MP_FILL_RECTANGLE(pos_x, pos_y, lcd_scale_x(self, width), lcd_scale_y(self, height), color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(lcd_mp_clear_vector_obj, 1, lcd_mp_clear_vector);

mp_obj_t lcd_mp_fill_screen(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, color (int - Optional)
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t color = (n_args >= 2) ? lcd_color_arg(self, args[1]) : self->_background;
    LCD_MP_CLEAR(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_screen_obj, 1, 2, lcd_mp_fill_screen);

mp_obj_t lcd_mp_deinit(mp_obj_t self_in)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    self->initialized = false;
#ifdef LCD_MP_DEINIT
    LCD_MP_DEINIT();
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_mp_deinit_obj, lcd_mp_deinit);

mp_obj_t lcd_mp_erase(mp_obj_t self_in)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    LCD_MP_CLEAR(self->_background);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_mp_erase_obj, lcd_mp_erase);

mp_obj_t lcd_mp_fill_circle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, center_x, center_y, radius, color
    if (n_args != 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_circle requires 5 arguments: self, center_x, center_y, radius, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t center_x = lcd_obj_to_int(args[1]);
    uint16_t center_y = lcd_obj_to_int(args[2]);
    uint16_t radius = lcd_obj_to_int(args[3]);
    uint16_t color = mp_obj_get_int(args[4]);

    if (self->scale_position)
    {
        center_x = lcd_scale_x(self, center_x);
        center_y = lcd_scale_y(self, center_y);
    }
    if (self->scale_set)
    {
        radius = (uint16_t)(radius * (self->scale_x + self->scale_y) * 0.5f);
    }

    LCD_MP_FILL_CIRCLE(center_x, center_y, radius, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_circle_obj, 5, 5, lcd_mp_fill_circle);

mp_obj_t lcd_mp_fill_circle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, center (Vector), radius, color (optional)
    if (n_args < 3 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_circle_vector requires 3 or 4 arguments: self, center (Vector), radius, color (optional)"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *center = vector_mp_get(args[1]);
    if (!center)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    }
    uint16_t center_x = (uint16_t)center->x;
    uint16_t center_y = (uint16_t)center->y;

    if (self->scale_position)
    {
        center_x = lcd_scale_x(self, center_x);
        center_y = lcd_scale_y(self, center_y);
    }

    uint16_t radius = lcd_obj_to_int(args[2]);
    uint16_t color = (n_args == 4) ? mp_obj_get_int(args[3]) : self->_foreground;

    if (self->scale_set)
    {
        radius = (uint16_t)(radius * (self->scale_x + self->scale_y) * 0.5f);
    }

    LCD_MP_FILL_CIRCLE(center_x, center_y, radius, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_circle_vector_obj, 3, 4, lcd_mp_fill_circle_vector);

mp_obj_t lcd_mp_fill_polygon(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points, color
    if (n_args != 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_polygon requires 3 arguments: self, points, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    if (!mp_obj_is_type(args[1], &mp_type_tuple))
    {
        mp_raise_ValueError(MP_ERROR_TEXT("Points must be provided as a tuple"));
    }

    mp_obj_tuple_t *tuple = MP_OBJ_TO_PTR(args[1]);
    size_t num_items = tuple->len;
    uint16_t x[num_items];
    uint16_t y[num_items];

    mp_obj_t color = args[2];

    // Convert points tuple to an array of points
    for (size_t i = 0; i < num_items; i++)
    {
        mp_obj_t *point;
        size_t point_len;
        mp_obj_tuple_get(tuple->items[i], &point_len, &point);
        if (point_len != 2)
        {
            mp_raise_ValueError(MP_ERROR_TEXT("Each point must be a tuple of 2 elements"));
        }
        x[i] = lcd_obj_to_int(point[0]);
        y[i] = lcd_obj_to_int(point[1]);
        if (self->scale_position)
        {
            x[i] = lcd_scale_x(self, x[i]);
            y[i] = lcd_scale_y(self, y[i]);
        }
    }

    if (self->scale_set)
    {
        for (size_t i = 0; i < num_items; i++)
        {
            x[i] = (uint16_t)(x[i] * (self->scale_x + self->scale_y) * 0.5f);
            y[i] = (uint16_t)(y[i] * (self->scale_x + self->scale_y) * 0.5f);
        }
    }

    LCD_MP_FILL_POLYGON(x, y, num_items, mp_obj_get_int(color));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_polygon_obj, 3, 3, lcd_mp_fill_polygon);

mp_obj_t lcd_mp_fill_polygon_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points (list/tuple of Vectors), color (optional)
    if (n_args < 2 || n_args > 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_polygon_vector requires 2 or 3 arguments: self, points, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    mp_obj_t points = lcd_points_tuple(args[1]);
    uint16_t color = lcd_color_arg(self, (n_args >= 3) ? args[2] : MP_OBJ_NULL);

    mp_obj_t raw_args[3] = {args[0], points, mp_obj_new_int(color)};
    return lcd_mp_fill_polygon(3, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_polygon_vector_obj, 2, 3, lcd_mp_fill_polygon_vector);

mp_obj_t lcd_mp_fill_polygon_alpha(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points, color, alpha
    if (n_args != 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_polygon_alpha requires 4 arguments: self, points, color, alpha"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    if (!mp_obj_is_type(args[1], &mp_type_tuple))
    {
        mp_raise_ValueError(MP_ERROR_TEXT("Points must be provided as a tuple"));
    }

    mp_obj_tuple_t *tuple = MP_OBJ_TO_PTR(args[1]);
    size_t num_items = tuple->len;
    uint16_t x[num_items];
    uint16_t y[num_items];

    mp_obj_t color = args[2];
    mp_obj_t alpha = args[3];

    // Convert points tuple to an array of points
    for (size_t i = 0; i < num_items; i++)
    {
        mp_obj_t *point;
        size_t point_len;
        mp_obj_tuple_get(tuple->items[i], &point_len, &point);
        if (point_len != 2)
        {
            mp_raise_ValueError(MP_ERROR_TEXT("Each point must be a tuple of 2 elements"));
        }
        x[i] = lcd_obj_to_int(point[0]);
        y[i] = lcd_obj_to_int(point[1]);
        if (self->scale_position)
        {
            x[i] = lcd_scale_x(self, x[i]);
            y[i] = lcd_scale_y(self, y[i]);
        }
    }

    if (self->scale_set)
    {
        for (size_t i = 0; i < num_items; i++)
        {
            x[i] = (uint16_t)(x[i] * (self->scale_x + self->scale_y) * 0.5f);
            y[i] = (uint16_t)(y[i] * (self->scale_x + self->scale_y) * 0.5f);
        }
    }

    LCD_MP_FILL_POLYGON_ALPHA(x, y, num_items, mp_obj_get_int(color), mp_obj_get_int(alpha));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_polygon_alpha_obj, 4, 4, lcd_mp_fill_polygon_alpha);

mp_obj_t lcd_mp_fill_polygon_alpha_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points (list/tuple of Vectors), color (optional), alpha (optional)
    if (n_args < 2 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_polygon_alpha_vector requires 2, 3 or 4 arguments: self, points, [color], [alpha]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    mp_obj_t points = lcd_points_tuple(args[1]);
    uint16_t color = lcd_color_arg(self, (n_args >= 3) ? args[2] : MP_OBJ_NULL);
    uint8_t alpha = (n_args >= 4) ? (uint8_t)lcd_obj_to_int(args[3]) : 255;

    mp_obj_t raw_args[4] = {args[0], points, mp_obj_new_int(color), mp_obj_new_int(alpha)};
    return lcd_mp_fill_polygon_alpha(4, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_polygon_alpha_vector_obj, 2, 4, lcd_mp_fill_polygon_alpha_vector);

mp_obj_t lcd_mp_fill_rectangle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, width, height, color
    if (n_args != 6)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_rectangle requires 6 arguments: self, x, y, width, height, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    uint16_t width = lcd_obj_to_int(args[3]);
    uint16_t height = lcd_obj_to_int(args[4]);
    uint16_t color = mp_obj_get_int(args[5]);

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }
    width = lcd_scale_x(self, width);
    height = lcd_scale_y(self, height);

    LCD_MP_FILL_RECTANGLE(x, y, width, height, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_rectangle_obj, 6, 6, lcd_mp_fill_rectangle);

mp_obj_t lcd_mp_fill_rectangle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), color (optional)
    if (n_args < 3 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_rectangle_vector requires 3 or 4 arguments: self, position_vector, size_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);
    uint16_t color = lcd_color_arg(self, (n_args >= 4) ? args[3] : MP_OBJ_NULL);

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), mp_obj_new_int(color)};
    return lcd_mp_fill_rectangle(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_rectangle_vector_obj, 3, 4, lcd_mp_fill_rectangle_vector);

mp_obj_t lcd_mp_fill_round_rectangle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, width, height, radius, color
    if (n_args != 7)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_round_rectangle requires 7 arguments: self, x, y, width, height, radius, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    uint16_t width = lcd_obj_to_int(args[3]);
    uint16_t height = lcd_obj_to_int(args[4]);
    uint16_t radius = lcd_obj_to_int(args[5]);
    uint16_t color = mp_obj_get_int(args[6]);

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }
    width = lcd_scale_x(self, width);
    height = lcd_scale_y(self, height);
    if (self->scale_set)
    {
        radius = (uint16_t)(radius * (self->scale_x + self->scale_y) * 0.5f);
    }

    LCD_MP_FILL_ROUND_RECTANGLE(x, y, width, height, radius, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_round_rectangle_obj, 7, 7, lcd_mp_fill_round_rectangle);

mp_obj_t lcd_mp_fill_round_rectangle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), radius (int), color (optional)
    if (n_args < 4 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_round_rectangle_vector requires 4 or 5 arguments: self, position_vector, size_vector, radius, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);
    uint16_t radius = lcd_obj_to_int(args[3]);

    // Nothing to draw when the rectangle or radius is degenerate
    if ((int32_t)size->x <= 0 || (int32_t)size->y <= 0 || (int32_t)radius <= 0)
    {
        return mp_const_none;
    }

    uint16_t color = lcd_color_arg(self, (n_args >= 5) ? args[4] : MP_OBJ_NULL);

    mp_obj_t raw_args[7] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), mp_obj_new_int(radius), mp_obj_new_int(color)};
    return lcd_mp_fill_round_rectangle(7, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_round_rectangle_vector_obj, 4, 5, lcd_mp_fill_round_rectangle_vector);

mp_obj_t lcd_mp_fill_triangle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x1, y1, x2, y2, x3, y3, color
    if (n_args != 8)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_triangle requires 8 arguments: self, x1, y1, x2, y2, x3, y3, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x1 = lcd_obj_to_int(args[1]);
    uint16_t y1 = lcd_obj_to_int(args[2]);
    uint16_t x2 = lcd_obj_to_int(args[3]);
    uint16_t y2 = lcd_obj_to_int(args[4]);
    uint16_t x3 = lcd_obj_to_int(args[5]);
    uint16_t y3 = lcd_obj_to_int(args[6]);
    uint16_t color = mp_obj_get_int(args[7]);

    if (self->scale_position)
    {
        x1 = lcd_scale_x(self, x1);
        y1 = lcd_scale_y(self, y1);
        x2 = lcd_scale_x(self, x2);
        y2 = lcd_scale_y(self, y2);
        x3 = lcd_scale_x(self, x3);
        y3 = lcd_scale_y(self, y3);
    }

    LCD_MP_FILL_TRIANGLE(x1, y1, x2, y2, x3, y3, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_triangle_obj, 8, 8, lcd_mp_fill_triangle);

mp_obj_t lcd_mp_fill_triangle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, point1 (Vector), point2 (Vector), point3 (Vector), color (optional)
    if (n_args < 4 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_triangle_vector requires 4 or 5 arguments: self, point1_vector, point2_vector, point3_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *point1 = lcd_vector_arg(args[1]);
    vector_mp_obj_t *point2 = lcd_vector_arg(args[2]);
    vector_mp_obj_t *point3 = lcd_vector_arg(args[3]);
    uint16_t color = lcd_color_arg(self, (n_args >= 5) ? args[4] : MP_OBJ_NULL);

    mp_obj_t raw_args[8] = {args[0], mp_obj_new_int((mp_int_t)point1->x), mp_obj_new_int((mp_int_t)point1->y),
                            mp_obj_new_int((mp_int_t)point2->x), mp_obj_new_int((mp_int_t)point2->y),
                            mp_obj_new_int((mp_int_t)point3->x), mp_obj_new_int((mp_int_t)point3->y), mp_obj_new_int(color)};
    return lcd_mp_fill_triangle(8, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_triangle_vector_obj, 4, 5, lcd_mp_fill_triangle_vector);

mp_obj_t lcd_mp_fill_triangle_alpha(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x1, y1, x2, y2, x3, y3, color, alpha
    if (n_args != 9)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_triangle_alpha requires 9 arguments: self, x1, y1, x2, y2, x3, y3, color, alpha"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x1 = lcd_obj_to_int(args[1]);
    uint16_t y1 = lcd_obj_to_int(args[2]);
    uint16_t x2 = lcd_obj_to_int(args[3]);
    uint16_t y2 = lcd_obj_to_int(args[4]);
    uint16_t x3 = lcd_obj_to_int(args[5]);
    uint16_t y3 = lcd_obj_to_int(args[6]);
    uint16_t color = mp_obj_get_int(args[7]);
    uint8_t alpha = (uint8_t)lcd_obj_to_int(args[8]);

    if (self->scale_position)
    {
        x1 = lcd_scale_x(self, x1);
        y1 = lcd_scale_y(self, y1);
        x2 = lcd_scale_x(self, x2);
        y2 = lcd_scale_y(self, y2);
        x3 = lcd_scale_x(self, x3);
        y3 = lcd_scale_y(self, y3);
    }

    LCD_MP_FILL_TRIANGLE_ALPHA(x1, y1, x2, y2, x3, y3, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_triangle_alpha_obj, 9, 9, lcd_mp_fill_triangle_alpha);

mp_obj_t lcd_mp_fill_triangle_alpha_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, point1 (Vector), point2 (Vector), point3 (Vector), color (optional), alpha (optional)
    if (n_args < 4 || n_args > 6)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("fill_triangle_alpha_vector requires 4, 5 or 6 arguments: self, point1_vector, point2_vector, point3_vector, [color], [alpha]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *point1 = lcd_vector_arg(args[1]);
    vector_mp_obj_t *point2 = lcd_vector_arg(args[2]);
    vector_mp_obj_t *point3 = lcd_vector_arg(args[3]);
    uint16_t color = lcd_color_arg(self, (n_args >= 5) ? args[4] : MP_OBJ_NULL);
    uint8_t alpha = (n_args >= 6) ? (uint8_t)lcd_obj_to_int(args[5]) : 255;

    mp_obj_t raw_args[9] = {args[0], mp_obj_new_int((mp_int_t)point1->x), mp_obj_new_int((mp_int_t)point1->y),
                            mp_obj_new_int((mp_int_t)point2->x), mp_obj_new_int((mp_int_t)point2->y),
                            mp_obj_new_int((mp_int_t)point3->x), mp_obj_new_int((mp_int_t)point3->y),
                            mp_obj_new_int(color), mp_obj_new_int(alpha)};
    return lcd_mp_fill_triangle_alpha(9, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_fill_triangle_alpha_vector_obj, 4, 6, lcd_mp_fill_triangle_alpha_vector);

mp_obj_t lcd_mp_get_mode(mp_obj_t self_in)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

#ifdef LCD_GET_MODE
    return mp_obj_new_int(LCD_GET_MODE());
#else
    return mp_obj_new_int(0); // PSRAM
#endif
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_mp_get_mode_obj, lcd_mp_get_mode);

mp_obj_t lcd_mp_image_bytearray(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, width, height, buffer, invert (optional)
    if (n_args != 6 && n_args != 7)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("blit requires 6 or 7 arguments: self, x, y, width, height, buffer, invert (optional)"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    uint16_t width = lcd_obj_to_int(args[3]);
    uint16_t height = lcd_obj_to_int(args[4]);

    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(args[5], &bufinfo, MP_BUFFER_READ);

    // Verify buffer size
    size_t expected_size_8bit = width * height * sizeof(uint8_t);
    size_t expected_size_16bit = width * height * sizeof(uint16_t);
    if (bufinfo.len < expected_size_8bit && bufinfo.len < expected_size_16bit)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("buffer too small for blit operation"));
    }

    bool is_16bit = (bufinfo.len >= expected_size_16bit);
    bool invert = n_args == 7 ? mp_obj_is_true(args[6]) : false;

    if (!self->scale_set)
    {
        if (invert)
        {
            if (is_16bit)
            {
                uint16_t *buf16 = (uint16_t *)bufinfo.buf;
                for (size_t i = 0; i < width * height; i++)
                {
                    if (buf16[i] == 0xFFFF)
                        buf16[i] = 0x0000;
                    else if (buf16[i] == 0x0000)
                        buf16[i] = 0xFFFF;
                }
                LCD_MP_BLIT_16BIT(x, y, width, height, buf16);
            }
            else
            {
                uint8_t *buf = (uint8_t *)bufinfo.buf;
                for (size_t i = 0; i < width * height; i++)
                {
                    if (buf[i] == 0xFF)
                        buf[i] = 0x00;
                    else if (buf[i] == 0x00)
                        buf[i] = 0xFF;
                }
                LCD_MP_BLIT(x, y, width, height, buf);
            }
        }
        else
        {
            if (is_16bit)
                LCD_MP_BLIT_16BIT(x, y, width, height, (uint16_t *)bufinfo.buf);
            else
                LCD_MP_BLIT(x, y, width, height, (uint8_t *)bufinfo.buf);
        }
    }
    else
    {
        // Nearest-neighbor scaled blit, one row at a time
        uint16_t dst_x = self->scale_position ? lcd_scale_x(self, x) : x;
        uint16_t dst_y = self->scale_position ? lcd_scale_y(self, y) : y;
        uint16_t dst_w = lcd_scale_x(self, width);
        uint16_t dst_h = lcd_scale_y(self, height);
        if (dst_w == 0 || dst_h == 0)
            return mp_const_none;

        if (is_16bit)
        {
            const uint16_t *src = (const uint16_t *)bufinfo.buf;
            uint16_t *row_buf = m_new(uint16_t, dst_w);
            for (uint16_t dy = 0; dy < dst_h; dy++)
            {
                uint16_t sy = (uint16_t)((uint32_t)dy * height / dst_h);
                const uint16_t *src_row = &src[sy * width];
                for (uint16_t dx = 0; dx < dst_w; dx++)
                {
                    if (invert)
                    {
                        uint16_t pixel = src_row[(uint32_t)dx * width / dst_w];
                        if (pixel == 0xFFFF)
                            pixel = 0x0000;
                        else if (pixel == 0x0000)
                            pixel = 0xFFFF;
                        row_buf[dx] = pixel;
                    }
                    else
                    {
                        row_buf[dx] = src_row[(uint32_t)dx * width / dst_w];
                    }
                }
                LCD_MP_BLIT_16BIT(dst_x, dst_y + dy, dst_w, 1, row_buf);
            }
            m_del(uint16_t, row_buf, dst_w);
        }
        else
        {
            const uint8_t *src = (const uint8_t *)bufinfo.buf;
            uint8_t *row_buf = m_new(uint8_t, dst_w);
            for (uint16_t dy = 0; dy < dst_h; dy++)
            {
                uint16_t sy = (uint16_t)((uint32_t)dy * height / dst_h);
                const uint8_t *src_row = &src[sy * width];
                for (uint16_t dx = 0; dx < dst_w; dx++)
                {
                    if (invert)
                    {
                        uint8_t pixel = src_row[(uint32_t)dx * width / dst_w];
                        if (pixel == 0xFF)
                            pixel = 0x00;
                        else if (pixel == 0x00)
                            pixel = 0xFF;
                        row_buf[dx] = pixel;
                    }
                    else
                    {
                        row_buf[dx] = src_row[(uint32_t)dx * width / dst_w];
                    }
                }
                LCD_MP_BLIT(dst_x, dst_y + dy, dst_w, 1, row_buf);
            }
            m_del(uint8_t, row_buf, dst_w);
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_image_bytearray_obj, 6, 7, lcd_mp_image_bytearray);

mp_obj_t lcd_mp_image_bytearray_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), byte_data (bytes-like), invert (optional)
    if (n_args < 4 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("image_bytearray_vector requires 4 or 5 arguments: self, position_vector, size_vector, byte_data, [invert]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);

    if (n_args >= 5)
    {
        mp_obj_t raw_args[7] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                                mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), args[3],
                                mp_obj_is_true(args[4]) ? MP_ROM_TRUE : MP_ROM_FALSE};
        return lcd_mp_image_bytearray(7, raw_args);
    }

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), args[3]};
    return lcd_mp_image_bytearray(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_image_bytearray_vector_obj, 4, 5, lcd_mp_image_bytearray_vector);

mp_obj_t lcd_mp_line(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x1, y1, x2, y2, color
    if (n_args != 6)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("line requires 6 arguments: self, x1, y1, x2, y2, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x1 = lcd_obj_to_int(args[1]);
    uint16_t y1 = lcd_obj_to_int(args[2]);
    uint16_t x2 = lcd_obj_to_int(args[3]);
    uint16_t y2 = lcd_obj_to_int(args[4]);
    uint16_t color = mp_obj_get_int(args[5]);

    if (self->scale_position)
    {
        x1 = lcd_scale_x(self, x1);
        y1 = lcd_scale_y(self, y1);
        x2 = lcd_scale_x(self, x2);
        y2 = lcd_scale_y(self, y2);
    }

    LCD_MP_LINE(x1, y1, x2, y2, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_line_obj, 6, 6, lcd_mp_line);

mp_obj_t lcd_mp_line_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), color (optional)
    if (n_args < 3 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("line_vector requires 3 or 4 arguments: self, position_vector, size_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);
    uint16_t color = lcd_color_arg(self, (n_args >= 4) ? args[3] : MP_OBJ_NULL);

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), mp_obj_new_int(color)};
    return lcd_mp_line(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_line_vector_obj, 3, 4, lcd_mp_line_vector);

mp_obj_t lcd_mp_line_custom_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, point_1 (Vector), point_2 (Vector), color (optional)
    if (n_args < 3 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("line_custom_vector requires 3 or 4 arguments: self, point_1_vector, point_2_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *point_1 = lcd_vector_arg(args[1]);
    vector_mp_obj_t *point_2 = lcd_vector_arg(args[2]);
    uint16_t color = lcd_color_arg(self, (n_args >= 4) ? args[3] : MP_OBJ_NULL);

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)point_1->x), mp_obj_new_int((mp_int_t)point_1->y),
                            mp_obj_new_int((mp_int_t)point_2->x), mp_obj_new_int((mp_int_t)point_2->y), mp_obj_new_int(color)};
    return lcd_mp_line(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_line_custom_vector_obj, 3, 4, lcd_mp_line_custom_vector);

mp_obj_t lcd_mp_pixel(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, color
    if (n_args != 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("pixel requires 4 arguments: self, x, y, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    uint16_t x_val = lcd_obj_to_int(args[1]);
    uint16_t y_val = lcd_obj_to_int(args[2]);
    uint16_t color_val = mp_obj_get_int(args[3]);

    x_val = lcd_scale_x(self, x_val);
    y_val = lcd_scale_y(self, y_val);

    LCD_MP_PIXEL(x_val, y_val, color_val);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_pixel_obj, 4, 4, lcd_mp_pixel);

mp_obj_t lcd_mp_pixel_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position, color (optional)
    if (n_args < 2 || n_args > 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("pixel_vector requires 2 or 3 arguments: self, position, color (optional)"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = vector_mp_get(args[1]);
    if (!position)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    }
    uint16_t pos_x = (uint16_t)position->x;
    uint16_t pos_y = (uint16_t)position->y;

    if (self->scale_position)
    {
        pos_x = lcd_scale_x(self, pos_x);
        pos_y = lcd_scale_y(self, pos_y);
    }

    uint16_t color = (n_args == 3) ? mp_obj_get_int(args[2]) : self->_foreground;
    LCD_MP_PIXEL(pos_x, pos_y, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_pixel_vector_obj, 2, 3, lcd_mp_pixel_vector);

mp_obj_t lcd_mp_polygon(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points, color
    if (n_args != 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("polygon requires 3 arguments: self, points, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    if (!mp_obj_is_type(args[1], &mp_type_tuple))
    {
        mp_raise_ValueError(MP_ERROR_TEXT("Points must be provided as a tuple"));
    }

    mp_obj_tuple_t *tuple = MP_OBJ_TO_PTR(args[1]);
    size_t num_items = tuple->len;
    uint16_t x[num_items];
    uint16_t y[num_items];

    mp_obj_t color = args[2];

    // Convert points tuple to an array of points
    for (size_t i = 0; i < num_items; i++)
    {
        mp_obj_t *point;
        size_t point_len;
        mp_obj_tuple_get(tuple->items[i], &point_len, &point);
        if (point_len != 2)
        {
            mp_raise_ValueError(MP_ERROR_TEXT("Each point must be a tuple of 2 elements"));
        }
        x[i] = lcd_obj_to_int(point[0]);
        y[i] = lcd_obj_to_int(point[1]);
        if (self->scale_position)
        {
            x[i] = lcd_scale_x(self, x[i]);
            y[i] = lcd_scale_y(self, y[i]);
        }
    }

    if (self->scale_set)
    {
        for (size_t i = 0; i < num_items; i++)
        {
            x[i] = (uint16_t)(x[i] * (self->scale_x + self->scale_y) * 0.5f);
            y[i] = (uint16_t)(y[i] * (self->scale_x + self->scale_y) * 0.5f);
        }
    }

    LCD_MP_POLYGON(x, y, num_items, mp_obj_get_int(color));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_polygon_obj, 3, 3, lcd_mp_polygon);

mp_obj_t lcd_mp_polygon_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, points (list/tuple of Vectors), color (optional)
    if (n_args < 2 || n_args > 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("polygon_vector requires 2 or 3 arguments: self, points, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    mp_obj_t points = lcd_points_tuple(args[1]);
    uint16_t color = lcd_color_arg(self, (n_args >= 3) ? args[2] : MP_OBJ_NULL);

    mp_obj_t raw_args[3] = {args[0], points, mp_obj_new_int(color)};
    return lcd_mp_polygon(3, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_polygon_vector_obj, 2, 3, lcd_mp_polygon_vector);

mp_obj_t lcd_mp_psram(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, width, height, addr
    if (n_args != 6)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("psram requires 6 arguments: self, x, y, width, height, addr"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

#ifdef LCD_MP_PSRAM
    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    uint16_t width = lcd_obj_to_int(args[3]);
    uint16_t height = lcd_obj_to_int(args[4]);
    uint32_t addr = lcd_obj_to_int(args[5]);

    if (!self->scale_set)
    {
        LCD_MP_PSRAM(x, y, width, height, addr);
    }
    else
    {
#ifdef LCD_MP_PSRAM_READ_ROW
        // Nearest-neighbor scaled PSRAM blit, one row at a time.
        uint16_t dst_x = self->scale_position ? lcd_scale_x(self, x) : x;
        uint16_t dst_y = self->scale_position ? lcd_scale_y(self, y) : y;
        uint16_t dst_w = lcd_scale_x(self, width);
        uint16_t dst_h = lcd_scale_y(self, height);
        if (dst_w == 0 || dst_h == 0)
            return mp_const_none;

        // Two small row buffers: source row + scaled destination row
        uint16_t *src_row = m_new(uint16_t, width);
        uint16_t *dst_row = m_new(uint16_t, dst_w);
        uint16_t last_sy = 0xFFFF; // sentinel to cache repeated source rows

        for (uint16_t dy = 0; dy < dst_h; dy++)
        {
            uint16_t sy = (uint16_t)((uint32_t)dy * height / dst_h);

            // Only read from PSRAM when source row changes
            if (sy != last_sy)
            {
                LCD_MP_PSRAM_READ_ROW(addr, sy, width, src_row);
                last_sy = sy;
            }

            // Nearest-neighbor horizontal scaling
            for (uint16_t dx = 0; dx < dst_w; dx++)
            {
                dst_row[dx] = src_row[(uint32_t)dx * width / dst_w];
            }

            LCD_MP_BLIT_16BIT(dst_x, dst_y + dy, dst_w, 1, dst_row);
        }

        m_del(uint16_t, dst_row, dst_w);
        m_del(uint16_t, src_row, width);
#endif
    }
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_psram_obj, 6, 6, lcd_mp_psram);

mp_obj_t lcd_mp_psram_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), addr (int)
    if (n_args != 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("psram_vector requires 4 arguments: self, position_vector, size_vector, addr"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), args[3]};
    return lcd_mp_psram(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_psram_vector_obj, 4, 4, lcd_mp_psram_vector);

mp_obj_t lcd_mp_rectangle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, width, height, color
    if (n_args != 6)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("rectangle requires 6 arguments: self, x, y, width, height, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    uint16_t width = lcd_obj_to_int(args[3]);
    uint16_t height = lcd_obj_to_int(args[4]);
    uint16_t color = mp_obj_get_int(args[5]);

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }
    width = lcd_scale_x(self, width);
    height = lcd_scale_y(self, height);

    LCD_MP_RECTANGLE(x, y, width, height, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_rectangle_obj, 6, 6, lcd_mp_rectangle);

mp_obj_t lcd_mp_rect_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), size (Vector), color (optional)
    if (n_args < 3 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("rect_vector requires 3 or 4 arguments: self, position_vector, size_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    vector_mp_obj_t *size = lcd_vector_arg(args[2]);

    // Nothing to draw when the rectangle is degenerate
    if ((int32_t)size->x <= 0 || (int32_t)size->y <= 0)
    {
        return mp_const_none;
    }

    uint16_t color = lcd_color_arg(self, (n_args >= 4) ? args[3] : MP_OBJ_NULL);

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y),
                            mp_obj_new_int((mp_int_t)size->x), mp_obj_new_int((mp_int_t)size->y), mp_obj_new_int(color)};
    return lcd_mp_rectangle(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_rect_vector_obj, 3, 4, lcd_mp_rect_vector);

mp_obj_t lcd_mp_scale(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, scale_x, scale_y, screen_width (optional), screen_height (optional)
    if (n_args < 3 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("scale requires 3 to 5 arguments: self, scale_x, scale_y, [screen_width, screen_height]"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    float scale_x = mp_obj_get_float(args[1]);
    float scale_y = mp_obj_get_float(args[2]);
    float width = n_args >= 4 ? mp_obj_get_float(args[3]) : 320;  // PicoCalc defaults
    float height = n_args == 5 ? mp_obj_get_float(args[4]) : 320; // PicoCalc defaults

    mp_obj_t tuple[2];
    tuple[0] = scale_x == 0 ? mp_obj_new_int(0) : mp_obj_new_float(scale_x * self->width / width);
    tuple[1] = scale_y == 0 ? mp_obj_new_int(0) : mp_obj_new_float(scale_y * self->height / height);
    tuple[0] = mp_obj_new_int(lcd_obj_to_int(tuple[0]));
    tuple[1] = mp_obj_new_int(lcd_obj_to_int(tuple[1]));
    return mp_obj_new_tuple(2, tuple);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_scale_obj, 3, 5, lcd_mp_scale);

mp_obj_t lcd_mp_scale_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), screen_width (optional), screen_height (optional)
    if (n_args < 2 || n_args > 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("scale_vector requires 2 to 4 arguments: self, position, [screen_width, screen_height]"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *pos_vec = vector_mp_get(args[1]);
    if (pos_vec == NULL)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    float x = pos_vec->x;
    float y = pos_vec->y;
    float width = n_args >= 3 ? mp_obj_get_float(args[2]) : 320;  // PicoCalc defaults
    float height = n_args == 4 ? mp_obj_get_float(args[3]) : 320; // PicoCalc defaults

    mp_obj_t tuple[2];
    tuple[0] = x == 0 ? mp_obj_new_float(0) : mp_obj_new_float(x * self->width / width);
    tuple[1] = y == 0 ? mp_obj_new_float(0) : mp_obj_new_float(y * self->height / height);
    if (pos_vec->integer)
    {
        tuple[0] = mp_obj_new_int(lcd_obj_to_int(tuple[0]));
        tuple[1] = mp_obj_new_int(lcd_obj_to_int(tuple[1]));
    }
    return mp_obj_new_tuple(2, tuple);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_scale_vector_obj, 2, 4, lcd_mp_scale_vector);

mp_obj_t lcd_mp_scale_x(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, scale_x, screen_width (optional)
    if (n_args < 2 || n_args > 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("scale_x requires 2 or 3 arguments: self, scale_x, [screen_width]"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    float scale_x = mp_obj_get_float(args[1]);
    float width = n_args == 3 ? mp_obj_get_float(args[2]) : 320; // PicoCalc default
    mp_obj_t scaled = mp_obj_new_float(scale_x == 0 ? 0 : scale_x * self->width / width);
    if (mp_obj_is_int(args[1]))
    {
        return mp_obj_new_int(lcd_obj_to_int(scaled));
    }
    return scaled;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_scale_x_obj, 2, 3, lcd_mp_scale_x);

mp_obj_t lcd_mp_scale_y(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, scale_y, screen_height (optional)
    if (n_args < 2 || n_args > 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("scale_y requires 2 or 3 arguments: self, scale_y, [screen_height]"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    float scale_y = mp_obj_get_float(args[1]);
    float height = n_args == 3 ? mp_obj_get_float(args[2]) : 320; // PicoCalc default
    mp_obj_t scaled = mp_obj_new_float(scale_y == 0 ? 0 : scale_y * self->height / height);
    if (mp_obj_is_int(args[1]))
    {
        return mp_obj_new_int(lcd_obj_to_int(scaled));
    }
    return scaled;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_scale_y_obj, 2, 3, lcd_mp_scale_y);

mp_obj_t lcd_mp_screenshot(mp_obj_t self_in, mp_obj_t file_path)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("LCD object is not initialized"));
    }
#ifndef LCD_MP_READ_ROW
    (void)self;
    (void)file_path;
    return mp_const_none;
#endif
#if defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(PICOCALC_ESP32_P4) || defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(FLIPPER_ZERO) || defined(DESKTOP) || defined(POOM)
    const char *path = mp_obj_str_get_str(file_path);
    void *file = storage_file_write_open(path);
    if (!file)
    {
        PRINT("Failed to open file for writing: %s\n", path);
        mp_raise_OSError(MP_EIO);
    }

    // BMP layout parameters
    uint32_t img_w = (uint32_t)self->width;
    uint32_t img_h = (uint32_t)self->height;
    uint32_t row_bytes = img_w * 3U;               // 3 bytes per pixel (BGR888)
    uint32_t padded_row = (row_bytes + 3U) & ~3U;  // rows must be 4-byte aligned
    uint32_t file_size = 54U + padded_row * img_h; // 14 (file hdr) + 40 (DIB hdr) + pixel data

    // --- BMP file header (14 bytes) ---
    uint8_t file_hdr[14];
    memset(file_hdr, 0, sizeof(file_hdr));
    file_hdr[0] = 'B';
    file_hdr[1] = 'M';
    file_hdr[2] = (uint8_t)(file_size);
    file_hdr[3] = (uint8_t)(file_size >> 8);
    file_hdr[4] = (uint8_t)(file_size >> 16);
    file_hdr[5] = (uint8_t)(file_size >> 24);
    // reserved: bytes 6-9 remain 0
    file_hdr[10] = 54; // pixel data offset = 54

    // --- BITMAPINFOHEADER (40 bytes), 24-bit top-down ---
    uint32_t u_neg_h = (uint32_t)(-(int32_t)img_h); // two's-complement negative height → top-down scan
    uint8_t dib_hdr[40];
    memset(dib_hdr, 0, sizeof(dib_hdr));
    dib_hdr[0] = 40;               // header size
    dib_hdr[4] = (uint8_t)(img_w); // width (LE)
    dib_hdr[5] = (uint8_t)(img_w >> 8);
    dib_hdr[6] = (uint8_t)(img_w >> 16);
    dib_hdr[7] = (uint8_t)(img_w >> 24);
    dib_hdr[8] = (uint8_t)(u_neg_h); // height, negative = top-down (LE)
    dib_hdr[9] = (uint8_t)(u_neg_h >> 8);
    dib_hdr[10] = (uint8_t)(u_neg_h >> 16);
    dib_hdr[11] = (uint8_t)(u_neg_h >> 24);
    dib_hdr[12] = 1;  // color planes
    dib_hdr[14] = 24; // bits per pixel
    // compression (BI_RGB=0), image size, pixels/meter, colors: all 0

    if (!storage_file_write_file_chunk(file, file_hdr, sizeof(file_hdr)) ||
        !storage_file_write_file_chunk(file, dib_hdr, sizeof(dib_hdr)))
    {
        storage_file_close(file);
        mp_raise_OSError(MP_EIO);
    }

    // --- Write pixel rows ---
    // Framebuffers are 8-bit RGB332 (R[7:5] G[4:2] B[1:0]).
    // BMP expects BGR888, rows padded to 4 bytes.
    uint8_t *pixel_row = m_new(uint8_t, padded_row);
    memset(pixel_row, 0, padded_row); // zero padding bytes once
    uint8_t *src_row = m_new(uint8_t, img_w);
    bool write_error = false;
    for (uint32_t ry = 0; ry < img_h; ry++)
    {
        LCD_MP_READ_ROW(ry, src_row);
        for (uint32_t rx = 0; rx < img_w; rx++)
        {
            uint8_t p = src_row[rx];
            uint8_t r3 = (p >> 5) & 0x7U;
            uint8_t g3 = (p >> 2) & 0x7U;
            uint8_t b2 = p & 0x3U;
            pixel_row[rx * 3U + 0U] = (uint8_t)((b2 << 6) | (b2 << 4) | (b2 << 2) | b2); // B
            pixel_row[rx * 3U + 1U] = (uint8_t)((g3 << 5) | (g3 << 2) | (g3 >> 1));      // G
            pixel_row[rx * 3U + 2U] = (uint8_t)((r3 << 5) | (r3 << 2) | (r3 >> 1));      // R
        }
        if (!storage_file_write_file_chunk(file, pixel_row, padded_row))
        {
            write_error = true;
            break;
        }
    }
    m_del(uint8_t, src_row, img_w);
    m_del(uint8_t, pixel_row, padded_row);
    storage_file_close(file);

    if (write_error)
    {
        mp_raise_OSError(MP_EIO);
    }
#else
    (void)self_in;
    (void)file_path;
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_screenshot_obj, lcd_mp_screenshot);

mp_obj_t lcd_mp_set_foreground(mp_obj_t self_in, mp_obj_t color)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    self->_foreground = mp_obj_get_int(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_set_foreground_obj, lcd_mp_set_foreground);

mp_obj_t lcd_mp_set_background(mp_obj_t self_in, mp_obj_t color)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    self->_background = mp_obj_get_int(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_set_background_obj, lcd_mp_set_background);

mp_obj_t lcd_mp_set_brightness(mp_obj_t self_in, mp_obj_t brightness)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    uint8_t brightness_val = mp_obj_get_int(brightness);
#ifdef LCD_MP_SET_BRIGHTNESS
    LCD_MP_SET_BRIGHTNESS(brightness_val);
#else
    (void)brightness_val;
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_set_brightness_obj, lcd_mp_set_brightness);

mp_obj_t lcd_mp_set_rgb_led(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, red, green, blue
    if (n_args != 4)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("set_rgb_led requires 4 arguments: self, red, green, blue"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    uint8_t red_val = lcd_obj_to_int(args[1]);
    uint8_t green_val = lcd_obj_to_int(args[2]);
    uint8_t blue_val = lcd_obj_to_int(args[3]);
#ifdef LCD_MP_SET_RGB_LED
    LCD_MP_SET_RGB_LED(red_val, green_val, blue_val);
#else
    (void)red_val;
    (void)green_val;
    (void)blue_val;
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_set_rgb_led_obj, 4, 4, lcd_mp_set_rgb_led);

mp_obj_t lcd_mp_set_mode(mp_obj_t self_in, mp_obj_t mode)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("LCD object is not initialized"));
    }
    uint8_t mode_val = mp_obj_get_int(mode);
#ifdef LCD_MP_SET_MODE
    LCD_MP_SET_MODE(mode_val);
#else
    (void)mode_val;
#endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_set_mode_obj, lcd_mp_set_mode);

mp_obj_t lcd_mp_set_scaling(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, scale_x, scale_y, scale_position (optional)
    if (n_args < 3)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("set_scaling requires at least 3 arguments: self, scale_x, scale_y, [scale_position]"));
    }
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    self->scale_x = mp_obj_get_float(args[1]);
    self->scale_y = mp_obj_get_float(args[2]);
    self->scale_set = self->scale_x != 1.0f || self->scale_y != 1.0f;
    if (n_args == 4)
    {
        self->scale_position = mp_obj_is_true(args[3]);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_set_scaling_obj, 3, 4, lcd_mp_set_scaling);

mp_obj_t lcd_mp_set_use_lvgl(mp_obj_t self_in, mp_obj_t state)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    self->_use_lvgl = mp_obj_is_true(state);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_mp_set_use_lvgl_obj, lcd_mp_set_use_lvgl);

mp_obj_t lcd_mp_swap(mp_obj_t self_in)
{
    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }
    LCD_MP_SWAP();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_mp_swap_obj, lcd_mp_swap);

mp_obj_t lcd_mp_text(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, text, color, font_size (optional)
    if (n_args < 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("draw_text requires at least 5 arguments: self, x, y, text, color, [font_size]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x = lcd_obj_to_int(args[1]);
    uint16_t y = lcd_obj_to_int(args[2]);
    const char *text = mp_obj_str_get_str(args[3]);
    uint16_t color = mp_obj_get_int(args[4]);
    uint8_t font_size = FONT_DEFAULT;
    if (n_args == 6)
    {
        font_size = mp_obj_get_int(args[5]);
    }

    if (self->scale_position)
    {
        x = lcd_scale_x(self, x);
        y = lcd_scale_y(self, y);
    }

    LCD_MP_TEXT(x, y, text, color, font_size);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_text_obj, 5, 6, lcd_mp_text);

mp_obj_t lcd_mp_text_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, position (Vector), text (str), color (optional), font_size (optional)
    if (n_args < 3 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("text_vector requires 3, 4 or 5 arguments: self, position_vector, text, [color], [font_size]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *position = lcd_vector_arg(args[1]);
    uint16_t color = lcd_color_arg(self, (n_args >= 4) ? args[3] : MP_OBJ_NULL);

    int32_t font_size = -1;
    if (n_args >= 5)
    {
        font_size = lcd_obj_to_int(args[4]);
    }

    mp_obj_t raw_args[6] = {args[0], mp_obj_new_int((mp_int_t)position->x), mp_obj_new_int((mp_int_t)position->y), args[2],
                            mp_obj_new_int(color), mp_obj_new_int((font_size >= 0) ? font_size : FONT_DEFAULT)};
    return lcd_mp_text(6, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_text_vector_obj, 3, 5, lcd_mp_text_vector);

mp_obj_t lcd_mp_triangle(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x1, y1, x2, y2, x3, y3, color
    if (n_args != 8)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("triangle requires 8 arguments: self, x1, y1, x2, y2, x3, y3, color"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    uint16_t x1 = lcd_obj_to_int(args[1]);
    uint16_t y1 = lcd_obj_to_int(args[2]);
    uint16_t x2 = lcd_obj_to_int(args[3]);
    uint16_t y2 = lcd_obj_to_int(args[4]);
    uint16_t x3 = lcd_obj_to_int(args[5]);
    uint16_t y3 = lcd_obj_to_int(args[6]);
    uint16_t color = mp_obj_get_int(args[7]);

    if (self->scale_position)
    {
        x1 = lcd_scale_x(self, x1);
        y1 = lcd_scale_y(self, y1);
        x2 = lcd_scale_x(self, x2);
        y2 = lcd_scale_y(self, y2);
        x3 = lcd_scale_x(self, x3);
        y3 = lcd_scale_y(self, y3);
    }

    LCD_MP_TRIANGLE(x1, y1, x2, y2, x3, y3, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_triangle_obj, 8, 8, lcd_mp_triangle);

mp_obj_t lcd_mp_triangle_vector(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, point1 (Vector), point2 (Vector), point3 (Vector), color (optional)
    if (n_args < 4 || n_args > 5)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("triangle_vector requires 4 or 5 arguments: self, point1_vector, point2_vector, point3_vector, [color]"));
    }

    lcd_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self->initialized)
    {
        mp_raise_ValueError(MP_ERROR_TEXT("LCD object is not initialized"));
    }

    vector_mp_obj_t *point1 = lcd_vector_arg(args[1]);
    vector_mp_obj_t *point2 = lcd_vector_arg(args[2]);
    vector_mp_obj_t *point3 = lcd_vector_arg(args[3]);
    uint16_t color = lcd_color_arg(self, (n_args >= 5) ? args[4] : MP_OBJ_NULL);

    mp_obj_t raw_args[8] = {args[0], mp_obj_new_int((mp_int_t)point1->x), mp_obj_new_int((mp_int_t)point1->y),
                            mp_obj_new_int((mp_int_t)point2->x), mp_obj_new_int((mp_int_t)point2->y),
                            mp_obj_new_int((mp_int_t)point3->x), mp_obj_new_int((mp_int_t)point3->y), mp_obj_new_int(color)};
    return lcd_mp_triangle(8, raw_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_mp_triangle_vector_obj, 4, 5, lcd_mp_triangle_vector);

static const mp_rom_map_elem_t lcd_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR__bmp), MP_ROM_PTR(&lcd_mp_bmp_obj)},                                         // self._bmp()
    {MP_ROM_QSTR(MP_QSTR__char), MP_ROM_PTR(&lcd_mp_char_obj)},                                       // self._char()
    {MP_ROM_QSTR(MP_QSTR_char), MP_ROM_PTR(&lcd_mp_char_vector_obj)},                                 // self.char()
    {MP_ROM_QSTR(MP_QSTR__circle), MP_ROM_PTR(&lcd_mp_circle_obj)},                                   // self._circle()
    {MP_ROM_QSTR(MP_QSTR_circle), MP_ROM_PTR(&lcd_mp_circle_vector_obj)},                             // self.circle()
    {MP_ROM_QSTR(MP_QSTR__clear), MP_ROM_PTR(&lcd_mp_clear_obj)},                                     // self._clear()
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&lcd_mp_clear_vector_obj)},                               // self.clear()
    {MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&lcd_mp_deinit_obj)},                                    // self.deinit()
    {MP_ROM_QSTR(MP_QSTR_erase), MP_ROM_PTR(&lcd_mp_erase_obj)},                                      // self.erase()
    {MP_ROM_QSTR(MP_QSTR__fill_circle), MP_ROM_PTR(&lcd_mp_fill_circle_obj)},                         // self._fill_circle()
    {MP_ROM_QSTR(MP_QSTR_fill_circle), MP_ROM_PTR(&lcd_mp_fill_circle_vector_obj)},                   // self.fill_circle()
    {MP_ROM_QSTR(MP_QSTR_fill_screen), MP_ROM_PTR(&lcd_mp_fill_screen_obj)},                          // self.fill_screen()
    {MP_ROM_QSTR(MP_QSTR__fill_polygon), MP_ROM_PTR(&lcd_mp_fill_polygon_obj)},                       // self._fill_polygon()
    {MP_ROM_QSTR(MP_QSTR_fill_polygon), MP_ROM_PTR(&lcd_mp_fill_polygon_vector_obj)},                 // self.fill_polygon()
    {MP_ROM_QSTR(MP_QSTR__fill_polygon_alpha), MP_ROM_PTR(&lcd_mp_fill_polygon_alpha_obj)},           // self._fill_polygon_alpha()
    {MP_ROM_QSTR(MP_QSTR_fill_polygon_alpha), MP_ROM_PTR(&lcd_mp_fill_polygon_alpha_vector_obj)},     // self.fill_polygon_alpha()
    {MP_ROM_QSTR(MP_QSTR__fill_rectangle), MP_ROM_PTR(&lcd_mp_fill_rectangle_obj)},                   // self._fill_rectangle()
    {MP_ROM_QSTR(MP_QSTR_fill_rectangle), MP_ROM_PTR(&lcd_mp_fill_rectangle_vector_obj)},             // self.fill_rectangle()
    {MP_ROM_QSTR(MP_QSTR__fill_round_rectangle), MP_ROM_PTR(&lcd_mp_fill_round_rectangle_obj)},       // self._fill_round_rectangle()
    {MP_ROM_QSTR(MP_QSTR_fill_round_rectangle), MP_ROM_PTR(&lcd_mp_fill_round_rectangle_vector_obj)}, // self.fill_round_rectangle()
    {MP_ROM_QSTR(MP_QSTR__fill_triangle), MP_ROM_PTR(&lcd_mp_fill_triangle_obj)},                     // self._fill_triangle()
    {MP_ROM_QSTR(MP_QSTR_fill_triangle), MP_ROM_PTR(&lcd_mp_fill_triangle_vector_obj)},               // self.fill_triangle()
    {MP_ROM_QSTR(MP_QSTR__fill_triangle_alpha), MP_ROM_PTR(&lcd_mp_fill_triangle_alpha_obj)},         // self._fill_triangle_alpha()
    {MP_ROM_QSTR(MP_QSTR_fill_triangle_alpha), MP_ROM_PTR(&lcd_mp_fill_triangle_alpha_vector_obj)},   // self.fill_triangle_alpha()
    {MP_ROM_QSTR(MP_QSTR_get_mode), MP_ROM_PTR(&lcd_mp_get_mode_obj)},                                // self.get_mode()
    {MP_ROM_QSTR(MP_QSTR__bytearray), MP_ROM_PTR(&lcd_mp_image_bytearray_obj)},                       // self._bytearray()
    {MP_ROM_QSTR(MP_QSTR_image_bytearray), MP_ROM_PTR(&lcd_mp_image_bytearray_vector_obj)},           // self.image_bytearray()
    {MP_ROM_QSTR(MP_QSTR_image_bmp), MP_ROM_PTR(&lcd_mp_image_bmp_vector_obj)},                       // self.image_bmp()
    {MP_ROM_QSTR(MP_QSTR__line), MP_ROM_PTR(&lcd_mp_line_obj)},                                       // self._line()
    {MP_ROM_QSTR(MP_QSTR_line), MP_ROM_PTR(&lcd_mp_line_vector_obj)},                                 // self.line()
    {MP_ROM_QSTR(MP_QSTR_line_custom), MP_ROM_PTR(&lcd_mp_line_custom_vector_obj)},                   // self.line_custom()
    {MP_ROM_QSTR(MP_QSTR__pixel), MP_ROM_PTR(&lcd_mp_pixel_obj)},                                     // self._pixel()
    {MP_ROM_QSTR(MP_QSTR_pixel), MP_ROM_PTR(&lcd_mp_pixel_vector_obj)},                               // self.pixel()
    {MP_ROM_QSTR(MP_QSTR__polygon), MP_ROM_PTR(&lcd_mp_polygon_obj)},                                 // self._polygon()
    {MP_ROM_QSTR(MP_QSTR_polygon), MP_ROM_PTR(&lcd_mp_polygon_vector_obj)},                           // self.polygon()
    {MP_ROM_QSTR(MP_QSTR__psram), MP_ROM_PTR(&lcd_mp_psram_obj)},                                     // self._psram()
    {MP_ROM_QSTR(MP_QSTR_psram), MP_ROM_PTR(&lcd_mp_psram_vector_obj)},                               // self.psram()
    {MP_ROM_QSTR(MP_QSTR__rectangle), MP_ROM_PTR(&lcd_mp_rectangle_obj)},                             // self._rectangle()
    {MP_ROM_QSTR(MP_QSTR_rect), MP_ROM_PTR(&lcd_mp_rect_vector_obj)},                                 // self.rect()
    {MP_ROM_QSTR(MP_QSTR_scale), MP_ROM_PTR(&lcd_mp_scale_obj)},                                      // self.scale()
    {MP_ROM_QSTR(MP_QSTR_scale_vector), MP_ROM_PTR(&lcd_mp_scale_vector_obj)},                        // self.scale_vector()
    {MP_ROM_QSTR(MP_QSTR_scale_x), MP_ROM_PTR(&lcd_mp_scale_x_obj)},                                  // self.scale_x()
    {MP_ROM_QSTR(MP_QSTR_scale_y), MP_ROM_PTR(&lcd_mp_scale_y_obj)},                                  // self.scale_y()
    {MP_ROM_QSTR(MP_QSTR_screenshot), MP_ROM_PTR(&lcd_mp_screenshot_obj)},                            // self.screenshot()
    {MP_ROM_QSTR(MP_QSTR_set_foreground), MP_ROM_PTR(&lcd_mp_set_foreground_obj)},                    // self.set_foreground()
    {MP_ROM_QSTR(MP_QSTR_set_background), MP_ROM_PTR(&lcd_mp_set_background_obj)},                    // self.set_background()
    {MP_ROM_QSTR(MP_QSTR_set_brightness), MP_ROM_PTR(&lcd_mp_set_brightness_obj)},                    // self.set_brightness()
    {MP_ROM_QSTR(MP_QSTR_set_rgb_led), MP_ROM_PTR(&lcd_mp_set_rgb_led_obj)},                          // self.set_rgb_led()
    {MP_ROM_QSTR(MP_QSTR_set_mode), MP_ROM_PTR(&lcd_mp_set_mode_obj)},                                // self.set_mode()
    {MP_ROM_QSTR(MP_QSTR_set_scaling), MP_ROM_PTR(&lcd_mp_set_scaling_obj)},                          // self.set_scaling()
    {MP_ROM_QSTR(MP_QSTR_set_use_lvgl), MP_ROM_PTR(&lcd_mp_set_use_lvgl_obj)},                        // self.set_use_lvgl()
    {MP_ROM_QSTR(MP_QSTR_swap), MP_ROM_PTR(&lcd_mp_swap_obj)},                                        // self.swap()
    {MP_ROM_QSTR(MP_QSTR__text), MP_ROM_PTR(&lcd_mp_text_obj)},                                       // self._text()
    {MP_ROM_QSTR(MP_QSTR_text), MP_ROM_PTR(&lcd_mp_text_vector_obj)},                                 // self.text()
    {MP_ROM_QSTR(MP_QSTR__triangle), MP_ROM_PTR(&lcd_mp_triangle_obj)},                               // self._triangle()
    {MP_ROM_QSTR(MP_QSTR_triangle), MP_ROM_PTR(&lcd_mp_triangle_vector_obj)},                         // self.triangle()

    {MP_ROM_QSTR(MP_QSTR_FONT_DEFAULT), MP_ROM_INT(FONT_DEFAULT)},
};
static MP_DEFINE_CONST_DICT(lcd_mp_locals_dict, lcd_mp_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    lcd_mp_type,
    MP_QSTR_LCD,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, lcd_mp_print,
    make_new, lcd_mp_make_new,
    attr, lcd_mp_attr,
    locals_dict, &lcd_mp_locals_dict);

// Define module globals
static const mp_rom_map_elem_t lcd_mp_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_lcd)},
    {MP_ROM_QSTR(MP_QSTR_LCD), MP_ROM_PTR(&lcd_mp_type)},
};
static MP_DEFINE_CONST_DICT(lcd_mp_globals, lcd_mp_globals_table);

// Define module
const mp_obj_module_t lcd_mp_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&lcd_mp_globals,
};
// Register the module to make it available in Python
MP_REGISTER_MODULE(MP_QSTR_lcd, lcd_mp_module);
