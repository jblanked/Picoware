#include "view_manager_mp.h"
#include "../lcd/lcd_config.h"
#include "py/gc.h"
#include LCD_INCLUDE
#include "../input/input_mp.h"
#include <stdio.h>

mp_obj_t view_manager_global = MP_OBJ_NULL;
static bool view_manager_constructing = false;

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
    self->_start_skipped = false;
    self->_background_color = 0x0000;
    self->_button = -1;
    self->_foreground_color = 0xFFFF;
    self->_current_view = mp_const_none;
    self->_draw = mp_const_none;
    self->_input_manager = mp_const_none;
    self->_input_time = 0;
    self->_keyboard = mp_const_none;
    self->_log = mp_const_none;
    self->_selected_color = 0x001F;
    self->_stack_depth = 0;
    self->_time = mp_const_none;
    self->_thread_manager = mp_const_none;
    self->_view_count = 0;
    mp_obj_t view_items[10];
    for (size_t i = 0; i < 10; i++)
        view_items[i] = mp_const_none;
    self->views = mp_obj_new_list(10, view_items);
    self->view_stack = mp_obj_new_list(10, view_items);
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
        self->_current_view = mp_const_none;
        self->_draw = mp_const_none;
        self->_input_time = 0;
        self->_input_manager = mp_const_none;
        self->_keyboard = mp_const_none;
        self->_log = mp_const_none;
        self->_stack_depth = 0;
        self->_time = mp_const_none;
        self->_thread_manager = mp_const_none;
        self->_view_count = 0;
        self->views = mp_const_none;
        self->view_stack = mp_const_none;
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
            destination[0] = self->_current_view;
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
        case MP_QSTR__keyboard:
        case MP_QSTR_keyboard:
            destination[0] = self->_keyboard;
            break;
        case MP_QSTR__log:
        case MP_QSTR_log:
            destination[0] = self->_log;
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
            destination[0] = self->views;
            break;
        case MP_QSTR_view_stack:
            destination[0] = self->view_stack;
            break;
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
    {
        self->_current_view = view;
        self->_start_skipped = false;
    }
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
    if (self)
        self->views = views;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_views_obj, view_manager_mp_set_views);

mp_obj_t view_manager_mp_set_view_stack(mp_obj_t self_in, mp_obj_t view_stack)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->view_stack = view_stack;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_view_stack_obj, view_manager_mp_set_view_stack);

static mp_obj_t view_manager_back(mp_obj_t self_in, bool remove_current_view, bool should_clear, bool should_start)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self->_stack_depth > 0)
    {
        mp_obj_t view_to_remove = mp_const_none;

        // mark current view for removal if requested
        if (self->_current_view != mp_const_none && remove_current_view)
            view_to_remove = self->_current_view;

        // A parent skipped during Home was stopped when its child opened.
        // A failed start, on the other hand, may still need cleanup.
        if (self->_current_view != mp_const_none)
        {
            if (!self->_start_skipped)
            {
                mp_obj_t stop_method = mp_load_attr(self->_current_view, MP_QSTR_stop);
                mp_call_function_1(stop_method, self->python_self != mp_const_none ? self->python_self : self_in);
            }
            if (should_clear)
                view_manager_mp_clear(self_in);
        }

        // pop from stack and set as current view
        size_t stack_length;
        mp_obj_t *stack_entry_items;
        mp_obj_list_get(self->view_stack, &stack_length, &stack_entry_items);
        if (self->_stack_depth == 0 || self->_stack_depth > stack_length)
            mp_raise_msg(&mp_type_IndexError, MP_ERROR_TEXT("invalid view stack depth"));
        self->_stack_depth--;
        self->_current_view = stack_entry_items[self->_stack_depth];
        stack_entry_items[self->_stack_depth] = mp_const_none;
        self->_start_skipped = !should_start;

        // Release the outgoing slot before a failed restart can fall back again.
        // A repeated view may also be the destination or the root of the stack.
        if (view_to_remove != mp_const_none && view_to_remove != self->_current_view &&
            (self->_stack_depth == 0 || stack_entry_items[0] != view_to_remove))
        {
            // The lists have fixed capacity. Only their active prefixes hold views.
            size_t views_length;
            mp_obj_t *views;
            mp_obj_list_get(self->views, &views_length, &views);
            if (self->_view_count > views_length)
                mp_raise_msg(&mp_type_IndexError, MP_ERROR_TEXT("invalid view count"));

            for (size_t i = 0; i < self->_view_count; i++)
            {
                if (views[i] != view_to_remove)
                    continue;

                size_t kept = 0;
                for (size_t j = 0; j < self->_stack_depth; j++)
                {
                    if (stack_entry_items[j] != view_to_remove)
                        stack_entry_items[kept++] = stack_entry_items[j];
                }
                while (self->_stack_depth > kept)
                    stack_entry_items[--self->_stack_depth] = mp_const_none;

                for (size_t j = i + 1; j < self->_view_count; j++)
                    views[j - 1] = views[j];
                views[--self->_view_count] = mp_const_none;
                break;
            }
        }

        // start the previous view if requested
        if (self->_current_view != mp_const_none && should_start)
        {
            mp_obj_t start_method = mp_load_attr(self->_current_view, MP_QSTR_start);
            mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : self_in};
            mp_obj_t is_started = mp_call_function_n_kw(start_method, 1, 0, call_args);
            if (!mp_obj_is_true(is_started))
            {
                // If the previous view fails to start, try going back again
                return view_manager_back(self_in, false, should_clear, should_start);
            }
        }
    }
    return mp_const_none;
}

