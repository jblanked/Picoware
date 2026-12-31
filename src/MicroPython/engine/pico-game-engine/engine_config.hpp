#pragma once

// general
#define ENGINE_MAX_TRIANGLES_PER_SPRITE 65535 // uint16_t max value

// logging
#define ENGINE_LOG_INCLUDE "../log/log_mp.h"
#define ENGINE_LOG_INFO(...) LOG_MESSAGE(__VA_ARGS__)

// memory
#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4)
#define ENGINE_MEM_INCLUDE "../../engine/memory.h"
#elif defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(PICO_DUO) || defined(POOM) || defined(WAVESHARE_C6_2_06)
#define ENGINE_MEM_INCLUDE "../engine/memory.h"
#else
#define ENGINE_MEM_INCLUDE "../../../engine/memory.h"
#endif
#include ENGINE_MEM_INCLUDE
#define ENGINE_MEM_NEW new
#define ENGINE_MEM_DELETE delete
#define ENGINE_MEM_MALLOC m_malloc_maybe
#define ENGINE_MEM_FREE m_free

// delay
#include "../../log/log_time.h"
#define ENGINE_DELAY_INCLUDE TIME_INCLUDE
#define ENGINE_DELAY_MS TIME_DELAY_MS

// font
#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4)
#define ENGINE_FONT_INCLUDE "../../font/font.h"
#elif defined(CARDPUTER) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(PICO_DUO) || defined(POOM)
#define ENGINE_FONT_INCLUDE "../font/font.h"
#else
#define ENGINE_FONT_INCLUDE "../../../font/font.h"
#endif
#define ENGINE_FONT_SIZE FontSize
#define ENGINE_FONT_DEFAULT FONT_SIZE_SMALL

// LCD
#include "../lcd/lcd_config.h"
#define ENGINE_LCD_INCLUDE LCD_INCLUDE
#if defined(DESKTOP)
#define ENGINE_LCD_WIDTH desktop_lcd_width()
#define ENGINE_LCD_HEIGHT desktop_lcd_height()
#else
#define ENGINE_LCD_WIDTH LCD_MP_WIDTH
#define ENGINE_LCD_HEIGHT LCD_MP_HEIGHT
#endif
#define ENGINE_LCD_CHAR LCD_MP_CHAR
#define ENGINE_LCD_CIRCLE LCD_MP_CIRCLE
#define ENGINE_LCD_CLEAR LCD_MP_CLEAR
#define ENGINE_LCD_FILL_CIRCLE LCD_MP_FILL_CIRCLE
#define ENGINE_LCD_FILL_RECTANGLE LCD_MP_FILL_RECTANGLE
#define ENGINE_LCD_FILL_ROUND_RECTANGLE LCD_MP_FILL_ROUND_RECTANGLE
#define ENGINE_LCD_FILL_TRIANGLE LCD_MP_FILL_TRIANGLE
#define ENGINE_LCD_FILL_TRIANGLE_ALPHA LCD_MP_FILL_TRIANGLE_ALPHA
#define ENGINE_LCD_BLIT LCD_MP_BLIT
#define ENGINE_LCD_BLIT_16BIT LCD_MP_BLIT_16BIT
#define ENGINE_LCD_BLIT_MASK LCD_MP_BLIT_MASK
#define ENGINE_LCD_LINE LCD_MP_LINE
#define ENGINE_LCD_PIXEL LCD_MP_PIXEL
#define ENGINE_LCD_PSRAM LCD_MP_PSRAM
#define ENGINE_LCD_PSRAM_READ_ROW LCD_MP_PSRAM_READ_ROW
#define ENGINE_LCD_RECTANGLE LCD_MP_RECTANGLE
#define ENGINE_LCD_SET_MODE LCD_MP_SET_MODE
#define ENGINE_LCD_SWAP LCD_MP_SWAP
#define ENGINE_LCD_TEXT LCD_MP_TEXT
#define ENGINE_LCD_TRIANGLE LCD_MP_TRIANGLE
#define ENGINE_LCD_POLYGON LCD_MP_POLYGON
#define ENGINE_LCD_FILL_POLYGON LCD_MP_FILL_POLYGON
#define ENGINE_LCD_FILL_POLYGON_ALPHA LCD_MP_FILL_POLYGON_ALPHA

#if defined(LCD_MP_TEXTURED_TRIANGLE)
#define ENGINE_LCD_TEXTURED_TRIANGLE LCD_MP_TEXTURED_TRIANGLE
#endif

