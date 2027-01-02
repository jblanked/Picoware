#include "view_manager_mp.h"
#include "../lcd/lcd_config.h"
#include "../lcd/lcd_mp.h"
#include "py/gc.h"
#include LCD_INCLUDE
#include "../input/input_mp.h"
#include <stdio.h>
#include "../picoware_boards/picoware_boards.h"

mp_obj_t view_manager_global = MP_OBJ_NULL;
static bool view_manager_constructing = false;

static view_mp_obj_t *get_view_mp(mp_obj_t obj)
{
    if (obj == mp_const_none)
        return NULL;
    mp_obj_t native_view = mp_obj_cast_to_native_base(obj, MP_OBJ_FROM_PTR(&view_mp_type));
    return native_view == MP_OBJ_NULL ? NULL : (view_mp_obj_t *)MP_OBJ_TO_PTR(native_view);
}

static lcd_mp_obj_t *get_lcd_mp(view_manager_mp_obj_t *self)
{
    if (!self || self->_draw == mp_const_none)
        return NULL;
    mp_obj_t native_lcd = mp_obj_cast_to_native_base(self->_draw, MP_OBJ_FROM_PTR(&lcd_mp_type));
    return native_lcd == MP_OBJ_NULL ? NULL : (lcd_mp_obj_t *)MP_OBJ_TO_PTR(native_lcd);
}

void view_manager_mp_set_scale(view_manager_mp_obj_t *self, int device_id)
{
    if (!self || self->_draw == mp_const_none)
        return;
    mp_obj_t native_lcd = mp_obj_cast_to_native_base(self->_draw, MP_OBJ_FROM_PTR(&lcd_mp_type));
    if (native_lcd == MP_OBJ_NULL)
        return;
    lcd_mp_obj_t *lcd = (lcd_mp_obj_t *)MP_OBJ_TO_PTR(native_lcd);
    if (device_id < 0)
    {
        lcd_mp_set_scale(lcd, 1.0f, 1.0f, false);
    }
    else
    {
        switch (device_id)
        {
            // PicoCalc's have the same screen...
        case BOARD_PICOCALC_PICO:
        case BOARD_PICOCALC_PICOW:
        case BOARD_PICOCALC_PICO_2:
        case BOARD_PICOCALC_PICO_2W:
        case BOARD_PICOCALC_ESP32_P4:
        {
            switch (BOARD_ID)
            {
            case BOARD_PICOCALC_PICO:
            case BOARD_PICOCALC_PICOW:
            case BOARD_PICOCALC_PICO_2:
            case BOARD_PICOCALC_PICO_2W:
            case BOARD_PICOCALC_ESP32_P4:
                lcd_mp_set_scale(lcd, 1.0f, 1.0f, false);
                return;
            default:
                break;
            };
            break;
        }
        default:
            break;
        }
        const float current_width = (float)LCD_MP_WIDTH;
        const float current_height = (float)LCD_MP_HEIGHT;
        mp_obj_t size_tuple = picoware_boards_get_display_size(mp_obj_new_int(device_id));
        mp_obj_t *tuple_data = NULL;
        size_t tuple_len = 0;
        mp_obj_tuple_get(size_tuple, &tuple_len, &tuple_data);
        const float new_width = mp_obj_get_float(tuple_data[0]);
        const float new_height = mp_obj_get_float(tuple_data[1]);
        lcd_mp_set_scale(lcd, current_width / new_width, current_height / new_height, true);
    }
}

static bool is_valid_func(mp_obj_t func)
{
    return func != mp_const_none && mp_obj_is_callable(func);
}

void view_manager_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "ViewManager(active=%s, stack_depth=%u, view_count=%u)",
              self->_active ? "true" : "false",
              self->_stack_depth,
              self->_view_count);
}

