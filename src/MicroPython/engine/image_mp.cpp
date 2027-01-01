#include "image_mp.h"
#include "pico-game-engine/engine/image.hpp"

static inline Image *image_get_context(image_mp_obj_t *self)
{
    return static_cast<Image *>(self->context);
}

void image_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    image_mp_obj_t *self = static_cast<image_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Image *ctx = image_get_context(self);
    mp_print_str(print, "Image(size=(");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->size.x), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->size.y), PRINT_REPR);
    mp_print_str(print, ")");
}

mp_obj_t image_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // Arguments: size (Vector), is_8bit (bool), data (optional), path (optional), mask (optional), psram_address (optional), psram_mask_address (optional)
    mp_arg_check_num(n_args, n_kw, 2, 7, true);
    image_mp_obj_t *self = mp_obj_malloc_with_finaliser(image_mp_obj_t, &image_mp_type);
    self->base.type = &image_mp_type;
    self->context = nullptr;
    self->freed = true;
    self->size_obj = MP_OBJ_NULL;

    // Extract constructor arguments (handles Python subclass wrappers)
    vector_mp_obj_t *size_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[0]));
    if (!size_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for size"));
    Vector size(size_vec->x, size_vec->y, size_vec->z, size_vec->integer);
    self->size_obj = vector_mp_init(size_vec->x, size_vec->y, size_vec->z, size_vec->integer);
    bool is_8bit = mp_obj_is_true(args[1]);
    mp_buffer_info_t data_info = {};
    const bool has_data = n_args > 2 && args[2] != mp_const_none;
    if (has_data)
        mp_get_buffer_raise(args[2], &data_info, MP_BUFFER_READ);

    const char *path = "";
    if (n_args > 3 && args[3] != mp_const_none)
        path = mp_obj_str_get_str(args[3]);

    Image image_template(size, is_8bit);
    const size_t data_size = image_template.getDataSize();
    const size_t mask_size = image_template.getMaskSize();
    if (data_size == 0)
        mp_raise_ValueError(MP_ERROR_TEXT("invalid image size"));
    if (has_data && data_info.len < data_size)
        mp_raise_ValueError(MP_ERROR_TEXT("incorrect pixel data length"));

    mp_buffer_info_t mask_info = {};
    const bool has_mask = n_args > 4 && args[4] != mp_const_none;
    if (has_mask)
    {
        if (!is_8bit || !has_data ||
            !(size.x >= 1 && size.x <= 1024 && size.y >= 1 && size.y <= 1024) ||
            uint16_t(size.x) != size.x || uint16_t(size.y) != size.y)
            mp_raise_ValueError(MP_ERROR_TEXT("invalid masked image"));
        mp_get_buffer_raise(args[4], &mask_info, MP_BUFFER_READ);
        if (mask_info.len != mask_size)
            mp_raise_ValueError(MP_ERROR_TEXT("incorrect mask length"));
    }

    bool has_psram_address = n_args > 5 && args[5] != mp_const_none;
    bool has_psram_mask_address = n_args > 6 && args[6] != mp_const_none;

    Image *ctx = nullptr;
    if (has_psram_address && has_psram_mask_address)
    {
        ctx = ENGINE_MEM_NEW Image(size, (uint32_t)mp_obj_get_int(args[5]), (uint32_t)mp_obj_get_int(args[6]));
    }
    else if (has_psram_address)
    {
        ctx = ENGINE_MEM_NEW Image(size, is_8bit, (uint32_t)mp_obj_get_int(args[5]));
    }
    else
    {
        ctx = ENGINE_MEM_NEW Image(size, is_8bit);
    }

    if (!has_psram_address && has_data && !ctx->setData(data_info.buf, data_info.len))
    {
        ENGINE_MEM_DELETE ctx;
        ctx = nullptr;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("unable to copy image pixels"));
    }
    if (!has_psram_address && path[0] != '\0' && !ctx->setPath(path))
    {
        ENGINE_MEM_DELETE ctx;
        ctx = nullptr;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("unable to copy image path"));
    }
    if (!has_psram_mask_address && has_mask && !ctx->setMask(static_cast<const uint8_t *>(mask_info.buf), mask_info.len))
    {
        ENGINE_MEM_DELETE ctx;
        ctx = nullptr;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("unable to copy image mask"));
    }

    self->context = ctx;
    self->freed = false;
    self->owned = true;
    return MP_OBJ_FROM_PTR(self);
}

