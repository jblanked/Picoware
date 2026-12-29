#include "game_mp.h"
#include "camera_mp.h"
#include "level_mp.h"
#include "pico-game-engine/engine/game.hpp"
#include "sound_mp.h"
#include <string.h>

static inline Game *game_get_context(game_mp_obj_t *self)
{
    return self->context ? static_cast<Game *>(self->context) : nullptr;
}

// Returns the Level* behind a Python Level (or subclass) object, or nullptr
static Level *game_level_context(mp_obj_t obj)
{
    if (obj == MP_OBJ_NULL || obj == mp_const_none)
        return nullptr;
    mp_obj_t native = mp_obj_cast_to_native_base(obj, MP_OBJ_FROM_PTR(&level_mp_type));
    if (native == MP_OBJ_NULL)
        return nullptr;
    return static_cast<Level *>(static_cast<level_mp_obj_t *>(MP_OBJ_TO_PTR(native))->context);
}

// Index of the tracked Python wrapper whose context matches level_ctx, or -1
static int game_find_level_index(game_mp_obj_t *self, Level *level_ctx)
{
    if (!level_ctx)
        return -1;
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (game_level_context(self->level_objs[i]) == level_ctx)
            return i;
    }
    return -1;
}

static char *game_alloc_name(mp_obj_t name_obj)
{
    size_t name_len;
    const char *name_str = mp_obj_str_get_data(name_obj, &name_len);
    char *name_buf = static_cast<char *>(m_malloc_maybe(name_len + 1));
    if (!name_buf)
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate name buffer"));
    memcpy(name_buf, name_str, name_len);
    name_buf[name_len] = '\0';
    return name_buf;
}

void game_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (self->freed)
        return;
    Game *ctx = game_get_context(self);
    mp_print_str(print, "Game(");
    mp_print_str(print, "name=");
    mp_obj_print_helper(print, mp_obj_new_str(ctx->name, strlen(ctx->name)), PRINT_REPR);
    mp_print_str(print, ", position=(");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->pos.x), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->pos.y), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->pos.z), PRINT_REPR);
    mp_print_str(print, "), size=(");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->size.x), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->size.y), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->size.z), PRINT_REPR);
    mp_print_str(print, "), is_active=");
    mp_obj_print_helper(print, ctx->is_active ? mp_const_true : mp_const_false, PRINT_REPR);
    mp_print_str(print, ", should_stop=");
    mp_obj_print_helper(print, ctx->should_stop ? mp_const_true : mp_const_false, PRINT_REPR);
    mp_print_str(print, ", foreground_color=");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->fg_color), PRINT_REPR);
    mp_print_str(print, ", background_color=");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->bg_color), PRINT_REPR);
    mp_print_str(print, ", camera_perspective=");
    Camera *camera = ctx->getCamera();
    if (camera != nullptr)
    {
        if (camera->perspective == CAMERA_FIRST_PERSON)
        {
            mp_print_str(print, "first_person");
        }
        else if (camera->perspective == CAMERA_THIRD_PERSON)
        {
            mp_print_str(print, "third_person");
        }
        else
        {
            mp_obj_print_helper(print, mp_obj_new_int(camera->perspective), PRINT_REPR);
        }
    }
    else
    {
        mp_print_str(print, "None");
    }
    mp_print_str(print, ", input=");
    if (ctx->input == -1)
    {
        mp_print_str(print, "None");
    }
    else
    {
        mp_obj_print_helper(print, mp_obj_new_int(ctx->input), PRINT_REPR);
    }
    mp_print_str(print, ")");
}

// Shared by the start/stop/update trampolines
static void game_call_callback(game_mp_obj_t *self, mp_obj_t callback)
{
    if (callback == MP_OBJ_NULL || callback == mp_const_none)
        return;

    if (mp_obj_is_type(callback, &mp_type_bound_meth))
    {
        mp_call_function_n_kw(callback, 0, 0, nullptr);
    }
    else
    {
        mp_obj_t call_args[1] = {MP_OBJ_FROM_PTR(self)};
        mp_call_function_n_kw(callback, 1, 0, call_args);
    }
}

static void game_start_trampoline(void *ctx)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(ctx);
    game_call_callback(self, self->start);
}

static void game_stop_trampoline(void *ctx)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(ctx);
    game_call_callback(self, self->stop);
}

static void game_update_trampoline(void *ctx)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(ctx);
    game_call_callback(self, self->update);
}

