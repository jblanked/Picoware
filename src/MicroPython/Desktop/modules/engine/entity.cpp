#include "../../../engine/entity_mp.h"
#include "../../../engine/pico-game-engine/engine/entity.hpp"

// A 2D entity has no sprite_3d. The shared binding currently queries its
// PSRAM and storage flags even when the pointer is null. A borrowed sprite
// already has its own flags, and a new empty wrapper needs neither query.
// Keep the full PSRAM layout above and disable only the binding's lookup.
#undef ENGINE_USE_PSRAM
#define sprite3d_mp_init(context, psram, storage) sprite3d_mp_init(context, psram, false)
#include "../../../engine/entity_mp.cpp"
