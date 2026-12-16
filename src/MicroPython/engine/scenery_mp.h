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

    typedef struct
    {
        mp_obj_base_t base;
        void *context; // Scenery* in C++
        bool freed;
        mp_obj_t draw; // callback
        bool owned;
    } scenery_mp_obj_t;

    extern const mp_obj_type_t scenery_mp_type;

    mp_obj_t scenery_mp_init(void *context);

    void scenery_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);
    mp_obj_t scenery_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);
    mp_obj_t scenery_mp_del(mp_obj_t self_in);
    void scenery_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination);

    mp_obj_t scenery_mp_add(size_t n_args, const mp_obj_t *args);
    mp_obj_t scenery_mp_clear(mp_obj_t self_in);
    mp_obj_t scenery_mp_release(mp_obj_t self_in);
    mp_obj_t scenery_mp_reserve(mp_obj_t self_in, mp_obj_t count);
    mp_obj_t scenery_mp_set_draw(mp_obj_t self_in, mp_obj_t callback);

#ifdef __cplusplus
}
#endif