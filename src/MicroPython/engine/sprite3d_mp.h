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
#include "triangle3d_mp.h"
#include "engine_mp.h"

    typedef struct
    {
        mp_obj_base_t base;
        void *context; // Sprite3D* in C++
        bool freed;
        mp_obj_t position_obj;
        bool owned;
    } sprite3d_mp_obj_t;

    extern const mp_obj_type_t sprite3d_mp_type;

    mp_obj_t sprite3d_mp_init(void *context, bool psramAllowed = true, bool useStorage = false);
    void sprite3d_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);
    mp_obj_t sprite3d_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_del(mp_obj_t self_in);
    void sprite3d_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination);

    mp_obj_t sprite3d_mp_add_triangle(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_get_triangle(mp_obj_t self_in, mp_obj_t index_obj);
    mp_obj_t sprite3d_mp_update_triangle(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_clear(mp_obj_t self_in);
    mp_obj_t sprite3d_mp_clear_triangles(mp_obj_t self_in);
    mp_obj_t sprite3d_mp_create_humanoid(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_tree(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_house(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_pillar(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_wall(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_cube(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_cylinder(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_sphere(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_create_triangular_prism(size_t n_args, const mp_obj_t *args);

    mp_obj_t sprite3d_mp_initialize_as_house(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_initialize_as_humanoid(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_initialize_as_pillar(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_initialize_as_tree(size_t n_args, const mp_obj_t *args);

    mp_obj_t sprite3d_mp_set_depth_sort_enabled(mp_obj_t self_in, mp_obj_t enabled_obj);
    mp_obj_t sprite3d_mp_set_position(mp_obj_t self_in, mp_obj_t position_obj);
    mp_obj_t sprite3d_mp_position_set(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_set_rotation_y(mp_obj_t self_in, mp_obj_t rotation_obj);
    mp_obj_t sprite3d_mp_set_scale(mp_obj_t self_in, mp_obj_t scale_obj);
    mp_obj_t sprite3d_mp_set_active(mp_obj_t self_in, mp_obj_t active_obj);
    mp_obj_t sprite3d_mp_set_wireframe(mp_obj_t self_in, mp_obj_t wireframe_obj);

    mp_obj_t sprite3d_mp_from_texture_path(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_from_path(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_from_uv_path(mp_obj_t self_in, mp_obj_t path_obj);
    mp_obj_t sprite3d_mp_to_path(mp_obj_t self_in, mp_obj_t path_obj);
    mp_obj_t sprite3d_mp_bake_transform(mp_obj_t self_in);

    mp_obj_t sprite3d_mp_reserve_triangles(mp_obj_t self_in, mp_obj_t count_in);

    mp_obj_t sprite3d_mp_get_texture(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_get_triangle_uvs(mp_obj_t self_in, mp_obj_t index_obj);

    mp_obj_t sprite3d_mp_share_storage_file(mp_obj_t self_in, mp_obj_t source_in);
    mp_obj_t sprite3d_mp_open_storage(size_t n_args, const mp_obj_t *args);
    mp_obj_t sprite3d_mp_share_texture(mp_obj_t self_in, mp_obj_t source_in);

#ifdef __cplusplus
}
#endif