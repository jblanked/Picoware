#include "py/runtime.h"
#include "py/obj.h"
#include "py/objarray.h"
#include "py/mphal.h"
#include "stdio.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "touch.h"
#include "esp_timer.h"

#include "../buttons/buttons.h"
#include "../../../log/log_mp.h"

#ifndef STATIC
#define STATIC static
#endif

#ifndef PRINT
#define PRINT(...) LOG_MESSAGE(__VA_ARGS__)
#endif

typedef struct
{
    mp_obj_base_t base;
    uint16_t x;          // X coordinate of the touch point
    uint16_t y;          // Y coordinate of the touch point
    uint16_t strength;   // Touch strength (pressure level)
    uint8_t touch_count; // Number of touch points detected (for multi-touch support)
    bool pressed;        // Whether the touch panel is currently being pressed
} touch_mp_obj_t;

const mp_obj_type_t touch_mp_type;

STATIC void touch_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    touch_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_print_str(print, "Touch(");
    mp_print_str(print, "x=");
    mp_obj_print_helper(print, mp_obj_new_int(self->x), PRINT_REPR);
    mp_print_str(print, ", y=");
    mp_obj_print_helper(print, mp_obj_new_int(self->y), PRINT_REPR);
    mp_print_str(print, ", strength=");
    mp_obj_print_helper(print, mp_obj_new_int(self->strength), PRINT_REPR);
    mp_print_str(print, ", touch_count=");
    mp_obj_print_helper(print, mp_obj_new_int(self->touch_count), PRINT_REPR);
    mp_print_str(print, ", pressed=");
    mp_obj_print_helper(print, mp_obj_new_bool(self->pressed), PRINT_REPR);
    mp_print_str(print, ")");
}

STATIC mp_obj_t touch_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    touch_mp_obj_t *self = mp_obj_malloc_with_finaliser(touch_mp_obj_t, &touch_mp_type);
    if (!touch_init())
    {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Failed to initialize touch panel"));
    }
    self->base.type = &touch_mp_type;
    self->x = 0;
    self->y = 0;
    self->strength = 0;
    self->touch_count = 0;
    self->pressed = false;
    return MP_OBJ_FROM_PTR(self);
}

STATIC mp_obj_t touch_mp_read(mp_obj_t self_in)
{
    touch_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!touch_read())
    {
        PRINT("Failed to read touch data\n");
        return mp_obj_new_bool(false);
    }
    TouchPoint point = touch_get_point();
    self->x = point.x;
    self->y = point.y;
    self->strength = point.strength;
    self->touch_count = point.touch_count;
    self->pressed = point.pressed;
    return mp_obj_new_bool(self->pressed);
}
STATIC MP_DEFINE_CONST_FUN_OBJ_1(touch_mp_read_obj, touch_mp_read);

STATIC mp_obj_t touch_mp_del(mp_obj_t self_in)
{
    touch_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    (void)self;
    touch_deinit();
    return mp_const_none;
}
STATIC MP_DEFINE_CONST_FUN_OBJ_1(touch_mp_del_obj, touch_mp_del);

STATIC void touch_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    touch_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (destination[0] == MP_OBJ_NULL)
    {
        // Load attributes
        if (attribute == MP_QSTR_x)
        {
            destination[0] = mp_obj_new_int(self->x);
        }
        else if (attribute == MP_QSTR_y)
        {
            destination[0] = mp_obj_new_int(self->y);
        }
        else if (attribute == MP_QSTR_strength)
        {
            destination[0] = mp_obj_new_int(self->strength);
        }
        else if (attribute == MP_QSTR_touch_count)
        {
            destination[0] = mp_obj_new_int(self->touch_count);
        }
        else if (attribute == MP_QSTR_pressed)
        {
            destination[0] = mp_obj_new_bool(self->pressed);
        }
        else if (attribute == MP_QSTR_read)
        {
            destination[0] = MP_OBJ_FROM_PTR(&touch_mp_read_obj);
            destination[1] = self_in; // binds it as touch.read() rather than Touch.read(touch)
        }
        else if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&touch_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL;
        }
    }
    else if (destination[1] != MP_OBJ_NULL)
    {
        // Store attributes
        if (attribute == MP_QSTR_x)
        {
            self->x = mp_obj_get_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR_y)
        {
            self->y = mp_obj_get_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR_strength)
        {
            self->strength = mp_obj_get_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR_touch_count)
        {
            self->touch_count = mp_obj_get_int(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
        else if (attribute == MP_QSTR_pressed)
        {
            self->pressed = mp_obj_is_true(destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
    }
}

STATIC const mp_rom_map_elem_t touch_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&touch_mp_read_obj)},
};
STATIC MP_DEFINE_CONST_DICT(touch_mp_locals_dict, touch_mp_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    touch_mp_type,
    MP_QSTR_Touch,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, touch_mp_print,
    make_new, touch_mp_make_new,
    attr, touch_mp_attr,
    locals_dict, &touch_mp_locals_dict);