mp_obj_t view_manager_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // no arguments
    mp_arg_check_num(n_args, n_kw, 0, 0, true);
    if (type == &view_manager_mp_type && view_manager_constructing && view_manager_global != MP_OBJ_NULL)
    {
        view_manager_constructing = false;
        return view_manager_global;
    }
    view_manager_mp_obj_t *self = mp_obj_malloc_with_finaliser(view_manager_mp_obj_t, &view_manager_mp_type);
    self->base.type = &view_manager_mp_type;
    self->_active = true;
    self->_background_color = 0x0000;
    self->_button = -1;
    self->_foreground_color = 0xFFFF;
    self->_current_view = NULL;
    self->_draw = mp_const_none;
    self->_input_manager = mp_const_none;
    self->_input_time = 0;
    self->_input_timeout = 30000;
    self->_keyboard = mp_const_none;
    self->_log = mp_const_none;
    self->_low_power_mode = false;
    self->low_power_mode_allowed = true;
    self->_selected_color = 0x001F;
    self->_stack_depth = 0;
    self->_time = mp_const_none;
    self->_thread_manager = mp_const_none;
    self->_view_count = 0;
    for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
        self->views[i] = NULL;
    for (size_t i = 0; i < VIEW_MANAGER_MAX_STACK; i++)
        self->view_stack[i] = NULL;
    self->python_self = mp_const_none;
    view_manager_global = MP_OBJ_FROM_PTR(self);
    if (type != &view_manager_mp_type)
        view_manager_constructing = true;
    return view_manager_global;
}

mp_obj_t view_manager_mp_del(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        self->_active = false;
        self->_button = -1;
        self->_current_view = NULL;
        self->_draw = mp_const_none;
        self->_input_time = 0;
        self->_input_manager = mp_const_none;
        self->_keyboard = mp_const_none;
        self->_log = mp_const_none;
        self->_stack_depth = 0;
        self->_time = mp_const_none;
        self->_thread_manager = mp_const_none;
        self->_view_count = 0;
        for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
            self->views[i] = NULL;
        for (size_t i = 0; i < VIEW_MANAGER_MAX_STACK; i++)
            self->view_stack[i] = NULL;
        self->python_self = mp_const_none;
        if (view_manager_global == self_in)
            view_manager_global = MP_OBJ_NULL;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_del_obj, view_manager_mp_del);