mp_obj_t view_manager_mp_back(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args)
{
    enum { ARG_remove_current_view, ARG_should_clear, ARG_should_start };
    static const mp_arg_t allowed_args[] = {
        {MP_QSTR_remove_current_view, MP_ARG_BOOL, {.u_bool = true}},
        {MP_QSTR_should_clear, MP_ARG_BOOL, {.u_bool = true}},
        {MP_QSTR_should_start, MP_ARG_BOOL, {.u_bool = true}},
    };
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args - 1, pos_args + 1, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);
    return view_manager_back(pos_args[0], args[ARG_remove_current_view].u_bool,
                             args[ARG_should_clear].u_bool, args[ARG_should_start].u_bool);
}
static MP_DEFINE_CONST_FUN_OBJ_KW(view_manager_mp_back_obj, 1, view_manager_mp_back);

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
    if (self)
    {
        size_t length = mp_obj_get_int(mp_obj_len(self->view_stack));
        for (size_t i = 0; i < length; ++i)
        {
            mp_obj_subscr(self->view_stack, MP_OBJ_NEW_SMALL_INT(i), mp_const_none);
        }
        self->_stack_depth = 0;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_stack_obj, view_manager_mp_clear_stack);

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
        mp_obj_t item;
        mp_obj_iter_buf_t iter_buf;
        mp_obj_t iterable = mp_getiter(self->views, &iter_buf);
        while ((item = mp_iternext(iterable)) != MP_OBJ_STOP_ITERATION)
        {
            if (item == mp_const_none)
                continue;
            mp_obj_t name = mp_load_attr(item, MP_QSTR_name);
            if (strcmp(mp_obj_str_get_str(name), mp_obj_str_get_str(view_name)) == 0)
            {
                return item;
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
    }
    if (self->_button == 80)
    {
        // home
        while (self->_stack_depth > 0)
        {
            const bool last = self->_stack_depth == 1;
            view_manager_back(self_in, true, last, last);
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
    if (self->_current_view != mp_const_none)
    {
        mp_obj_t run_method = mp_load_attr(self->_current_view, MP_QSTR_run);
        mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : self_in};
        mp_call_function_n_kw(run_method, 1, 0, call_args);
    }
    if (self->_button != -1)
    {
        self->_button = -1;
        input_mp_was_capitalized = false;
    }
    return self->_active ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_run_obj, view_manager_mp_run);

static const mp_rom_map_elem_t view_manager_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_set_active), MP_ROM_PTR(&view_manager_mp_set_active_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_background_color), MP_ROM_PTR(&view_manager_mp_set_background_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_button), MP_ROM_PTR(&view_manager_mp_set_button_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_current_view), MP_ROM_PTR(&view_manager_mp_set_current_view_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_draw), MP_ROM_PTR(&view_manager_mp_set_draw_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_foreground_color), MP_ROM_PTR(&view_manager_mp_set_foreground_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_input_manager), MP_ROM_PTR(&view_manager_mp_set_input_manager_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_keyboard), MP_ROM_PTR(&view_manager_mp_set_keyboard_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_log), MP_ROM_PTR(&view_manager_mp_set_log_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_selected_color), MP_ROM_PTR(&view_manager_mp_set_selected_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_stack_depth), MP_ROM_PTR(&view_manager_mp_set_stack_depth_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_thread_manager), MP_ROM_PTR(&view_manager_mp_set_thread_manager_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_time), MP_ROM_PTR(&view_manager_mp_set_time_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_count), MP_ROM_PTR(&view_manager_mp_set_view_count_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_self), MP_ROM_PTR(&view_manager_mp_set_self_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_views), MP_ROM_PTR(&view_manager_mp_set_views_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_stack), MP_ROM_PTR(&view_manager_mp_set_view_stack_obj)},
    //
    {MP_ROM_QSTR(MP_QSTR_back), MP_ROM_PTR(&view_manager_mp_back_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&view_manager_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_stack), MP_ROM_PTR(&view_manager_mp_clear_stack_obj)},
    {MP_ROM_QSTR(MP_QSTR_collect), MP_ROM_PTR(&view_manager_mp_collect_obj)},
    {MP_ROM_QSTR(MP_QSTR_log), MP_ROM_PTR(&view_manager_mp_log_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_view), MP_ROM_PTR(&view_manager_mp_get_view_obj)},
    {MP_ROM_QSTR(MP_QSTR_run), MP_ROM_PTR(&view_manager_mp_run_obj)},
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