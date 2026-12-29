#include "sound_mp.h"
#include "game_mp.h"
#include "engine_mp.h"
#include "pico-game-engine/engine/sound.hpp"
#include "memory.h"
#include ENGINE_LOG_INCLUDE

static inline Sound *sound_get_context(sound_mp_obj_t *self)
{
    return static_cast<Sound *>(self->context);
}

mp_obj_t sound_mp_init(void *context)
{
    sound_mp_obj_t *sound = mp_obj_malloc_with_finaliser(sound_mp_obj_t, &sound_mp_type);
    sound->base.type = &sound_mp_type;
    sound->freed = false;
    sound->context = context ? context : ENGINE_MEM_NEW Sound();
    sound->owned = context ? false : true;
    if (!sound->context)
    {
        sound->freed = true;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate Sound"));
    }
    return MP_OBJ_FROM_PTR(sound);
}

void sound_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return;
    mp_print_str(print, "Sound()");
}

mp_obj_t sound_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // no args
    mp_arg_check_num(n_args, n_kw, 0, 0, false);
    return sound_mp_init(nullptr);
}
mp_obj_t sound_mp_del(mp_obj_t self_in)
{
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return mp_const_none;
    Sound *sound = sound_get_context(self);
    if (sound && self->owned)
    {
        ENGINE_MEM_DELETE sound;
        sound = nullptr;
    }
    self->context = nullptr;
    self->freed = true;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sound_mp_del_obj, sound_mp_del);

void sound_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return;
    Sound *sound = sound_get_context(self);
    if (destination[0] == MP_OBJ_NULL)
    {
        // Load attributes
        if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&sound_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL; // not found here; fall through to locals_dict
        }
    }
}

mp_obj_t sound_mp_play_note(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, left_freq, right_freq, duration_ms
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    if (!self || self->freed)
        return mp_const_none;
    Sound *sound = sound_get_context(self);
    uint16_t left_freq = mp_obj_get_int(args[1]);
    uint16_t right_freq = mp_obj_get_int(args[2]);
    uint32_t duration_ms = mp_obj_get_int(args[3]);
    sound->playNote((SoundNote){left_freq, right_freq, duration_ms});
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sound_mp_play_note_obj, 4, 4, sound_mp_play_note);

mp_obj_t sound_mp_play_wav(mp_obj_t self_in, mp_obj_t path)
{
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Sound *sound = sound_get_context(self);
    const char *wav_path = mp_obj_str_get_str(path);
    sound->playWAV(wav_path);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sound_mp_play_wav_obj, sound_mp_play_wav);

mp_obj_t sound_mp_stop(mp_obj_t self_in)
{
    sound_mp_obj_t *self = static_cast<sound_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self || self->freed)
        return mp_const_none;
    Sound *sound = sound_get_context(self);
    sound->stop();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sound_mp_stop_obj, sound_mp_stop);

static const mp_rom_map_elem_t sound_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_play_note), MP_ROM_PTR(&sound_mp_play_note_obj)},
    {MP_ROM_QSTR(MP_QSTR_play_wav), MP_ROM_PTR(&sound_mp_play_wav_obj)},
    {MP_ROM_QSTR(MP_QSTR_stop), MP_ROM_PTR(&sound_mp_stop_obj)},
};
static MP_DEFINE_CONST_DICT(sound_mp_locals_dict, sound_mp_locals_dict_table);

extern "C"
{
    const mp_obj_type_t sound_mp_type = {
        .base = {&mp_type_type},
        .flags = MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
        .name = MP_QSTR_Sound,
        .slot_index_make_new = 1,
        .slot_index_print = 2,
        .slot_index_attr = 3,
        .slot_index_locals_dict = 4,
        .slots = {
            (const void *)sound_mp_make_new,
            (const void *)sound_mp_print,
            (const void *)sound_mp_attr,
            (const void *)&sound_mp_locals_dict,
        },
    };
}