/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/

#pragma once
#define VIEW_MANAGER_MAX_VIEWS 10
#define VIEW_MANAGER_MAX_STACK 10
#define VIEW_MANAGER_FREQ_DEFAULT 200000000
#define VIEW_MANAGER_FREQ_RP2040 200000000 // was 210 but users had issues
#define VIEW_MANAGER_FREQ_RP2350 240000000
#define VIEW_MANAGER_FREQ_PIMORONI 210000000

#ifdef __cplusplus
extern "C"
{
#endif

#include "py/runtime.h"
#include "py/obj.h"
#include "py/objarray.h"
#include "py/mphal.h"
#include "../view/view_mp.h"
#include "../input/input_mp.h"

    typedef struct
    {
        mp_obj_base_t base;
        bool _active;
        bool _view_stopped; // Back can restore a history entry without starting it.
        uint16_t _background_color;
        int _button;
        view_mp_obj_t *_current_view; // View
        mp_obj_t _draw;
        uint16_t _foreground_color;
        uint32_t _input_time;
        uint32_t _input_timeout;
        mp_obj_t _input_manager;
        mp_obj_t _keyboard;
        mp_obj_t _log;
        bool _low_power_mode;
        bool low_power_mode_allowed;
        uint16_t _selected_color;
        uint8_t _stack_depth;
        mp_obj_t _time;
        uint8_t _view_count;
        view_mp_obj_t *views[VIEW_MANAGER_MAX_VIEWS];      // array
        view_mp_obj_t *view_stack[VIEW_MANAGER_MAX_STACK]; // array
        mp_obj_t _thread_manager;
        mp_obj_t python_self; // Python subclass instance, when constructed from Python
    } view_manager_mp_obj_t;

    extern const mp_obj_type_t view_manager_mp_type;
    extern mp_obj_t view_manager_global;

    void view_manager_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);
    mp_obj_t view_manager_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);
    mp_obj_t view_manager_mp_del(mp_obj_t self_in);
    void view_manager_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination);

    mp_obj_t view_manager_mp_set_active(mp_obj_t self_in, mp_obj_t active);
    mp_obj_t view_manager_mp_set_background_color(mp_obj_t self_in, mp_obj_t color);
    mp_obj_t view_manager_mp_set_button(mp_obj_t self_in, mp_obj_t button);
    mp_obj_t view_manager_mp_set_draw(mp_obj_t self_in, mp_obj_t draw);
    mp_obj_t view_manager_mp_set_foreground_color(mp_obj_t self_in, mp_obj_t color);
    mp_obj_t view_manager_mp_set_current_view(mp_obj_t self_in, mp_obj_t view);
    mp_obj_t view_manager_mp_set_input_manager(mp_obj_t self_in, mp_obj_t input_manager);
    mp_obj_t view_manager_mp_set_input_timeout(mp_obj_t self_in, mp_obj_t timeout);
    mp_obj_t view_manager_mp_set_keyboard(mp_obj_t self_in, mp_obj_t keyboard);
    mp_obj_t view_manager_mp_set_log(mp_obj_t self_in, mp_obj_t log);
    mp_obj_t view_manager_mp_set_low_power_mode_allowed(mp_obj_t self_in, mp_obj_t allowed);
    mp_obj_t view_manager_mp_set_selected_color(mp_obj_t self_in, mp_obj_t color);
    mp_obj_t view_manager_mp_set_stack_depth(mp_obj_t self_in, mp_obj_t depth);
    mp_obj_t view_manager_mp_set_thread_manager(mp_obj_t self_in, mp_obj_t thread_manager);
    mp_obj_t view_manager_mp_set_time(mp_obj_t self_in, mp_obj_t time);
    mp_obj_t view_manager_mp_set_view_count(mp_obj_t self_in, mp_obj_t count);
    mp_obj_t view_manager_mp_set_self(mp_obj_t self_in, mp_obj_t self_obj);
    mp_obj_t view_manager_mp_set_views(mp_obj_t self_in, mp_obj_t views);
    mp_obj_t view_manager_mp_set_view_stack(mp_obj_t self_in, mp_obj_t view_stack);

    mp_obj_t view_manager_mp_add(size_t n_args, const mp_obj_t *args);
    mp_obj_t view_manager_mp_back(size_t n_args, const mp_obj_t *args, mp_map_t *kw_args);
    mp_obj_t view_manager_mp_clear(mp_obj_t self_in);
    mp_obj_t view_manager_mp_clear_stack(mp_obj_t self_in);
    mp_obj_t view_manager_mp_clear_views(mp_obj_t self_in);
    mp_obj_t view_manager_mp_collect(mp_obj_t self_in);
    mp_obj_t view_manager_mp_get_view(mp_obj_t self_in, mp_obj_t view_name);
    mp_obj_t view_manager_mp_log(size_t n_args, const mp_obj_t *args);
    mp_obj_t view_manager_mp_remove(mp_obj_t self_in, mp_obj_t view_name);
    mp_obj_t view_manager_mp_reset_input(mp_obj_t self_in);
    mp_obj_t view_manager_mp_run(mp_obj_t self_in);
    mp_obj_t view_manager_mp_switch_to(size_t n_args, const mp_obj_t *args);

#ifdef __cplusplus
}
#endif