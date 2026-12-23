#include "c_mp.h"
#include "py/gc.h"
#include "py/objstr.h"
#include <math.h>
#include "storage.h"
#include "pshell/cc/cc.h"
#include "../lcd/lcd_config.h"

#ifdef LCD_INCLUDE
#include LCD_INCLUDE
#endif

#define C_SOURCE_MAX 262144

char *cc_program_space;

char *full_path(char *name)
{
    return name;
}

void get_screen_xy(int *x, int *y)
{
#if defined(LCD_MP_WIDTH) && defined(LCD_MP_HEIGHT)
    *x = LCD_MP_WIDTH;
    *y = LCD_MP_HEIGHT;
#else
    *x = 320;
    *y = 320;
#endif
}

float c_mp_sinf(float value) { return sinf(value); }
float c_mp_cosf(float value) { return cosf(value); }
float c_mp_tanf(float value) { return tanf(value); }
float c_mp_asinf(float value) { return asinf(value); }
float c_mp_acosf(float value) { return acosf(value); }
float c_mp_atanf(float value) { return atanf(value); }
float c_mp_sinhf(float value) { return sinhf(value); }
float c_mp_coshf(float value) { return coshf(value); }
float c_mp_tanhf(float value) { return tanhf(value); }
float c_mp_asinhf(float value) { return asinhf(value); }
float c_mp_acoshf(float value) { return acoshf(value); }
float c_mp_atanhf(float value) { return atanhf(value); }

const mp_obj_type_t c_mp_type;

void c_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    c_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "C(is_initialized=%s)",
              self->is_initialized ? "true" : "false");
}

mp_obj_t c_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw,
                       const mp_obj_t *args)
{
    mp_arg_check_num(n_args, n_kw, 0, 0, false);
    c_mp_obj_t *self = mp_obj_malloc_with_finaliser(c_mp_obj_t, &c_mp_type);
    self->base.type = &c_mp_type;
    self->is_initialized = true;
    return MP_OBJ_FROM_PTR(self);
}

mp_obj_t c_mp_del(mp_obj_t self_in)
{
    c_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->is_initialized = false;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(c_mp_del_obj, c_mp_del);

static int c_mp_run_source(const void *source, size_t length)
{
    char *space = m_malloc_maybe(prog_space + data_space);
    if (!space)
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("not enough RAM for C program"));
    cc_program_space = space;

    int result = cc_run_source(source, length);

    cc_program_space = NULL;
    m_free(space);
    return result;
}

static const char *c_mp_get_str(mp_obj_t obj)
{
    const char *data = NULL;
    size_t len = 0;
    data = mp_obj_str_get_data(obj, &len);
    return data;
}

static char *c_mp_get_file(mp_obj_t path, size_t *size)
{
    const char *filename = c_mp_get_str(path);
    *size = storage_file_size(filename);
    if (*size > C_SOURCE_MAX)
        mp_raise_msg(&mp_type_ValueError, MP_ERROR_TEXT("source file is too large"));
    if (*size == 0)
        mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("file not found"));
    gc_collect();
    char *source = (char *)m_malloc_maybe(*size);
    if (!source)
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("not enough RAM for source file"));
    size_t bytes_read = storage_file_read(filename, source, *size);
    if (bytes_read != *size)
    {
        m_free(source);
        mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("failed to read file"));
    }
    return source;
}

mp_obj_t c_mp_run(mp_obj_t self_in, mp_obj_t source)
{
    (void)self_in;
    mp_buffer_info_t bufinfo;
    if (!mp_get_buffer(source, &bufinfo, MP_BUFFER_READ))
        mp_raise_TypeError(MP_ERROR_TEXT("expected a string or bytes"));
    gc_collect();
    return mp_obj_new_int(c_mp_run_source(bufinfo.buf, bufinfo.len));
}
static MP_DEFINE_CONST_FUN_OBJ_2(c_mp_run_obj, c_mp_run);

mp_obj_t c_mp_exec(mp_obj_t self_in, mp_obj_t path)
{
    (void)self_in;
#if !defined(C_STORAGE_ENABLED) && !defined(CARDPUTER)
    (void)path;
    return mp_obj_new_int(-1);
#else
    gc_collect();
    if (mp_obj_is_str_or_bytes(path))
    {
        size_t size;
        char *source = c_mp_get_file(path, &size);
        int result = c_mp_run_source(source, size);
        m_free(source);
        return mp_obj_new_int(result);
    }
    else if (mp_obj_is_type(path, &mp_type_tuple) || mp_obj_is_type(path, &mp_type_list))
    {
        mp_obj_t *items = NULL;
        size_t items_len = 0;
        mp_obj_get_array(path, &items_len, &items);
        if (items_len > 0)
        {
            size_t source_sizes[items_len];
            size_t total_size = 0;
            for (size_t i = 0; i < items_len; i++)
            {
                const char *path_str = c_mp_get_str(items[i]);
                source_sizes[i] = storage_file_size(path_str);
                total_size += source_sizes[i];
            }
            int result = 0;
            // combine all sources into one buffer and run
            char *combined_source = m_malloc_maybe(total_size);
            if (!combined_source)
                mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("not enough RAM for combined source"));
            size_t offset = 0;
            for (size_t i = 0; i < items_len; i++)
            {
                size_t len;
                char *source = c_mp_get_file(items[i], &len);
                memcpy(combined_source + offset, source, len);
                offset += len;
                m_free(source);
            }
            result = c_mp_run_source(combined_source, total_size);
            m_free(combined_source);
            return mp_obj_new_int(result);
        }
        mp_raise_TypeError(MP_ERROR_TEXT("expected a file path or list of file paths"));
    }
    else
    {
        mp_raise_TypeError(MP_ERROR_TEXT("expected a file path or list of file paths"));
    }
#endif
}
static MP_DEFINE_CONST_FUN_OBJ_2(c_mp_exec_obj, c_mp_exec);

void c_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    c_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (destination[0] == MP_OBJ_NULL)
    {
        switch (attribute)
        {
        case MP_QSTR_is_initialized:
            destination[0] = mp_obj_new_bool(self->is_initialized);
            break;
        case MP_QSTR___del__:
            destination[0] = MP_OBJ_FROM_PTR(&c_mp_del_obj);
            destination[1] = self_in;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL;
            return;
        };
    }
}

static const mp_rom_map_elem_t c_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_exec), MP_ROM_PTR(&c_mp_exec_obj)},
    {MP_ROM_QSTR(MP_QSTR_run), MP_ROM_PTR(&c_mp_run_obj)},
};
static MP_DEFINE_CONST_DICT(c_mp_locals_dict, c_mp_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    c_mp_type,
    MP_QSTR_C,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, c_mp_print,
    make_new, c_mp_make_new,
    attr, c_mp_attr,
    locals_dict, &c_mp_locals_dict);

static const mp_rom_map_elem_t c_module_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_c)},
    {MP_ROM_QSTR(MP_QSTR_C), MP_ROM_PTR(&c_mp_type)},
};
static MP_DEFINE_CONST_DICT(c_module_globals, c_module_globals_table);

const mp_obj_module_t c_user_cmodule = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&c_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_c, c_user_cmodule);