STATIC const mp_rom_map_elem_t touch_module_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_touch)},
    {MP_ROM_QSTR(MP_QSTR_read), MP_ROM_PTR(&touch_mp_read_obj)},
    {MP_ROM_QSTR(MP_QSTR_GPIO_INT), MP_ROM_INT(WATCH_TOUCH_INT_GPIO)},
    {MP_ROM_QSTR(MP_QSTR_Touch), MP_ROM_PTR(&touch_mp_type)},
};
STATIC MP_DEFINE_CONST_DICT(touch_module_globals, touch_module_globals_table);

// Define module
const mp_obj_module_t touch_user_cmodule = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&touch_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_touch, touch_user_cmodule);

static bool touch_input_pressed = false;
static uint16_t touch_input_last_x = 0;
static uint16_t touch_input_last_y = 0;
static int64_t touch_input_last_fire_us = 0;

static int touch_input_map_point(uint16_t x, uint16_t y)
{
    if (x <= (WATCH_TOUCH_WIDTH * 15 / 100) &&
        y <= (WATCH_TOUCH_HEIGHT * 12 / 100))
    {
        return 5;
    }
    if (WATCH_TOUCH_WIDTH * 85 / 100 <= x &&
        WATCH_TOUCH_HEIGHT * 30 / 100 <= y &&
        y <= WATCH_TOUCH_HEIGHT * 70 / 100)
    {
        return 2;
    }
    if (x <= WATCH_TOUCH_WIDTH * 15 / 100 &&
        WATCH_TOUCH_HEIGHT * 30 / 100 <= y &&
        y <= WATCH_TOUCH_HEIGHT * 70 / 100)
    {
        return 3;
    }
    if (WATCH_TOUCH_WIDTH * 20 / 100 <= x &&
        x <= WATCH_TOUCH_WIDTH * 80 / 100 &&
        y <= WATCH_TOUCH_HEIGHT * 20 / 100)
    {
        return 0;
    }
    if (WATCH_TOUCH_WIDTH * 20 / 100 <= x &&
        x <= WATCH_TOUCH_WIDTH * 80 / 100 &&
        y >= WATCH_TOUCH_HEIGHT * 80 / 100)
    {
        return 1;
    }
    if (WATCH_TOUCH_WIDTH * 40 / 100 <= x &&
        x <= WATCH_TOUCH_WIDTH * 60 / 100 &&
        WATCH_TOUCH_HEIGHT * 40 / 100 <= y &&
        y <= WATCH_TOUCH_HEIGHT * 60 / 100)
    {
        return 4;
    }
    return -1;
}

bool touch_input_init(void)
{
    touch_input_pressed = false;
    gpio_buttons_init();
    return touch_init();
}

void touch_input_deinit(void)
{
    touch_input_pressed = false;
    touch_input_last_x = 0;
    touch_input_last_y = 0;
    gpio_buttons_deinit();
    touch_deinit();
}

int touch_input_read(void)
{
    bool has_key = false;
    uint8_t key = 0;

    gpio_buttons_key_available(&has_key);
    if (has_key)
    {
        gpio_buttons_read_key(&key, &has_key);
        return key;
    }

    if (!touch_read())
    {
        touch_input_pressed = false;
        return -1;
    }

    TouchPoint point = touch_get_point();
    touch_input_last_x = point.pressed ? point.x : 0;
    touch_input_last_y = point.pressed ? point.y : 0;
    if (!point.pressed)
    {
        touch_input_pressed = false;
        return -1;
    }

    // 100 ms hold repeat
    if (touch_input_pressed)
    {
        if (esp_timer_get_time() - touch_input_last_fire_us < 100000)
        {
            return -1;
        }
        touch_input_last_fire_us = esp_timer_get_time();
        return touch_input_map_point(point.x, point.y);
    }
    touch_input_pressed = true;
    touch_input_last_fire_us = esp_timer_get_time();
    return touch_input_map_point(point.x, point.y);
}

void touch_input_point(uint16_t *x, uint16_t *y)
{
    *x = touch_input_last_x;
    *y = touch_input_last_y;
    touch_input_last_x = 0;
    touch_input_last_y = 0;
}
