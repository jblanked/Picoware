#include "scenery_mp.h"
#include "game_mp.h"
#include "engine_mp.h"
#include "pico-game-engine/engine/scenery.hpp"
#include "memory.h"
#include ENGINE_LOG_INCLUDE

static inline Scenery *scenery_get_context(scenery_mp_obj_t *self)
{
    return static_cast<Scenery *>(self->context);
}

static void scenery_draw_trampoline(int index, Draw *draw, Game *game, const Camera &cam, void *ctx)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(ctx);

    if (self->draw == MP_OBJ_NULL || self->draw == mp_const_none)
        return;

    mp_obj_t current_game = engine_mp_get_current_game();
    if (current_game == MP_OBJ_NULL || current_game == mp_const_none)
    {
        ENGINE_LOG_INFO("Warning: scenery_draw_trampoline called but no current game context\n");
        return;
    }
    mp_obj_t native_game = mp_obj_cast_to_native_base(current_game, MP_OBJ_FROM_PTR(&game_mp_type));
    if (native_game == MP_OBJ_NULL)
    {
        ENGINE_LOG_INFO("Warning: scenery_draw_trampoline could not resolve native game base\n");
        return;
    }
    game_mp_obj_t *game_ptr = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(native_game));
    mp_obj_t draw_obj = game_ptr->draw;
    mp_obj_t camera_obj = game_ptr->camera_obj;
    if (draw_obj == MP_OBJ_NULL || draw_obj == mp_const_none)
    {
        ENGINE_LOG_INFO("Warning: scenery_draw_trampoline called but game has no draw object\n");
        return;
    }

    if (mp_obj_is_type(self->draw, &mp_type_bound_meth))
    {
        mp_obj_t call_args[4] = {mp_obj_new_int(index), draw_obj, current_game, camera_obj};
        mp_call_function_n_kw(self->draw, 4, 0, call_args);
    }
    else
    {
        mp_obj_t call_args[5] = {MP_OBJ_FROM_PTR(self), mp_obj_new_int(index), draw_obj, current_game, camera_obj};
        mp_call_function_n_kw(self->draw, 5, 0, call_args);
    }
}

mp_obj_t scenery_mp_init(void *context)
{
    scenery_mp_obj_t *scenery = mp_obj_malloc_with_finaliser(scenery_mp_obj_t, &scenery_mp_type);
    scenery->base.type = &scenery_mp_type;
    scenery->freed = false;
    scenery->context = context ? context : ENGINE_MEM_NEW Scenery();
    scenery->owned = context ? false : true;
    if (!scenery->context)
    {
        scenery->freed = true;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate Scenery"));
    }
    return MP_OBJ_FROM_PTR(scenery);
}

void scenery_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return;
    Scenery *scenery = scenery_get_context(self);
    mp_print_str(print, "Scenery(");
    mp_print_str(print, "count=");
    mp_obj_print_helper(print, mp_obj_new_int(self->freed ? 0 : scenery->getCount()), PRINT_REPR);
    mp_print_str(print, ")");
}

mp_obj_t scenery_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // no args
    mp_arg_check_num(n_args, n_kw, 0, 0, false);
    return scenery_mp_init(nullptr);
}
mp_obj_t scenery_mp_del(mp_obj_t self_in)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return mp_const_none;
    Scenery *scenery = scenery_get_context(self);
    if (scenery && self->owned)
    {
        scenery->release();
        ENGINE_MEM_DELETE scenery;
        scenery = nullptr;
    }
    self->context = nullptr;
    self->freed = true;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(scenery_mp_del_obj, scenery_mp_del);

void scenery_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return;
    Scenery *scenery = scenery_get_context(self);
    if (destination[0] == MP_OBJ_NULL)
    {
        // Load attributes
        if (attribute == MP_QSTR_count)
        {
            destination[0] = mp_obj_new_int(self->freed ? 0 : scenery->getCount());
        }
        else if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&scenery_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL; // not found here; fall through to locals_dict
        }
    }
}

mp_obj_t scenery_mp_add(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    if (!self || self->freed)
        return mp_const_false;
    Scenery *scenery = scenery_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    return mp_obj_new_bool(scenery->add(x, y));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(scenery_mp_add_obj, 3, 3, scenery_mp_add);

mp_obj_t scenery_mp_clear(mp_obj_t self_in)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Scenery *scenery = scenery_get_context(self);
    scenery->clear();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(scenery_mp_clear_obj, scenery_mp_clear);

mp_obj_t scenery_mp_release(mp_obj_t self_in)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Scenery *scenery = scenery_get_context(self);
    scenery->release();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(scenery_mp_release_obj, scenery_mp_release);

mp_obj_t scenery_mp_reserve(mp_obj_t self_in, mp_obj_t count)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_false;
    Scenery *scenery = scenery_get_context(self);
    return mp_obj_new_bool(scenery->reserve(mp_obj_get_int(count)));
}
static MP_DEFINE_CONST_FUN_OBJ_2(scenery_mp_reserve_obj, scenery_mp_reserve);

mp_obj_t scenery_mp_set_draw(mp_obj_t self_in, mp_obj_t callback)
{
    scenery_mp_obj_t *self = static_cast<scenery_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_false;
    Scenery *scenery = scenery_get_context(self);
    CallbackSceneryDraw call = {};
    call.fn = scenery_draw_trampoline;
    call.ctx = self;
    self->draw = callback;
    scenery->setDraw(call);
    return mp_const_true;
}
static MP_DEFINE_CONST_FUN_OBJ_2(scenery_mp_set_draw_obj, scenery_mp_set_draw);

static const mp_rom_map_elem_t scenery_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_add), MP_ROM_PTR(&scenery_mp_add_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&scenery_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_release), MP_ROM_PTR(&scenery_mp_release_obj)},
    {MP_ROM_QSTR(MP_QSTR_reserve), MP_ROM_PTR(&scenery_mp_reserve_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_draw), MP_ROM_PTR(&scenery_mp_set_draw_obj)},
};
static MP_DEFINE_CONST_DICT(scenery_mp_locals_dict, scenery_mp_locals_dict_table);

extern "C"
{
    const mp_obj_type_t scenery_mp_type = {
        .base = {&mp_type_type},
        .flags = MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
        .name = MP_QSTR_Scenery,
        .slot_index_make_new = 1,
        .slot_index_print = 2,
        .slot_index_attr = 3,
        .slot_index_locals_dict = 4,
        .slots = {
            (const void *)scenery_mp_make_new,
            (const void *)scenery_mp_print,
            (const void *)scenery_mp_attr,
            (const void *)&scenery_mp_locals_dict,
        },
    };
}