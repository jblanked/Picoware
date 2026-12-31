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

#include <stdio.h>
#include "py/runtime.h"
#include "py/obj.h"
#include "py/objarray.h"
#include "py/mphal.h"

    mp_obj_t micropython_load_module(const char *python_path, const qstr class, mp_obj_t *args, size_t n_args);
    void micropython_unload_module(mp_obj_t module);

#ifdef __cplusplus
}
#endif