void view_manager_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return;
    if (destination[0] == MP_OBJ_NULL)
    {
        switch (attribute)
        {
        case MP_QSTR__active:
        case MP_QSTR_active:
            destination[0] = mp_obj_new_bool(self->_active);
            break;
        case MP_QSTR__background_color:
        case MP_QSTR_background_color:
            destination[0] = mp_obj_new_int(self->_background_color);
            break;
        case MP_QSTR__button:
        case MP_QSTR_button:
            destination[0] = mp_obj_new_int(self->_button);
            break;
        case MP_QSTR__current_view:
        case MP_QSTR_current_view:
            destination[0] = self->_current_view ? MP_OBJ_FROM_PTR(self->_current_view) : mp_const_none;
            break;
        case MP_QSTR__draw:
        case MP_QSTR_draw:
            destination[0] = self->_draw;
            break;
        case MP_QSTR__foreground_color:
        case MP_QSTR_foreground_color:
            destination[0] = mp_obj_new_int(self->_foreground_color);
            break;
        case MP_QSTR__input_manager:
        case MP_QSTR_input_manager:
            destination[0] = self->_input_manager;
            break;
        case MP_QSTR_in_low_power_mode:
            destination[0] = mp_obj_new_bool(self->_low_power_mode);
            break;
        case MP_QSTR__keyboard:
        case MP_QSTR_keyboard:
            destination[0] = self->_keyboard;
            break;
        case MP_QSTR__log:
        case MP_QSTR_log:
            destination[0] = self->_log;
            break;
        case MP_QSTR_logs:
            destination[0] = self->_log != mp_const_none ? mp_load_attr(self->_log, MP_QSTR_logs) : mp_const_none;
            break;
        case MP_QSTR__selected_color:
        case MP_QSTR_selected_color:
            destination[0] = mp_obj_new_int(self->_selected_color);
            break;
        case MP_QSTR__stack_depth:
        case MP_QSTR_stack_depth:
            destination[0] = mp_obj_new_int(self->_stack_depth);
            break;
        case MP_QSTR__time:
        case MP_QSTR_time:
            destination[0] = self->_time;
            break;
        case MP_QSTR_thread_manager:
        case MP_QSTR__thread_manager:
            destination[0] = self->_thread_manager;
            break;
        case MP_QSTR__view_count:
        case MP_QSTR_view_count:
            destination[0] = mp_obj_new_int(self->_view_count);
            break;
        case MP_QSTR_views:
        {
            mp_obj_t list = mp_obj_new_list(VIEW_MANAGER_MAX_VIEWS, NULL);
            for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
            {
                mp_obj_list_append(list, self->views[i] ? MP_OBJ_FROM_PTR(self->views[i]) : mp_const_none);
            }
            destination[0] = list;
            break;
        }
        case MP_QSTR_view_stack:
        {
            mp_obj_t list = mp_obj_new_list(VIEW_MANAGER_MAX_STACK, NULL);
            for (size_t i = 0; i < VIEW_MANAGER_MAX_STACK; i++)
            {
                mp_obj_list_append(list, self->view_stack[i] ? MP_OBJ_FROM_PTR(self->view_stack[i]) : mp_const_none);
            }
            destination[0] = list;
            break;
        }
        case MP_QSTR___del__:
            destination[0] = MP_OBJ_FROM_PTR(&view_manager_mp_del_obj);
            destination[1] = self_in;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL;
            break;
        };
    }
    else
    {
        switch (attribute)
        {
        case MP_QSTR__active:
        case MP_QSTR_active:
            view_manager_mp_set_active(self_in, destination[1]);
            break;
        case MP_QSTR__background_color:
        case MP_QSTR_background_color:
            view_manager_mp_set_background_color(self_in, destination[1]);
            break;
        case MP_QSTR__button:
        case MP_QSTR_button:
            view_manager_mp_set_button(self_in, destination[1]);
            break;
        case MP_QSTR__current_view:
        case MP_QSTR_current_view:
            view_manager_mp_set_current_view(self_in, destination[1]);
            break;
        case MP_QSTR__draw:
        case MP_QSTR_draw:
            view_manager_mp_set_draw(self_in, destination[1]);
            break;
        case MP_QSTR__foreground_color:
        case MP_QSTR_foreground_color:
            view_manager_mp_set_foreground_color(self_in, destination[1]);
            break;
        case MP_QSTR__input_manager:
            // case MP_QSTR_input_manager:
            view_manager_mp_set_input_manager(self_in, destination[1]);
            break;
        case MP_QSTR__keyboard:
            // case MP_QSTR_keyboard:
            view_manager_mp_set_keyboard(self_in, destination[1]);
            break;
        case MP_QSTR__log:
        case MP_QSTR_log:
            view_manager_mp_set_log(self_in, destination[1]);
            break;
        case MP_QSTR__low_power_mode_allowed:
        case MP_QSTR_low_power_mode_allowed:
            view_manager_mp_set_low_power_mode_allowed(self_in, destination[1]);
            break;
        case MP_QSTR__selected_color:
        case MP_QSTR_selected_color:
            view_manager_mp_set_selected_color(self_in, destination[1]);
            break;
        case MP_QSTR__stack_depth:
        case MP_QSTR_stack_depth:
            view_manager_mp_set_stack_depth(self_in, destination[1]);
            break;
        case MP_QSTR__time:
        case MP_QSTR_time:
            view_manager_mp_set_time(self_in, destination[1]);
            break;
        case MP_QSTR__view_count:
        case MP_QSTR_view_count:
            view_manager_mp_set_view_count(self_in, destination[1]);
            break;
        case MP_QSTR__thread_manager:
        case MP_QSTR_thread_manager:
            view_manager_mp_set_thread_manager(self_in, destination[1]);
            break;
        case MP_QSTR_views:
            view_manager_mp_set_views(self_in, destination[1]);
            break;
        case MP_QSTR_view_stack:
            view_manager_mp_set_view_stack(self_in, destination[1]);
            break;
        default:
            return;
        };
        destination[0] = MP_OBJ_NULL; // indicate success
    }
}

mp_obj_t view_manager_mp_set_active(mp_obj_t self_in, mp_obj_t active)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_active = mp_obj_is_true(active);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_active_obj, view_manager_mp_set_active);

mp_obj_t view_manager_mp_set_background_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    self->_background_color = mp_obj_get_int(color);
    if (self->_draw != mp_const_none)
    {
        mp_store_attr(self->_draw, MP_QSTR_background, color);
        if (self->_keyboard != mp_const_none)
            mp_store_attr(self->_keyboard, MP_QSTR_background_color, color);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_background_color_obj, view_manager_mp_set_background_color);

mp_obj_t view_manager_mp_set_button(mp_obj_t self_in, mp_obj_t button)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_button = mp_obj_get_int(button);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_button_obj, view_manager_mp_set_button);

mp_obj_t view_manager_mp_set_current_view(mp_obj_t self_in, mp_obj_t view)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_current_view = get_view_mp(view);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_current_view_obj, view_manager_mp_set_current_view);

mp_obj_t view_manager_mp_set_draw(mp_obj_t self_in, mp_obj_t draw)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_draw = draw;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_draw_obj, view_manager_mp_set_draw);