mp_obj_t game_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // required: name (str), size (Vector)
    // optional: foreground_color (int), background_color (int), camera_context (Camera), start (function), stop (function), update (function), draw (Draw)
    mp_arg_check_num(n_args, n_kw, 2, 9, false);

    vector_mp_obj_t *size_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[1]));
    if (!size_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for size"));
    Vector size(size_vec->x, size_vec->y, size_vec->z, size_vec->integer);

    // Parse optional colors
    uint16_t fg_color = (n_args >= 3) ? static_cast<uint16_t>(mp_obj_get_int(args[2])) : 0xFFFF;
    uint16_t bg_color = (n_args >= 4) ? static_cast<uint16_t>(mp_obj_get_int(args[3])) : 0x0000;

    // Extract Camera* if provided (handles Python subclass wrappers)
    Camera *camera_ctx = nullptr;
    mp_obj_t camera_obj = MP_OBJ_NULL;
    if (n_args >= 5 && args[4] != mp_const_none)
    {
        mp_obj_t native_cam = mp_obj_cast_to_native_base(args[4], MP_OBJ_FROM_PTR(&camera_mp_type));
        if (native_cam == MP_OBJ_NULL)
            mp_raise_TypeError(MP_ERROR_TEXT("expected Camera"));
        camera_mp_obj_t *cam_mp = static_cast<camera_mp_obj_t *>(MP_OBJ_TO_PTR(native_cam));
        camera_ctx = static_cast<Camera *>(cam_mp->context);
        if (!camera_ctx)
            mp_raise_ValueError(MP_ERROR_TEXT("camera has been freed"));
        cam_mp->owned = false; // once Game has it, it owns the memory
        camera_obj = args[4];
    }

    game_mp_obj_t *self = mp_obj_malloc_with_finaliser(game_mp_obj_t, &game_mp_type);
    self->base.type = &game_mp_type;
    self->freed = false;
    self->context = nullptr;
    self->draw_ctx = nullptr;
    self->size_obj = args[1];
    self->camera_obj = camera_obj;
    self->position_obj = MP_OBJ_NULL;
    self->current_level_obj = MP_OBJ_NULL;
    for (int i = 0; i < MAX_LEVELS; i++)
        self->level_objs[i] = MP_OBJ_NULL;

    // Callbacks
    self->start = mp_const_none;
    self->stop = mp_const_none;
    self->update = mp_const_none;
    self->draw = n_args >= 9 ? args[8] : MP_OBJ_NULL;
    CallbackVoid start_func = {};
    CallbackVoid stop_func = {};
    CallbackVoid update_func = {};

    if (n_args >= 6 && mp_obj_is_callable(args[5]))
    {
        self->start = args[5];
        start_func = {game_start_trampoline, self};
    }
    if (n_args >= 7 && mp_obj_is_callable(args[6]))
    {
        self->stop = args[6];
        stop_func = {game_stop_trampoline, self};
    }
    if (n_args >= 8 && mp_obj_is_callable(args[7]))
    {
        self->update = args[7];
        update_func = {game_update_trampoline, self};
    }

    // From here on, free what we've allocated if a later step fails
    char *name_buf = game_alloc_name(args[0]);

    // Create a Draw instance for the Game
    // must use new here because Draw is not managed by the GC
    Draw *draw = ENGINE_MEM_NEW Draw;
    if (!draw)
    {
        m_free(name_buf);
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate Draw instance"));
    }

    // Create the C++ Game: all state lives in this single context
    Game *ctx = ENGINE_MEM_NEW Game(name_buf, size, draw, fg_color, bg_color, camera_ctx, start_func, stop_func, update_func);
    if (!ctx)
    {
        ENGINE_MEM_DELETE draw;
        m_free(name_buf);
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate Game instance"));
    }
    self->context = ctx;
    self->draw_ctx = draw;

    // Set last: if this allocation fails, the finaliser frees the Game
    Vector pos = ctx->pos;
    self->position_obj = vector_mp_init(pos.x, pos.y, pos.z, pos.integer);
    self->owned = true;
    return MP_OBJ_FROM_PTR(self);
}

