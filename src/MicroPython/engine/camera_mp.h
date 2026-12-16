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
#include "engine_mp.h"

    typedef struct camera_mp_obj_t
    {
        mp_obj_base_t base;
        void *context; // Camera* in C++
        bool freed;
        mp_obj_t position_obj;
        mp_obj_t direction_obj;
        mp_obj_t plane_obj;
        bool owned;
    } camera_mp_obj_t;

    extern const mp_obj_type_t camera_mp_type;

    void camera_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);
    mp_obj_t camera_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);
    mp_obj_t camera_mp_del(mp_obj_t self_in);
    void camera_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination);

    mp_obj_t camera_mp_set_position(mp_obj_t self_in, mp_obj_t position_obj);
    mp_obj_t camera_mp_set_direction(mp_obj_t self_in, mp_obj_t direction_obj);
    mp_obj_t camera_mp_set_plane(mp_obj_t self_in, mp_obj_t plane_obj);
    mp_obj_t camera_mp_set_height(mp_obj_t self_in, mp_obj_t height_obj);
    mp_obj_t camera_mp_set_distance(mp_obj_t self_in, mp_obj_t distance_obj);
    mp_obj_t camera_mp_set_perspective(mp_obj_t self_in, mp_obj_t perspective_obj);

    mp_obj_t camera_mp_position_set(size_t n_args, const mp_obj_t *args);
    mp_obj_t camera_mp_direction_set(size_t n_args, const mp_obj_t *args);
    mp_obj_t camera_mp_plane_set(size_t n_args, const mp_obj_t *args);

#ifdef __cplusplus
}
#endif