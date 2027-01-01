#include "bridge.h"
#include "py/runtime.h"
#include "py/gc.h"
#include "py/objmodule.h"
#include "py/objstr.h"
#include "../../../http/http_mp.h"
#include "../../../sd/storage.h"

static mp_obj_t call_bridge(const char *name, size_t count, const mp_obj_t *args)
{
    mp_obj_t module = mp_import_name(qstr_from_str("sim_ghouls"), mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
    mp_obj_t function = mp_load_attr(module, qstr_from_str(name));
    return mp_call_function_n_kw(function, count, 0, args);
}

void desktop_ghouls_pcm(const int16_t *samples, int count)
{
    if (count <= 0) return;
    mp_obj_t args[] = {mp_obj_new_bytes((const byte *)samples, count * 2 * sizeof(int16_t))};
    call_bridge("play_pcm", 1, args);
}

static mp_obj_t loaded_function(qstr name, qstr method)
{
    // Finalisers must not import modules or allocate while GC owns the heap.
    // Look up an existing function directly, even during a partial import.
    mp_map_elem_t *module = mp_map_lookup(&MP_STATE_VM(mp_loaded_modules_dict).map,
        MP_OBJ_NEW_QSTR(name), MP_MAP_LOOKUP);
    if (module == NULL || !mp_obj_is_type(module->value, &mp_type_module))
        return MP_OBJ_NULL;
    mp_obj_dict_t *globals = mp_obj_module_get_globals(module->value);
    mp_map_elem_t *function = mp_map_lookup(&globals->map, MP_OBJ_NEW_QSTR(method), MP_MAP_LOOKUP);
    return function ? function->value : MP_OBJ_NULL;
}

static void finish_cleanup(mp_sched_node_t *node)
{
    (void)node;
    mp_obj_t audio = loaded_function(MP_QSTR_sim_ghouls, MP_QSTR__finish_cleanup);
    if (audio != MP_OBJ_NULL)
        mp_call_function_1_protected(audio, mp_const_none);
    mp_obj_t http = loaded_function(MP_QSTR_http, MP_QSTR__finish_cleanup);
    if (http != MP_OBJ_NULL)
        mp_call_function_1_protected(http, mp_const_none);
}

static void cleanup_loaded_service(qstr name, qstr method)
{
    // Mark the current resources before a new game can take over. Only the
    // potentially allocating teardown runs later. A static node coalesces
    // finalisers independently of the bounded micropython.schedule queue.
    static mp_sched_node_t cleanup_node;
    bool defer = gc_is_locked();
    mp_obj_t function = loaded_function(name, defer ? MP_QSTR__defer_cleanup : method);
    if (function == MP_OBJ_NULL)
        return;
    mp_call_function_0(function);
    if (defer)
        mp_sched_schedule_node(&cleanup_node, finish_cleanup);
}

void desktop_ghouls_stop(void)
{
    cleanup_loaded_service(MP_QSTR_sim_ghouls, MP_QSTR_stop);
}

void http_deinit(void)
{
    cleanup_loaded_service(MP_QSTR_http, MP_QSTR_http_deinit);
}

void desktop_ghouls_tone(int left, int right, int duration)
{
    mp_obj_t args[] = {mp_obj_new_int(left), mp_obj_new_int(right), mp_obj_new_int(duration)};
    call_bridge("play_tone", 3, args);
}

void desktop_ghouls_wav(const char *path)
{
    mp_obj_t args[] = {mp_obj_new_str(path, strlen(path))};
    call_bridge("play_wav", 1, args);
}

bool http_file_download(const char *url, const char *destination_path)
{
    mp_obj_t module = mp_import_name(qstr_from_str("http"), mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
    mp_obj_t function = mp_load_attr(module, qstr_from_str("http_file_download"));
    return mp_obj_is_true(mp_call_function_2(function, mp_obj_new_str(url, strlen(url)),
                                           mp_obj_new_str(destination_path, strlen(destination_path))));
}

uint16_t storage_file_list(const char *pattern, char filenames[][256], uint16_t skip, uint16_t max_count)
{
    mp_obj_t args[] = {mp_obj_new_str(pattern ? pattern : "", pattern ? strlen(pattern) : 0),
                      mp_obj_new_int(skip), mp_obj_new_int(max_count)};
    mp_obj_t result = call_bridge("list_files", 3, args);
    size_t count;
    mp_obj_t *items;
    mp_obj_get_array(result, &count, &items);
    if (count > max_count) count = max_count;
    for (size_t i = 0; i < count; i++) {
        size_t size;
        const char *name = mp_obj_str_get_data(items[i], &size);
        if (size > 255) size = 255;
        memcpy(filenames[i], name, size);
        filenames[i][size] = '\0';
    }
    return count;
}