mp_obj_t game_mp_del(mp_obj_t self_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    if (ctx)
    {
        if (self->owned)
        {
            ctx->name = NULL;
            ENGINE_MEM_DELETE ctx;
        }
        ctx = nullptr;
    }
    self->context = nullptr;
    if (self->draw_ctx)
    {
        Draw *draw = static_cast<Draw *>(self->draw_ctx);
        ENGINE_MEM_DELETE draw;
        self->draw_ctx = nullptr;
    }
    self->freed = true;
    self->position_obj = MP_OBJ_NULL;
    self->size_obj = MP_OBJ_NULL;
    self->camera_obj = MP_OBJ_NULL;
    self->current_level_obj = MP_OBJ_NULL;
    for (int i = 0; i < MAX_LEVELS; i++)
        self->level_objs[i] = MP_OBJ_NULL;
    self->draw = MP_OBJ_NULL;
    self->start = mp_const_none;
    self->stop = mp_const_none;
    self->update = mp_const_none;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(game_mp_del_obj, game_mp_del);

void game_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (destination[0] == MP_OBJ_NULL)
    {
        // Load attributes
        Game *ctx = game_get_context(self);
        switch (attribute)
        {
        case MP_QSTR_name:
            destination[0] = mp_obj_new_str(ctx->name, strlen(ctx->name));
            break;
        case MP_QSTR_position:
            destination[0] = self->position_obj;
            break;
        case MP_QSTR_size:
            destination[0] = self->size_obj;
            break;
        case MP_QSTR_is_active:
            destination[0] = ctx->is_active ? mp_const_true : mp_const_false;
            break;
        case MP_QSTR_should_stop:
            destination[0] = ctx->should_stop ? mp_const_true : mp_const_false;
            break;
        case MP_QSTR_foreground_color:
            destination[0] = mp_obj_new_int(ctx->fg_color);
            break;
        case MP_QSTR_background_color:
            destination[0] = mp_obj_new_int(ctx->bg_color);
            break;
        case MP_QSTR_camera:
            destination[0] = self->camera_obj != MP_OBJ_NULL ? self->camera_obj : mp_const_none;
            break;
        case MP_QSTR_input:
            destination[0] = mp_obj_new_int(ctx->input);
            break;
        case MP_QSTR_draw:
            destination[0] = self->draw != MP_OBJ_NULL ? self->draw : mp_const_none;
            break;
        case MP_QSTR_current_level:
            if (self->current_level_obj != MP_OBJ_NULL)
            {
                destination[0] = self->current_level_obj;
            }
            else
            {
                // If the C++ current level is set, sync our Python wrapper to match
                int i = game_find_level_index(self, ctx->current_level);
                if (i >= 0)
                    self->current_level_obj = self->level_objs[i];
                destination[0] = self->current_level_obj != MP_OBJ_NULL ? self->current_level_obj : mp_const_none;
            }
            break;
        case MP_QSTR_sound:
            destination[0] = sound_mp_init(ctx->getSound());
            break;
        case MP_QSTR___del__:
            destination[0] = MP_OBJ_FROM_PTR(&game_mp_del_obj);
            destination[1] = self_in;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL; // not found here; fall through to locals_dict
            break;
        };
    }
    else if (destination[1] != MP_OBJ_NULL)
    {
        // Store attributes
        switch (attribute)
        {
        case MP_QSTR_name:
            game_mp_set_name(self_in, destination[1]);
            break;
        case MP_QSTR_position:
            game_mp_set_position(self_in, destination[1]);
            break;
        case MP_QSTR_size:
            game_mp_set_size(self_in, destination[1]);
            break;
        case MP_QSTR_is_active:
            game_mp_set_is_active(self_in, destination[1]);
            break;
        case MP_QSTR_should_stop:
            game_mp_set_should_stop(self_in, destination[1]);
            break;
        case MP_QSTR_foreground_color:
            game_mp_set_foreground_color(self_in, destination[1]);
            break;
        case MP_QSTR_background_color:
            game_mp_set_background_color(self_in, destination[1]);
            break;
        case MP_QSTR_input:
            game_mp_set_input(self_in, destination[1]);
            break;
        case MP_QSTR_camera:
            game_mp_set_camera(self_in, destination[1]);
            break;
        case MP_QSTR_current_level:
            game_mp_set_current_level(self_in, destination[1]);
            break;
        default:
            return; // Not handled -> AttributeError
        };
        destination[0] = MP_OBJ_NULL; // handled
    }
    // Deletes (destination[1] == MP_OBJ_NULL): not handled -> AttributeError
}

mp_obj_t game_mp_set_camera(mp_obj_t self_in, mp_obj_t camera_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    mp_obj_t native_cam = mp_obj_cast_to_native_base(camera_in, MP_OBJ_FROM_PTR(&camera_mp_type));
    if (native_cam == MP_OBJ_NULL)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Camera"));
    camera_mp_obj_t *cam_mp = static_cast<camera_mp_obj_t *>(MP_OBJ_TO_PTR(native_cam));
    Camera *cam_ctx = static_cast<Camera *>(cam_mp->context);
    if (!cam_ctx)
        mp_raise_ValueError(MP_ERROR_TEXT("camera has been freed"));
    ctx->setCamera(*cam_ctx);
    self->camera_obj = camera_in;
    cam_mp->owned = false; // once Game has it, it owns the memory
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_camera_obj, game_mp_set_camera);

