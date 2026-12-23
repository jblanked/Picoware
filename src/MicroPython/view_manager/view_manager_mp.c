#include "view_manager_mp.h"
#include "../lcd/lcd_config.h"
#include "py/gc.h"
#include LCD_INCLUDE
#include "../input/input_mp.h"
#include <stdio.h>

mp_obj_t view_manager_global = MP_OBJ_NULL;
static bool view_manager_constructing = false;

static void view_manager_mp_view_stack_update(view_manager_mp_obj_t *self, mp_obj_t view, size_t i)
{
    size_t num_stack_entries;
    mp_obj_t *stack_entry_items;
    mp_obj_list_get(self->view_stack, &num_stack_entries, &stack_entry_items);
    if (i < num_stack_entries)
        stack_entry_items[i] = view;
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
        self->_current_view = view;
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

mp_obj_t view_manager_mp_add(size_t n_args, const mp_obj_t *args)
{
    // arguments: self, view, switch_to (bool - optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self || n_args < 2 || n_args > 3 || self->_view_count >= VIEW_MANAGER_MAX_VIEWS)
        return mp_const_false;
    mp_obj_t view_to_add = args[1];
    size_t num_views;
    mp_obj_t *view_items;
    mp_obj_list_get(self->views, &num_views, &view_items);
    view_items[self->_view_count] = view_to_add;
    self->_view_count++;
    if (n_args == 3 && mp_obj_is_true(args[2]))
    {
        // call switch_to method with the view's name
        mp_obj_t switch_to_args[2] = {args[0], mp_load_attr(view_to_add, MP_QSTR_name)};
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
        mp_obj_t view_to_remove = mp_const_none;

        // mark current view for removal if requested
        if (self->_current_view != mp_const_none && remove_current_view)
            view_to_remove = self->_current_view;

        // stop current view if it exists
        if (self->_current_view != mp_const_none)
        {
            mp_obj_t stop_method = mp_load_attr(self->_current_view, MP_QSTR_stop);
            mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : args[0]};
            mp_call_function_n_kw(stop_method, 1, 0, call_args);
            if (should_clear)
                view_manager_mp_clear(args[0]);
        }

        // pop from stack and set as current view
        self->_stack_depth--;
        size_t num_stack_entries;
        mp_obj_t *stack_entry_items;
        mp_obj_list_get(self->view_stack, &num_stack_entries, &stack_entry_items);
        self->_current_view = stack_entry_items[self->_stack_depth];
        stack_entry_items[self->_stack_depth] = mp_const_none;

        // start the previous view if requested
        if (self->_current_view != mp_const_none && should_start)
        {
            mp_obj_t start_method = mp_load_attr(self->_current_view, MP_QSTR_start);
            mp_obj_t call_args[1] = {self->python_self != mp_const_none ? self->python_self : args[0]};
            mp_obj_t is_started = mp_call_function_n_kw(start_method, 1, 0, call_args);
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
        if (view_to_remove != mp_const_none)
        {
            // find and remove the view from the views array
            size_t num_view_entries;
            mp_obj_t *view_entry_items;
            mp_obj_list_get(self->views, &num_view_entries, &view_entry_items);
            for (size_t i = 0; i < num_view_entries; i++)
            {
                if (view_entry_items[i] == view_to_remove)
                {
                    // remove any remaining instances from the stack
                    for (size_t j = 0; j < num_stack_entries; j++)
                    {
                        if (stack_entry_items[j] == view_to_remove)
                        {
                            // shift remaining stack entries down
                            for (size_t k = j; k < num_stack_entries - 1; k++)
                            {
                                stack_entry_items[k] = stack_entry_items[k + 1];
                            }
                            num_stack_entries--;
                            self->_stack_depth--;
                            j--; // check this index again after shifting
                        }
                    }

                    // remove the views array
                    for (size_t k = i; k < num_view_entries - 1; k++)
                    {
                        view_entry_items[k] = view_entry_items[k + 1];
                    }
                    view_entry_items[num_view_entries - 1] = mp_const_none;
                    num_view_entries--;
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

mp_obj_t view_manager_mp_remove(mp_obj_t self_in, mp_obj_t view_name)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return mp_const_none;
    size_t num_views;
    mp_obj_t *view_items;
    mp_obj_list_get(self->views, &num_views, &view_items);
    for (size_t i = 0; i < num_views; i++)
    {
        if (view_items[i] == mp_const_none)
            continue;
        mp_obj_t name = mp_load_attr(view_items[i], MP_QSTR_name);
        if (strcmp(mp_obj_str_get_str(name), mp_obj_str_get_str(view_name)) == 0)
        {
            mp_obj_t removed_view = view_items[i];

            // check if this view is in the stack and remove all instances
            size_t stack_size;
            mp_obj_t *stack_items;
            mp_obj_list_get(self->view_stack, &stack_size, &stack_items);
            for (size_t j = 0; j < stack_size; j++)
            {
                if (stack_items[j] == removed_view)
                {
                    // shift remaining items in the stack down
                    for (size_t k = j; k < stack_size - 1; k++)
                    {
                        stack_items[k] = stack_items[k + 1];
                    }
                    stack_items[stack_size - 1] = mp_const_none;
                    stack_size--;
                    self->_stack_depth--;
                    j--; // recheck this index as it now has a new item
                }
            }

            // if this is the current view, clear it
            if (self->_current_view == removed_view)
            {
                mp_obj_t stop_method = mp_load_attr(removed_view, MP_QSTR_stop);
                mp_call_function_n_kw(stop_method, 1, 0, (mp_obj_t[]){self->python_self});
                self->_current_view = mp_const_none;
                view_manager_mp_clear(self_in);
            }

            // delete the view and shift array
            for (size_t j = i; j < num_views - 1; j++)
            {
                view_items[j] = view_items[j + 1];
            }
            view_items[num_views - 1] = mp_const_none;
            self->_view_count--;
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

mp_obj_t view_manager_mp_switch_to(size_t n_args, const mp_obj_t *args)
{
    // arguments: self, view_name (str), clear_stack (bool - optional), push_view (bool - optional)
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (!self || n_args < 2 || n_args > 4)
        return mp_const_none;

    mp_obj_t view = view_manager_mp_get_view(args[0], args[1]);
    if (view == mp_const_none)
    {
        //  self.log("ViewManager: View '%s' not found or is None." % view_name, 2)
        return mp_const_none;
    }

    bool clear_stack = false;
    bool push_view = true;
    if (n_args >= 3)
        clear_stack = mp_obj_is_true(args[2]);
    if (n_args == 4)
        push_view = mp_obj_is_true(args[3]);

    // push current view to stack before switching
    if (self->_current_view != mp_const_none)
    {
        if (clear_stack)
            view_manager_mp_clear_stack(args[0]);
        if (push_view && self->_current_view != mp_const_none && self->_stack_depth < VIEW_MANAGER_MAX_STACK)
        {
            view_manager_mp_view_stack_update(self, self->_current_view, self->_stack_depth++);
        }
        mp_obj_t stop_method = mp_load_attr(self->_current_view, MP_QSTR_stop);
        mp_call_function_n_kw(stop_method, 1, 0, (mp_obj_t[]){self->python_self});
        view_manager_mp_clear(args[0]);
    }

    self->_current_view = view;
    mp_obj_t start_method = mp_load_attr(self->_current_view, MP_QSTR_start);
    mp_obj_t did_start = mp_call_function_n_kw(start_method, 1, 0, (mp_obj_t[]){self->python_self});
    if (!mp_obj_is_true(did_start))
        view_manager_mp_back(1, (mp_obj_t[]){args[0]});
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
    {MP_ROM_QSTR(MP_QSTR_add), MP_ROM_PTR(&view_manager_mp_add_obj)},
    {MP_ROM_QSTR(MP_QSTR_back), MP_ROM_PTR(&view_manager_mp_back_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&view_manager_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_stack), MP_ROM_PTR(&view_manager_mp_clear_stack_obj)},
    {MP_ROM_QSTR(MP_QSTR_collect), MP_ROM_PTR(&view_manager_mp_collect_obj)},
    {MP_ROM_QSTR(MP_QSTR_log), MP_ROM_PTR(&view_manager_mp_log_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_view), MP_ROM_PTR(&view_manager_mp_get_view_obj)},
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