// storage
#if defined(PICOCALC_ESP32_P4)
#define ENGINE_STORAGE_INCLUDE "../../PicoCalc/sd/storage.h"
#elif defined(PICOCALC)
#define ENGINE_STORAGE_INCLUDE "../../sd/storage.h"
#elif defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(POOM) || defined(PICO_DUO)
#define ENGINE_STORAGE_INCLUDE "../sd/storage.h"
#elif !defined(CROWPANEL_10_1) && !defined(WAVESHARE_1_28) && !defined(WAVESHARE_1_69) && !defined(WAVESHARE_C6_2_06)
#define ENGINE_STORAGE_INCLUDE "../../../sd/storage.h"
#endif
#ifdef ENGINE_STORAGE_INCLUDE
#define ENGINE_STORAGE_READ storage_file_read                       // (const char *file_path, void *buffer, size_t buffer_size) -> size_t
#define ENGINE_STORAGE_WRITE storage_file_write                     // (const char *file_path, const void *data, size_t data_size) -> bool
#define ENGINE_STORAGE_FILE_LIST storage_file_list                  // (const char *pattern, char filenames[][256], uint16_t skip, uint16_t max_count) -> uint16_t
#define ENGINE_STORAGE_SIZE storage_file_size                       // (const char *file_path) -> size_t
#define ENGINE_STORAGE_FILE_OPEN storage_file_open                  // (const char *filename) -> void*
#define ENGINE_STORAGE_FILE_CLOSE storage_file_close                // (void *handle) -> void
#define ENGINE_STORAGE_FILE_SEEK storage_file_seek                  // (void *handle, size_t offset) -> bool
#define ENGINE_STORAGE_READ_FILE_CHUNK storage_file_read_file_chunk // (void *handle, void *buffer, size_t buffer_size) -> size_t
#define ENGINE_ALLOW_STORAGE_SPRITES 1                              // allow streaming sprites from storage
#endif

// psram
#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4)
#include "../lcd/lcd_config.h"
#include LCD_INCLUDE
#define ENGINE_USE_PSRAM 1
#define ENGINE_PSRAM_SIZE PSRAM_SIZE
#define ENGINE_PSRAM_BASE psram_next_free_addr
#define ENGINE_PSRAM_LIMIT PSRAM_SIZE
#define ENGINE_PSRAM_ADVANCE(address) (psram_next_free_addr = (address))
#define ENGINE_PSRAM_WRITE picoware_psram_write_data
#define ENGINE_PSRAM_READ picoware_psram_read_data
#endif
#if defined(DESKTOP) && defined(PICOWARE_SIM_PSRAM)
#include "../../Desktop/sim_psram.h"
#define ENGINE_USE_PSRAM 1
#define ENGINE_PSRAM_BASE psram_next_free_addr
#define ENGINE_PSRAM_ADVANCE(address) (psram_next_free_addr = (address))
#define ENGINE_PSRAM_SIZE PSRAM_SIZE
#define ENGINE_PSRAM_LIMIT PSRAM_SIZE
#define ENGINE_PSRAM_WRITE picoware_psram_write_data
#define ENGINE_PSRAM_READ picoware_psram_read_data
#endif

#if defined(PICOCALC) || (defined(DESKTOP) && defined(PICOWARE_SIM_PSRAM))
#define ENGINE_SPRITE3D_PSRAM_DEFAULT true
#else
#define ENGINE_SPRITE3D_PSRAM_DEFAULT false
#endif

// input
#include "../../input/input_config.h"
#include "../../input/input.h"
#define ENGINE_INPUT_INCLUDE INPUT_MP_INCLUDE
#define ENGINE_INPUT_READ() (input_char_to_button(INPUT_MP_READ()))

#define ENGINE_TEXTURE_CACHE_SLOTS 3

// sound
#include "../../picoware_boards/picoware_boards.h"
#if BOARD_HAS_AUDIO == 1
#define ENGINE_SOUND_INCLUDE "../../audio/audio.h"
// #define ENGINE_SOUND_PLAY_MONO_FREQUENCY sound_play_mono_frequency     // (int frequency, int duration_ms)
#define ENGINE_SOUND_PLAY_STEREO_FREQUENCY audio_play_sound_blocking // (int left_freq, int right_freq, int duration_ms)
#define ENGINE_SOUND_PLAY_PCM audio_push_samples                     // (const int16_t *samples, int count)
#define ENGINE_SOUND_PLAY_WAV audio_play_wav                         // (const char *path)
#define ENGINE_SOUND_STOP audio_stop                                 // () -> void
#endif
