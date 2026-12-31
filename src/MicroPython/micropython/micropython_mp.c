#include <string.h>
#include "py/runtime.h"
#include "py/objmodule.h"
#include "micropython_mp.h"

#define MICROPYTHON_MAX_ROOT_POINTERS 64

MP_REGISTER_ROOT_POINTER(mp_obj_t micropython_ptrs[64]);

static qstr micropython_names[MICROPYTHON_MAX_ROOT_POINTERS];

static void micropython_check_reset(void)
{
    mp_map_t *loaded = &MP_STATE_VM(mp_loaded_modules_dict).map;
    mp_obj_t key = MP_OBJ_NEW_QSTR(qstr_from_str("__mp_slots__"));
    mp_map_elem_t *elem = mp_map_lookup(loaded, key, MP_MAP_LOOKUP_ADD_IF_NOT_FOUND);
    if (elem->value == MP_OBJ_NULL)
    {
        elem->value = mp_const_true;
        memset(MP_STATE_VM(micropython_ptrs), 0, sizeof(MP_STATE_VM(micropython_ptrs)));
        memset(micropython_names, 0, sizeof(micropython_names));
    }
}

static int micropython_find(mp_obj_t obj)
{
    for (int i = 0; i < MICROPYTHON_MAX_ROOT_POINTERS; i++)
    {
        if (MP_STATE_VM(micropython_ptrs)[i] == obj)
        {
            return i;
        }
    }
    return -1;
}

mp_obj_t micropython_load_module(const char *python_path, const qstr class_name, mp_obj_t *args, size_t n_args)
{
    micropython_check_reset();
    if (micropython_find(MP_OBJ_NULL) < 0)
    {
        return MP_OBJ_NULL;
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, MP_OBJ_FROM_PTR(nlr.ret_val));
        return MP_OBJ_NULL;
    }

    qstr name = qstr_from_str(python_path);
    mp_obj_t item = MP_OBJ_NEW_QSTR(class_name);
    mp_obj_t fromlist = mp_obj_new_tuple(1, &item);
    mp_obj_t mod = mp_import_name(name, fromlist, MP_OBJ_NEW_SMALL_INT(0));
    mp_obj_t class_module = mp_load_attr(mod, class_name);                  // load the class from the module
    mp_obj_t result = mp_call_function_n_kw(class_module, n_args, 0, args); // create class instance
    nlr_pop();

    int slot = micropython_find(MP_OBJ_NULL);
    if (slot < 0)
    {
        return MP_OBJ_NULL;
    }
    MP_STATE_VM(micropython_ptrs)
    [slot] = result;
    micropython_names[slot] = name;
    return result;
}

void micropython_unload_module(mp_obj_t obj)
{
    micropython_check_reset();
    int slot = obj == MP_OBJ_NULL ? -1 : micropython_find(obj);
    if (slot < 0)
    {
        return;
    }

    qstr name = micropython_names[slot];
    MP_STATE_VM(micropython_ptrs)
    [slot] = MP_OBJ_NULL;
    micropython_names[slot] = 0;

    for (int i = 0; i < MICROPYTHON_MAX_ROOT_POINTERS; i++)
    {
        if (micropython_names[i] == name)
        {
            return;
        }
    }

    mp_map_t *loaded = &MP_STATE_VM(mp_loaded_modules_dict).map;
    mp_map_lookup(loaded, MP_OBJ_NEW_QSTR(name), MP_MAP_LOOKUP_REMOVE_IF_FOUND);

    const char *full = qstr_str(name);
    const char *dot = strrchr(full, '.');
    if (dot != NULL)
    {
        qstr parent = qstr_find_strn(full, dot - full);
        qstr leaf = qstr_find_strn(dot + 1, strlen(dot + 1));
        mp_map_elem_t *elem = mp_map_lookup(loaded, MP_OBJ_NEW_QSTR(parent), MP_MAP_LOOKUP);
        if (elem != NULL && mp_obj_is_type(elem->value, &mp_type_module))
        {
            mp_map_t *globals = &mp_obj_module_get_globals(elem->value)->map;
            if (!globals->is_fixed)
            {
                mp_map_lookup(globals, MP_OBJ_NEW_QSTR(leaf), MP_MAP_LOOKUP_REMOVE_IF_FOUND);
            }
        }
    }
}