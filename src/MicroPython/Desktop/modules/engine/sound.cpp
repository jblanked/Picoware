// Use the host audio bridge for the shared engine and both native games.
#include "../../../engine/pico-game-engine/engine_config.hpp"
#include "../ghouls/bridge.h"

#undef ENGINE_SOUND_INCLUDE
#undef ENGINE_SOUND_PLAY_STEREO_FREQUENCY
#undef ENGINE_SOUND_PLAY_PCM
#undef ENGINE_SOUND_PLAY_WAV
#undef ENGINE_SOUND_STOP
#define ENGINE_SOUND_PLAY_STEREO_FREQUENCY desktop_ghouls_tone
#define ENGINE_SOUND_PLAY_PCM desktop_ghouls_pcm
#define ENGINE_SOUND_PLAY_WAV desktop_ghouls_wav
#define ENGINE_SOUND_STOP desktop_ghouls_stop

#include "../../../engine/pico-game-engine/engine/sound.cpp"