mp_obj_t view_manager_mp_set_foreground_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    self->_foreground_color = mp_obj_get_int(color);
    if (self->_draw != mp_const_none)
    {
        mp_store_attr(self->_draw, MP_QSTR_foreground, color);
        if (self->_keyboard != mp_const_none)
            mp_store_attr(self->_keyboard, MP_QSTR_text_color, color);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_foreground_color_obj, view_manager_mp_set_foreground_color);

mp_obj_t view_manager_mp_set_input_manager(mp_obj_t self_in, mp_obj_t input_manager)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_input_manager = input_manager;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_input_manager_obj, view_manager_mp_set_input_manager);

mp_obj_t view_manager_mp_set_input_timeout(mp_obj_t self_in, mp_obj_t timeout)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_input_timeout = mp_obj_get_int(timeout);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_input_timeout_obj, view_manager_mp_set_input_timeout);

mp_obj_t view_manager_mp_set_keyboard(mp_obj_t self_in, mp_obj_t keyboard)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_keyboard = keyboard;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_keyboard_obj, view_manager_mp_set_keyboard);

mp_obj_t view_manager_mp_set_log(mp_obj_t self_in, mp_obj_t log)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_log = log;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_log_obj, view_manager_mp_set_log);

mp_obj_t view_manager_mp_set_low_power_mode_allowed(mp_obj_t self_in, mp_obj_t allowed)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        self->low_power_mode_allowed = mp_obj_is_true(allowed);
        self->_input_time = (uint32_t)mp_hal_ticks_ms(); // returns mp_uint_t
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_low_power_mode_allowed_obj, view_manager_mp_set_low_power_mode_allowed);

mp_obj_t view_manager_mp_set_selected_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    self->_selected_color = mp_obj_get_int(color);
    if (self->_keyboard != mp_const_none)
        mp_store_attr(self->_keyboard, MP_QSTR_selected_color, color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_selected_color_obj, view_manager_mp_set_selected_color);

mp_obj_t view_manager_mp_set_stack_depth(mp_obj_t self_in, mp_obj_t depth)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_stack_depth = mp_obj_get_int(depth);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_stack_depth_obj, view_manager_mp_set_stack_depth);

mp_obj_t view_manager_mp_set_thread_manager(mp_obj_t self_in, mp_obj_t thread_manager)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_thread_manager = thread_manager;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_thread_manager_obj, view_manager_mp_set_thread_manager);

mp_obj_t view_manager_mp_set_time(mp_obj_t self_in, mp_obj_t time)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_time = time;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_time_obj, view_manager_mp_set_time);

mp_obj_t view_manager_mp_set_view_count(mp_obj_t self_in, mp_obj_t count)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_view_count = mp_obj_get_int(count);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_view_count_obj, view_manager_mp_set_view_count);

mp_obj_t view_manager_mp_set_self(mp_obj_t self_in, mp_obj_t self_obj)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->python_self = self_obj;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_self_obj, view_manager_mp_set_self);

mp_obj_t view_manager_mp_set_views(mp_obj_t self_in, mp_obj_t views)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    mp_obj_t *view_items;
    size_t num_views;
    mp_obj_list_get(views, &num_views, &view_items);
    for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS && i < num_views; i++)
    {
        self->views[i] = (view_mp_obj_t *)MP_OBJ_TO_PTR(view_items[i]);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_views_obj, view_manager_mp_set_views);

mp_obj_t view_manager_mp_set_view_stack(mp_obj_t self_in, mp_obj_t view_stack)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    mp_obj_t *view_items;
    size_t num_views;
    mp_obj_list_get(view_stack, &num_views, &view_items);
    for (size_t i = 0; i < VIEW_MANAGER_MAX_STACK && i < num_views; i++)
    {
        self->view_stack[i] = (view_mp_obj_t *)MP_OBJ_TO_PTR(view_items[i]);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_view_stack_obj, view_manager_mp_set_view_stack);