mp_obj_t game_mp_set_input(mp_obj_t self_in, mp_obj_t input_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    ctx->input = static_cast<int>(mp_obj_get_int(input_in));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_input_obj, game_mp_set_input);

mp_obj_t game_mp_level_add(mp_obj_t self_in, mp_obj_t level_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    mp_obj_t native_level = mp_obj_cast_to_native_base(level_in, MP_OBJ_FROM_PTR(&level_mp_type));
    if (native_level == MP_OBJ_NULL)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Level"));
    level_mp_obj_t *level = static_cast<level_mp_obj_t *>(MP_OBJ_TO_PTR(native_level));
    Level *level_ctx = static_cast<Level *>(level->context);
    if (!level_ctx)
        mp_raise_ValueError(MP_ERROR_TEXT("level has been freed"));
    ctx->level_add(level_ctx);
    level->owned = false; // once Game has it, it owns the memory
    // Track the Python wrapper so level_switch can find it later
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (self->level_objs[i] == MP_OBJ_NULL)
        {
            self->level_objs[i] = level_in;
            break;
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_level_add_obj, game_mp_level_add);

mp_obj_t game_mp_level_remove(mp_obj_t self_in, mp_obj_t level_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    mp_obj_t native_level = mp_obj_cast_to_native_base(level_in, MP_OBJ_FROM_PTR(&level_mp_type));
    if (native_level == MP_OBJ_NULL)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Level"));
    level_mp_obj_t *level = static_cast<level_mp_obj_t *>(MP_OBJ_TO_PTR(native_level));
    Level *level_ctx = static_cast<Level *>(level->context);
    if (!level_ctx)
        return mp_const_none; // freed level: nothing to remove
    ctx->level_remove(level_ctx);
    // Remove the Python wrapper from tracking
    int i = game_find_level_index(self, level_ctx);
    if (i >= 0)
    {
        self->level_objs[i] = MP_OBJ_NULL;
        if (game_level_context(self->current_level_obj) == level_ctx)
            self->current_level_obj = MP_OBJ_NULL;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_level_remove_obj, game_mp_level_remove);

mp_obj_t game_mp_level_switch(mp_obj_t self_in, mp_obj_t index_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    if (mp_obj_is_str(index_in))
    {
        // Switch by name
        const char *name = mp_obj_str_get_str(index_in);
        ctx->level_switch(name);
    }
    else
    {
        // Switch by index
        int index = mp_obj_get_int(index_in);
        ctx->level_switch(index);
    }

    // Update current_level_obj to the wrapper matching the new current_level
    int i = game_find_level_index(self, ctx->current_level);
    self->current_level_obj = i >= 0 ? self->level_objs[i] : MP_OBJ_NULL;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_level_switch_obj, game_mp_level_switch);

mp_obj_t game_mp_set_name(mp_obj_t self_in, mp_obj_t name_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    // Allocate the new name first: if it fails, the old name is still intact
    char *name_buf = game_alloc_name(name_obj);
    if (ctx->name != NULL)
    {
        m_free(const_cast<char *>(ctx->name));
    }
    ctx->name = name_buf;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_name_obj, game_mp_set_name);

mp_obj_t game_mp_set_position(mp_obj_t self_in, mp_obj_t position_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    vector_mp_obj_t *vec = static_cast<vector_mp_obj_t *>(vector_mp_get(position_obj));
    if (!vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector"));
    ctx->old_pos.x = ctx->pos.x;
    ctx->old_pos.y = ctx->pos.y;
    ctx->old_pos.z = ctx->pos.z;
    ctx->old_pos.integer = ctx->pos.integer;
    ctx->pos.x = vec->x;
    ctx->pos.y = vec->y;
    ctx->pos.z = vec->z;
    ctx->pos.integer = vec->integer;
    self->position_obj = position_obj;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_position_obj, game_mp_set_position);

mp_obj_t game_mp_set_size(mp_obj_t self_in, mp_obj_t size_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    vector_mp_obj_t *vec = static_cast<vector_mp_obj_t *>(vector_mp_get(size_obj));
    if (!vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector"));
    ctx->size.x = vec->x;
    ctx->size.y = vec->y;
    ctx->size.z = vec->z;
    ctx->size.integer = vec->integer;
    self->size_obj = size_obj;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_size_obj, game_mp_set_size);

mp_obj_t game_mp_set_is_active(mp_obj_t self_in, mp_obj_t is_active_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    ctx->is_active = mp_obj_is_true(is_active_obj);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_is_active_obj, game_mp_set_is_active);

mp_obj_t game_mp_set_should_stop(mp_obj_t self_in, mp_obj_t should_stop_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    ctx->should_stop = mp_obj_is_true(should_stop_obj);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_should_stop_obj, game_mp_set_should_stop);

mp_obj_t game_mp_set_foreground_color(mp_obj_t self_in, mp_obj_t fg_color_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    ctx->fg_color = static_cast<uint16_t>(mp_obj_get_int(fg_color_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_foreground_color_obj, game_mp_set_foreground_color);

mp_obj_t game_mp_set_background_color(mp_obj_t self_in, mp_obj_t bg_color_obj)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    ctx->bg_color = static_cast<uint16_t>(mp_obj_get_int(bg_color_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_background_color_obj, game_mp_set_background_color);

mp_obj_t game_mp_set_current_level(mp_obj_t self_in, mp_obj_t level_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Game *ctx = game_get_context(self);
    if (level_in == mp_const_none)
    {
        ctx->current_level = nullptr;
        self->current_level_obj = MP_OBJ_NULL;
        return mp_const_none;
    }
    mp_obj_t native_level = mp_obj_cast_to_native_base(level_in, MP_OBJ_FROM_PTR(&level_mp_type));
    if (native_level == MP_OBJ_NULL)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Level or None"));
    level_mp_obj_t *level = static_cast<level_mp_obj_t *>(MP_OBJ_TO_PTR(native_level));
    Level *level_ctx = static_cast<Level *>(level->context);
    if (!level_ctx)
        mp_raise_ValueError(MP_ERROR_TEXT("level has been freed"));
    ctx->current_level = level_ctx;
    level->owned = false; // once Game has it, it owns the memory
    self->current_level_obj = level_in;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_set_current_level_obj, game_mp_set_current_level);

mp_obj_t game_mp_level_exists(mp_obj_t self_in, mp_obj_t level_in)
{
    game_mp_obj_t *self = static_cast<game_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_false;
    Game *ctx = game_get_context(self);
    // level_in is the name of the level to check for existence
    const char *level_name = mp_obj_str_get_str(level_in);
    for (int i = 0; i < MAX_LEVELS; i++)
    {
        if (ctx->levels[i] && strcmp(ctx->levels[i]->name, level_name) == 0)
        {
            return mp_const_true;
        }
    }
    return mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_2(game_mp_level_exists_obj, game_mp_level_exists);

static const mp_rom_map_elem_t game_mp_locals_dict_table[] = {
    // Methods
    {MP_ROM_QSTR(MP_QSTR_set_camera), MP_ROM_PTR(&game_mp_set_camera_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_input), MP_ROM_PTR(&game_mp_set_input_obj)},
    {MP_ROM_QSTR(MP_QSTR_level_add), MP_ROM_PTR(&game_mp_level_add_obj)},
    {MP_ROM_QSTR(MP_QSTR_level_remove), MP_ROM_PTR(&game_mp_level_remove_obj)},
    {MP_ROM_QSTR(MP_QSTR_level_switch), MP_ROM_PTR(&game_mp_level_switch_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_name), MP_ROM_PTR(&game_mp_set_name_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_position), MP_ROM_PTR(&game_mp_set_position_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_size), MP_ROM_PTR(&game_mp_set_size_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_is_active), MP_ROM_PTR(&game_mp_set_is_active_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_should_stop), MP_ROM_PTR(&game_mp_set_should_stop_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_foreground_color), MP_ROM_PTR(&game_mp_set_foreground_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_background_color), MP_ROM_PTR(&game_mp_set_background_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_current_level), MP_ROM_PTR(&game_mp_set_current_level_obj)},
    {MP_ROM_QSTR(MP_QSTR_level_exists), MP_ROM_PTR(&game_mp_level_exists_obj)},
    // Constants
    {MP_ROM_QSTR(MP_QSTR_MAX_LEVELS), MP_ROM_INT(MAX_LEVELS)},
};
static MP_DEFINE_CONST_DICT(game_mp_locals_dict, game_mp_locals_dict_table);

extern "C"
{
    const mp_obj_type_t game_mp_type = {
        .base = {&mp_type_type},
        .flags = MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
        .name = MP_QSTR_Game,
        .slot_index_make_new = 1,
        .slot_index_print = 2,
        .slot_index_attr = 3,
        .slot_index_locals_dict = 4,
        .slots = {
            (const void *)game_mp_make_new,
            (const void *)game_mp_print,
            (const void *)game_mp_attr,
            (const void *)&game_mp_locals_dict,
        },
    };
}