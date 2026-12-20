#pragma once

#if defined(DESKTOP)
#include "../Desktop/desktop_bridge.h"
#define storage_file_size desktop_storage_file_size
#define storage_file_read desktop_storage_file_read
#define storage_file_write desktop_storage_file_write
#elif defined(CROWPANEL_WATCH_2_01)
#include "../CrowPanel/ESP32S3-Watch-2.01/storage.h"
#define C_STORAGE_ENABLED
#elif defined(CARDPUTER)
#include "../Cardputer/sd/storage.h"
#elif defined(V8)
#include "../V8/sd/storage.h"
#elif defined(PANCAKE)
#include "../Pancake/sd/storage.h"
#elif defined(WAVESHARE_C5_3_5)
#include "../waveshare_c5_35/sd/storage.h"
#elif defined(PICOCALC_ESP32_P4)
#include "../PicoCalc/sd/storage.h"
#define C_STORAGE_ENABLED
#elif defined(WAVESHARE_2_06) && !defined(WAVESHARE_C6_2_06)
#include "../Waveshare/ESP32S3-Touch-LCD-2.06/sd/storage.h"
#define C_STORAGE_ENABLED
#elif defined(POOM)
#include "../Poom/sd/storage.h"
#elif !defined(WAVESHARE_1_28) && !defined(WAVESHARE_1_69) && !defined(WAVESHARE_C6_2_06)
#include "../sd/storage.h"
#include "../sd/fat32.h"
#define C_STORAGE_ENABLED
#endif