mp_obj_t image_mp_del(mp_obj_t self_in)
{
    image_mp_obj_t *self = static_cast<image_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return mp_const_none;
    Image *ctx = image_get_context(self);
    if (ctx)
    {
        if (self->owned)
            ENGINE_MEM_DELETE ctx;
        ctx = nullptr;
    }
    self->context = nullptr;
    self->freed = true;
    self->size_obj = MP_OBJ_NULL;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(image_mp_del_obj, image_mp_del);

void image_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    image_mp_obj_t *self = static_cast<image_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (destination[0] == MP_OBJ_NULL)
    {
        // Load attributes
        if (attribute == MP_QSTR_size)
        {
            destination[0] = self->size_obj;
        }
        else if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&image_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL; // not found here; fall through to locals_dict
        }
    }
    else if (destination[1] != MP_OBJ_NULL)
    {
        // Store attributes
        if (attribute == MP_QSTR_size)
        {
            image_mp_set_size(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
        }
    }
}

mp_obj_t image_mp_set_size(mp_obj_t self_in, mp_obj_t size_obj)
{
    image_mp_obj_t *self = static_cast<image_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (self->freed)
    {
        return mp_const_none;
    }
    Image *ctx = image_get_context(self);
    if (ctx->hasMask())
        mp_raise_ValueError(MP_ERROR_TEXT("masked image size is fixed"));
    vector_mp_obj_t *size_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(size_obj));
    if (!size_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for size"));
    ctx->size.x = size_vec->x;
    ctx->size.y = size_vec->y;
    ctx->size.z = size_vec->z;
    ctx->size.integer = size_vec->integer;
    self->size_obj = size_obj;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(image_mp_set_size_obj, image_mp_set_size);

mp_obj_t image_mp_open_storage(size_t n_args, const mp_obj_t *args)
{
#ifndef ENGINE_ALLOW_STORAGE_SPRITES
    void(n_args);
    void(args);
    return mp_const_false; // Storage sprites not allowed
#else
    image_mp_obj_t *self = static_cast<image_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    const char *path = mp_obj_str_get_str(args[1]);
    size_t buffer_size = 2048;
    void *buffer = nullptr;
    if (n_args > 2)
    {
        buffer_size = mp_obj_get_int(args[2]);
    }
    if (n_args > 3)
    {
        mp_buffer_info_t bufinfo;
        mp_get_buffer_raise(args[3], &bufinfo, MP_BUFFER_READ);
        buffer = bufinfo.buf;
        buffer_size = bufinfo.len;
    }
    Image *ctx = image_get_context(self);
    return ctx->openStorage(path, buffer_size, buffer) ? mp_const_true : mp_const_false;
#endif
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(image_mp_open_storage_obj, 2, 4, image_mp_open_storage);

static const mp_rom_map_elem_t image_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_open_storage), MP_ROM_PTR(&image_mp_open_storage_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_size), MP_ROM_PTR(&image_mp_set_size_obj)},
};
static MP_DEFINE_CONST_DICT(image_mp_locals_dict, image_mp_locals_dict_table);

extern "C"
{
    const mp_obj_type_t image_mp_type = {
        .base = {&mp_type_type},
        .flags = MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
        .name = MP_QSTR_Image,
        .slot_index_make_new = 1,
        .slot_index_print = 2,
        .slot_index_attr = 3,
        .slot_index_locals_dict = 4,
        .slots = {
            (const void *)image_mp_make_new,
            (const void *)image_mp_print,
            (const void *)image_mp_attr,
            (const void *)&image_mp_locals_dict,
        },
    };
}