mp_obj_t view_manager_mp_add(size_t n_args, const mp_obj_t *args)
{
    // arguments: self, view, switch_to (bool - optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self || n_args < 2 || n_args > 3 || self->_view_count >= VIEW_MANAGER_MAX_VIEWS)
        return mp_const_false;
    view_mp_obj_t *view_to_add_native = get_view_mp(args[1]);
    if (!view_to_add_native)
        return mp_const_false;
    self->views[self->_view_count] = view_to_add_native;
    self->_view_count++;
    if (n_args == 3 && mp_obj_is_true(args[2]))
    {
        // call switch_to method with the view's name
        mp_obj_t switch_to_args[2] = {args[0], mp_obj_new_str(view_to_add_native->name, strlen(view_to_add_native->name))};
        view_manager_mp_switch_to(2, switch_to_args);
    }
    return mp_const_true;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(view_manager_mp_add_obj, 2, 3, view_manager_mp_add);

mp_obj_t view_manager_mp_back(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, remove_current_view (bool, optional), should_clear (bool, optional), should_start (bool, optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    bool remove_current_view = true;
    bool should_clear = true;
    bool should_start = true;
    if (n_args > 1)
        remove_current_view = mp_obj_is_true(args[1]);
    if (n_args > 2)
        should_clear = mp_obj_is_true(args[2]);
    if (n_args > 3)
        should_start = mp_obj_is_true(args[3]);
    if (self->_stack_depth > 0)
    {
        view_mp_obj_t *view_to_remove = NULL;

        // mark current view for removal if requested
        if (self->_current_view != NULL && remove_current_view)
            view_to_remove = self->_current_view;

        // stop current view if it exists
        if (self->_current_view != NULL)
        {
            view_manager_mp_set_scale(self, -1);
            if (is_valid_func(self->_current_view->stop))
            {
                mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : args[0]};
                mp_call_function_n_kw(self->_current_view->stop, 1, 0, call_args);
            }
            if (should_clear)
                view_manager_mp_clear(args[0]);
            gc_collect();
        }

        // pop from stack and set as current view
        self->_stack_depth--;
        self->_current_view = self->view_stack[self->_stack_depth];
        self->view_stack[self->_stack_depth] = NULL;

        // start the previous view if requested
        if (self->_current_view != NULL && should_start && is_valid_func(self->_current_view->start))
        {
            const int device_id = self->_current_view->device_id;
            if (device_id != -1)
                view_manager_mp_set_scale(self, device_id);
            mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : args[0]};
            mp_obj_t is_started = mp_call_function_n_kw(self->_current_view->start, 1, 0, call_args);
            if (!mp_obj_is_true(is_started))
            {
                // If the previous view fails to start, try going back again
                mp_obj_t c_args[4] = {
                    args[0],
                    mp_obj_new_bool(false),
                    mp_obj_new_bool(should_clear),
                    mp_obj_new_bool(should_start)};
                view_manager_mp_back(4, c_args);
                return mp_const_none;
            }
        }

        // remove the view if requested
        if (view_to_remove != NULL)
        {
            // find and remove the view from the views array
            for (size_t i = 0; i < self->_view_count; i++)
            {
                if (self->views[i] == view_to_remove)
                {
                    // remove any remaining instances from the stack
                    for (size_t j = 0; j < self->_stack_depth; j++)
                    {
                        if (self->view_stack[j] == view_to_remove)
                        {
                            // shift remaining stack entries down
                            for (size_t k = j; k < self->_stack_depth - 1; k++)
                            {
                                self->view_stack[k] = self->view_stack[k + 1];
                            }
                            self->_stack_depth--;
                            j--; // check this index again after shifting
                        }
                    }

                    // remove the views array
                    for (size_t k = i; k < self->_view_count - 1; k++)
                    {
                        self->views[k] = self->views[k + 1];
                    }
                    self->views[self->_view_count - 1] = NULL;
                    self->_view_count--;
                    break;
                }
            }
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(view_manager_mp_back_obj, 1, 4, view_manager_mp_back);

mp_obj_t view_manager_mp_clear(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        LCD_MP_CLEAR(self->_background_color);
        LCD_SWAP();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_obj, view_manager_mp_clear);

mp_obj_t view_manager_mp_clear_stack(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    for (size_t i = 0; i < VIEW_MANAGER_MAX_STACK; i++)
    {
        self->view_stack[i] = NULL;
    }
    self->_stack_depth = 0;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_stack_obj, view_manager_mp_clear_stack);

mp_obj_t view_manager_mp_clear_views(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
    {
        self->views[i] = NULL;
    }
    self->_current_view = NULL;
    self->_view_count = 0;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_views_obj, view_manager_mp_clear_views);

mp_obj_t view_manager_mp_collect(mp_obj_t self_in)
{
    gc_collect();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_collect_obj, view_manager_mp_collect);

mp_obj_t view_manager_mp_get_view(mp_obj_t self_in, mp_obj_t view_name)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        const char *view_name_str = mp_obj_str_get_str(view_name);
        for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
        {
            view_mp_obj_t *item = self->views[i];
            if (!item)
                continue;
            if (strcmp(item->name, view_name_str) == 0)
            {
                return MP_OBJ_FROM_PTR(item);
            }
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_get_view_obj, view_manager_mp_get_view);

mp_obj_t view_manager_mp_log(size_t n_args, const mp_obj_t *args)
{
    // arguments: self, message (str), log_type (int - optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self || self->_log == mp_const_none || n_args < 2)
        return mp_const_none;
    mp_obj_t message = args[1];
    mp_obj_t log_type = mp_obj_new_int(-1);
    if (n_args > 2)
        log_type = args[2];

    mp_obj_t log_method = mp_load_attr(self->_log, MP_QSTR_log);
    mp_obj_t log_args[2] = {message, log_type};
    return mp_call_function_n_kw(log_method, 2, 0, log_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(view_manager_mp_log_obj, 2, 3, view_manager_mp_log);

mp_obj_t view_manager_mp_remove(mp_obj_t self_in, mp_obj_t view_name)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    const char *name = mp_obj_str_get_str(view_name);
    for (size_t i = 0; i < self->_view_count; i++)
    {
        if (!self->views[i])
            continue;
        if (strcmp(self->views[i]->name, name) == 0)
        {
            view_mp_obj_t *removed_view = self->views[i];

            // check if this view is in the stack and remove all instances
            for (size_t j = 0; j < self->_stack_depth; j++)
            {
                if (self->view_stack[j] == removed_view)
                {
                    // shift remaining items in the stack down
                    for (size_t k = j; k < self->_stack_depth - 1; k++)
                    {
                        self->view_stack[k] = self->view_stack[k + 1];
                    }
                    self->view_stack[self->_stack_depth - 1] = NULL;
                    j--; // recheck this index as it now has a new item
                }
            }

            // if this is the current view, clear it
            if (self->_current_view == removed_view)
            {
                view_manager_mp_set_scale(self, -1);
                if (is_valid_func(self->_current_view->stop))
                    mp_call_function_n_kw(self->_current_view->stop, 1, 0, (mp_obj_t[]){self->python_self});
                self->_current_view = NULL;
                view_manager_mp_clear(self_in);
                gc_collect();
            }

            // delete the view and shift array
            for (size_t j = i; j < self->_view_count - 1; j++)
            {
                self->views[j] = self->views[j + 1];
            }
            self->views[self->_view_count - 1] = NULL;
            break;
        }
    }
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_remove_obj, view_manager_mp_remove);

mp_obj_t view_manager_mp_reset_input(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    if (self->_input_manager != mp_const_none)
    {
        mp_obj_t reset_method = mp_load_attr(self->_input_manager, MP_QSTR_reset);
        mp_call_function_n_kw(reset_method, 0, 0, NULL);
    }
    self->_button = -1;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_reset_input_obj, view_manager_mp_reset_input);

mp_obj_t view_manager_mp_run(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    self->_button = input_mp_get_last_key();
    const bool touched = self->_button != -1;
    if (touched)
    {
        self->_input_time = (uint32_t)mp_hal_ticks_ms(); // returns mp_uint_t
        if (self->_low_power_mode)
        {
            mp_obj_t low_power_method = mp_load_attr(self->python_self, MP_QSTR_low_power_mode);
            mp_call_function_n_kw(low_power_method, 1, 0, (mp_obj_t[]){mp_const_false});
            self->_low_power_mode = false;
        }
    }
    if (self->_button == 80)
    {
        // home
        while (self->_stack_depth > 0)
        {
            if (self->_stack_depth == 1)
                view_manager_mp_back(4, (mp_obj_t[]){self_in, mp_const_true, mp_const_true, mp_const_true});
            else
                view_manager_mp_back(4, (mp_obj_t[]){self_in, mp_const_true, mp_const_false, mp_const_false});
        }
    }
    else if (self->_button == 87)
    {
        // button_f1 (screenshot)
        if (self->_draw != mp_const_none && self->_time != mp_const_none)
        {
            mp_obj_t screenshot_method = mp_load_attr(self->_draw, MP_QSTR_screenshot);
            mp_obj_t date = mp_load_attr(self->_time, MP_QSTR_date);
            const char *date_str = mp_obj_str_get_str(date);
            size_t filename_len = 14 + strlen(date_str) + 1;
            char *filename = (char *)m_malloc_maybe(filename_len);
            if (filename)
            {
                snprintf(filename, filename_len, "screenshot%s.bmp", date_str);
                mp_obj_t screenshot_args[1] = {mp_obj_new_str(filename, strlen(filename))};
                mp_call_function_n_kw(screenshot_method, 1, 0, screenshot_args);
                m_free(filename);
            }
        }
    }
    if (self->_thread_manager != mp_const_none)
    {
        mp_obj_t run_method = mp_load_attr(self->_thread_manager, MP_QSTR_run);
        mp_obj_t did_run = mp_call_function_n_kw(run_method, 0, 0, NULL);
        if (mp_obj_is_true(did_run) && self->_log != mp_const_none)
        {
            // log
            mp_obj_t outgoing_str = mp_load_attr(self->_thread_manager, MP_QSTR__outgoing);
            view_manager_mp_log(2, (mp_obj_t[]){self_in, outgoing_str});
        }
    }
    if (self->_current_view != NULL && is_valid_func(self->_current_view->run))
    {
        mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : self_in};
        mp_call_function_n_kw(self->_current_view->run, 1, 0, call_args);
    }
    if (self->_button != -1)
    {
        self->_button = -1;
        input_mp_was_capitalized = false;
    }
    else if (self->low_power_mode_allowed && !self->_low_power_mode && self->_input_time != 0 && mp_hal_ticks_ms() - self->_input_time > self->_input_timeout)
    {
        mp_obj_t low_power_method = mp_load_attr(self->python_self, MP_QSTR_low_power_mode);
        mp_call_function_n_kw(low_power_method, 1, 0, (mp_obj_t[]){mp_const_true});
        self->_low_power_mode = true;
    }
    return self->_active ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_run_obj, view_manager_mp_run);

mp_obj_t view_manager_mp_switch_to(size_t n_args, const mp_obj_t *args)
{
    // arguments: self, view_name (str), clear_stack (bool - optional), push_view (bool - optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self || n_args < 2 || n_args > 4)
        return mp_const_none;

    const char *view_name = mp_obj_str_get_str(args[1]);
    view_mp_obj_t *view = NULL;
    for (size_t i = 0; i < VIEW_MANAGER_MAX_VIEWS; i++)
    {
        if (self->views[i] != NULL && strcmp(view_name, self->views[i]->name) == 0)
        {
            view = self->views[i];
            break;
        }
    }
    if (view == NULL)
    {
        char *message = (char *)m_malloc_maybe(128);
        if (message)
        {
            sprintf(message, "ViewManager: View '%s' not found or is None.", mp_obj_str_get_str(args[1]));
            view_manager_mp_log(3, (mp_obj_t[]){args[0], mp_obj_new_str(message, strlen(message)), mp_obj_new_int(2)});
            m_free(message);
        }
        return mp_const_none;
    }

    bool clear_stack = false;
    bool push_view = true;
    if (n_args >= 3)
        clear_stack = mp_obj_is_true(args[2]);
    if (n_args == 4)
        push_view = mp_obj_is_true(args[3]);

    // push current view to stack before switching
    if (self->_current_view != NULL)
    {
        if (clear_stack)
            view_manager_mp_clear_stack(args[0]);
        if (push_view && self->_current_view != NULL && self->_stack_depth < VIEW_MANAGER_MAX_STACK)
        {
            self->view_stack[self->_stack_depth++] = self->_current_view;
        }
        view_manager_mp_set_scale(self, -1);
        if (is_valid_func(self->_current_view->stop))
            mp_call_function_n_kw(self->_current_view->stop, 1, 0, (mp_obj_t[]){self->python_self != mp_const_none ? self->python_self : args[0]});
        view_manager_mp_clear(args[0]);
        gc_collect();
    }

    self->_current_view = view;
    if (is_valid_func(self->_current_view->start))
    {
        const int device_id = self->_current_view->device_id;
        if (device_id != -1)
            view_manager_mp_set_scale(self, device_id);
        mp_obj_t did_start = mp_call_function_n_kw(self->_current_view->start, 1, 0, (mp_obj_t[]){self->python_self != mp_const_none ? self->python_self : args[0]});
        if (!mp_obj_is_true(did_start))
            view_manager_mp_back(1, (mp_obj_t[]){args[0]});
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(view_manager_mp_switch_to_obj, 2, 4, view_manager_mp_switch_to);

static const mp_rom_map_elem_t view_manager_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_set_active), MP_ROM_PTR(&view_manager_mp_set_active_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_background_color), MP_ROM_PTR(&view_manager_mp_set_background_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_button), MP_ROM_PTR(&view_manager_mp_set_button_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_current_view), MP_ROM_PTR(&view_manager_mp_set_current_view_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_draw), MP_ROM_PTR(&view_manager_mp_set_draw_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_foreground_color), MP_ROM_PTR(&view_manager_mp_set_foreground_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_input_manager), MP_ROM_PTR(&view_manager_mp_set_input_manager_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_input_timeout), MP_ROM_PTR(&view_manager_mp_set_input_timeout_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_keyboard), MP_ROM_PTR(&view_manager_mp_set_keyboard_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_log), MP_ROM_PTR(&view_manager_mp_set_log_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_low_power_mode_allowed), MP_ROM_PTR(&view_manager_mp_set_low_power_mode_allowed_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_selected_color), MP_ROM_PTR(&view_manager_mp_set_selected_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_stack_depth), MP_ROM_PTR(&view_manager_mp_set_stack_depth_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_thread_manager), MP_ROM_PTR(&view_manager_mp_set_thread_manager_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_time), MP_ROM_PTR(&view_manager_mp_set_time_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_count), MP_ROM_PTR(&view_manager_mp_set_view_count_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_self), MP_ROM_PTR(&view_manager_mp_set_self_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_views), MP_ROM_PTR(&view_manager_mp_set_views_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_stack), MP_ROM_PTR(&view_manager_mp_set_view_stack_obj)},
    //
    {MP_ROM_QSTR(MP_QSTR_add), MP_ROM_PTR(&view_manager_mp_add_obj)},
    {MP_ROM_QSTR(MP_QSTR_back), MP_ROM_PTR(&view_manager_mp_back_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&view_manager_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_stack), MP_ROM_PTR(&view_manager_mp_clear_stack_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_views), MP_ROM_PTR(&view_manager_mp_clear_views_obj)},
    {MP_ROM_QSTR(MP_QSTR_collect), MP_ROM_PTR(&view_manager_mp_collect_obj)},
    {MP_ROM_QSTR(MP_QSTR_log), MP_ROM_PTR(&view_manager_mp_log_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_view), MP_ROM_PTR(&view_manager_mp_get_view_obj)},
    {MP_ROM_QSTR(MP_QSTR_remove), MP_ROM_PTR(&view_manager_mp_remove_obj)},
    {MP_ROM_QSTR(MP_QSTR_reset_input), MP_ROM_PTR(&view_manager_mp_reset_input_obj)},
    {MP_ROM_QSTR(MP_QSTR_run), MP_ROM_PTR(&view_manager_mp_run_obj)},
    {MP_ROM_QSTR(MP_QSTR_switch_to), MP_ROM_PTR(&view_manager_mp_switch_to_obj)},
    //
    {MP_ROM_QSTR(MP_QSTR_MAX_VIEWS), MP_ROM_INT(VIEW_MANAGER_MAX_VIEWS)},
    {MP_ROM_QSTR(MP_QSTR_MAX_STACK_SIZE), MP_ROM_INT(VIEW_MANAGER_MAX_STACK)},
    {MP_ROM_QSTR(MP_QSTR_FREQ_DEFAULT), MP_ROM_INT(VIEW_MANAGER_FREQ_DEFAULT)},
    {MP_ROM_QSTR(MP_QSTR_FREQ_RP2040), MP_ROM_INT(VIEW_MANAGER_FREQ_RP2040)},
    {MP_ROM_QSTR(MP_QSTR_FREQ_RP2350), MP_ROM_INT(VIEW_MANAGER_FREQ_RP2350)},
    {MP_ROM_QSTR(MP_QSTR_FREQ_PIMORONI), MP_ROM_INT(VIEW_MANAGER_FREQ_PIMORONI)},
};
static MP_DEFINE_CONST_DICT(view_manager_mp_locals_dict, view_manager_mp_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    view_manager_mp_type,
    MP_QSTR_ViewManager,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, view_manager_mp_print,
    make_new, view_manager_mp_make_new,
    attr, view_manager_mp_attr,
    locals_dict, &view_manager_mp_locals_dict);

static const mp_rom_map_elem_t view_manager_mp_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_view_manager)},
    {MP_ROM_QSTR(MP_QSTR_ViewManager), MP_ROM_PTR(&view_manager_mp_type)},
};
static MP_DEFINE_CONST_DICT(view_manager_mp_globals, view_manager_mp_globals_table);

const mp_obj_module_t view_manager_mp_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&view_manager_mp_globals,
};

MP_REGISTER_MODULE(MP_QSTR_view_manager, view_manager_mp_module);