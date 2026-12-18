/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/

#pragma once

#include "py/runtime.h"
#include "py/obj.h"
#include "py/objarray.h"
#include "py/mphal.h"

#define BOARD_PICOCALC_PICO 0
#define BOARD_PICOCALC_PICOW 1
#define BOARD_PICOCALC_PICO_2 2
#define BOARD_PICOCALC_PICO_2W 3
#define BOARD_WAVESHARE_1_28_RP2350 4
#define BOARD_WAVESHARE_1_43_RP2350 5
#define BOARD_WAVESHARE_3_49_RP2350 6
#define BOARD_PICOCALC_PIMORONI_2W 7
#define BOARD_CROWPANEL_10_1 8
#define BOARD_CARDPUTER 9
#define BOARD_WAVESHARE_2_06 10
#define BOARD_PANCAKE 11
#define BOARD_FLIPPER_ZERO 12
#define BOARD_V8 13
#define BOARD_WAVESHARE_1_69_RP2350 14
#define BOARD_DESKTOP 15
#define BOARD_PICO_DUO 16
#define BOARD_POOM 17
#define BOARD_WAVESHARE_C6_2_06 18
#define BOARD_CROWPANEL_WATCH_2_01 19
#define BOARD_WAVESHARE_C5_3_5 20
#define BOARD_PICOCALC_ESP32_P4 21
#define BOARD_CARDPUTER_ZERO 22

#if defined(DESKTOP)
#define BOARD_ID BOARD_DESKTOP
#define BOARD_HAS_PSRAM 0
#define BOARD_HAS_SD 1
#define BOARD_HAS_TOUCH 0
#define BOARD_HAS_WIFI 1
#define BOARD_HAS_AUDIO 1
#define BOARD_HAS_BLUETOOTH 0
#elif defined(WAVESHARE_1_28)
#define BOARD_ID BOARD_WAVESHARE_1_28_RP2350
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 0        // no sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 0     // no audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#elif defined(WAVESHARE_1_69)
#define BOARD_ID BOARD_WAVESHARE_1_69_RP2350
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 0        // no sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 0     // no audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#elif defined(WAVESHARE_1_43)
#define BOARD_ID BOARD_WAVESHARE_1_43_RP2350
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 0     // no audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#elif defined(WAVESHARE_3_49)
#define BOARD_ID BOARD_WAVESHARE_3_49_RP2350
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 0     // no audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#elif defined(PIMORONI_PICO_PLUS2W_RP2350)
// PicoCalc - Pimoroni 2 W
#define BOARD_ID BOARD_PICOCALC_PIMORONI_2W
#define BOARD_HAS_PSRAM 1     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(CARDPUTER)
// Cardputer ESP32-S3
#define BOARD_ID BOARD_CARDPUTER
#define BOARD_HAS_PSRAM 0     // no psram module in esp32 build yet
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // NS4168 (original) or ES8311 (ADV) over I2S
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#define BOARD_HAS_IR 1        // has infrared transmitter
#define BOARD_HAS_IR_RX 0     // no infrared receiver
#elif defined(WAVESHARE_C6_2_06)
// Waveshare ESP32-C6-Touch-AMOLED-2.06
#define BOARD_ID BOARD_WAVESHARE_C6_2_06
#define BOARD_HAS_PSRAM 0
#define BOARD_HAS_SD 0
#define BOARD_HAS_TOUCH 1
#define BOARD_HAS_WIFI 1
#define BOARD_HAS_AUDIO 1
#define BOARD_HAS_BLUETOOTH 1
#elif defined(WAVESHARE_2_06)
// Waveshare ESP32-S3-Touch-AMOLED-2.06
#define BOARD_ID BOARD_WAVESHARE_2_06
#define BOARD_HAS_PSRAM 0     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(CROWPANEL_WATCH_2_01)
// Elecrow CrowPanel 2.01-inch HMI ESP32-S3 watch display
#define BOARD_ID BOARD_CROWPANEL_WATCH_2_01
#define BOARD_HAS_PSRAM 0 // no external psram
#define BOARD_HAS_SD 0    // no SD-card slot
#define BOARD_HAS_TOUCH 1
#define BOARD_HAS_WIFI 1
#define BOARD_HAS_AUDIO 0 // audio APIs are not enabled for this target
#define BOARD_HAS_BLUETOOTH 1
#elif defined(PANCAKE)
// Marauder Pancake ESP32-C5
#define BOARD_ID BOARD_PANCAKE
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 0     // no audio module in esp32 build yet
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(WAVESHARE_C5_3_5)
// Waveshare ESP32-C5-Touch-LCD-3.5
#define BOARD_ID BOARD_WAVESHARE_C5_3_5
#define BOARD_HAS_PSRAM 0     // framebuffer uses PSRAM, but not the PSRAM API
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // ES8311 codec over I2S
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(V8)
// Marauder V8 ESP32-C5
#define BOARD_ID BOARD_V8
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 0     // no audio module in esp32 build yet
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(POOM)
// POOM ESP32-C5
#define BOARD_ID BOARD_POOM
#define BOARD_HAS_PSRAM 0     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // just has buzzer, no codec
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#define BOARD_HAS_IR 1        // has infrared transmitter
#define BOARD_HAS_IR_RX 1     // has infrared receiver
#elif defined(FLIPPER_ZERO)
// Flipper Zero (STM32WB55RG)
#define BOARD_ID BOARD_FLIPPER_ZERO
#define BOARD_HAS_PSRAM 0
#define BOARD_HAS_SD 1
#define BOARD_HAS_TOUCH 0
#define BOARD_HAS_WIFI 1
#define BOARD_HAS_AUDIO 0
#define BOARD_HAS_BLUETOOTH 1
#define BOARD_HAS_IR 1
#define BOARD_HAS_IR_RX 1
#elif defined(CROWPANEL_10_1)
// CrowPanel 10.1 ESP32-P4
#define BOARD_ID BOARD_CROWPANEL_10_1
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 0        // no sd module in esp32 build yet
#define BOARD_HAS_TOUCH 1     // has touch
#define BOARD_HAS_WIFI 0      // disabled... but it does have wifi (ESP-Hosted C6)
#define BOARD_HAS_AUDIO 0     // no audio module in esp32 build yet
#define BOARD_HAS_BLUETOOTH 0 // disabled... but it does have bluetooth (ESP-Hosted C6)
#elif defined(PICO_DUO)
// PicoDuo
#define BOARD_ID BOARD_PICO_DUO
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 0     // no audio module in esp32 build yet
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(PICOCALC_ESP32_P4)
#define BOARD_ID BOARD_PICOCALC_ESP32_P4
#define BOARD_HAS_PSRAM 1     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#elif defined(CARDPUTER_ZERO)
// Cardputer Zero (Linux aarch64)
#define BOARD_ID BOARD_CARDPUTER_ZERO
#define BOARD_HAS_PSRAM 0     // no psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#elif defined CYW43_WL_GPIO_LED_PIN
#define BOARD_HAS_PSRAM 1     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 1      // has wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 1 // has bluetooth
#ifdef PICO_RP2040
// PicoCalc - Pico W
#define BOARD_ID BOARD_PICOCALC_PICOW
#elif defined(PICO_RP2350)
// PicoCalc - Pico 2W
#define BOARD_ID BOARD_PICOCALC_PICO_2W
#endif
#else
#ifdef PICO_RP2040
#define BOARD_HAS_PSRAM 1     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
// PicoCalc - Pico
#define BOARD_ID BOARD_PICOCALC_PICO
#elif defined(PICO_RP2350)
// PicoCalc - Pico 2
#define BOARD_ID BOARD_PICOCALC_PICO_2
#define BOARD_HAS_PSRAM 1     // has psram
#define BOARD_HAS_SD 1        // has sd card
#define BOARD_HAS_TOUCH 0     // no touch
#define BOARD_HAS_WIFI 0      // no wifi
#define BOARD_HAS_AUDIO 1     // has audio
#define BOARD_HAS_BLUETOOTH 0 // no bluetooth
#endif
#endif

#ifndef BOARD_ID
#define BOARD_ID (-1)
#endif

#ifndef BOARD_HAS_PSRAM
#define BOARD_HAS_PSRAM 0
#endif

#ifndef BOARD_HAS_SD
#define BOARD_HAS_SD 0
#endif

#ifndef BOARD_HAS_TOUCH
#define BOARD_HAS_TOUCH 0
#endif

#ifndef BOARD_HAS_WIFI
#define BOARD_HAS_WIFI 0
#endif

#ifndef BOARD_HAS_AUDIO
#define BOARD_HAS_AUDIO 0
#endif

#ifndef BOARD_HAS_BLUETOOTH
#define BOARD_HAS_BLUETOOTH 0
#endif

#ifndef BOARD_HAS_IR
#define BOARD_HAS_IR 0
#endif

#ifndef BOARD_HAS_IR_RX
#define BOARD_HAS_IR_RX 0
#endif

#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4) || defined(CARDPUTER)
#define BOARD_HAS_KEYBOARD 1
#else
#define BOARD_HAS_KEYBOARD 0
#endif

#ifdef PICO_RP2040
#define BOARD_HAS_RP2040 1
#else
#define BOARD_HAS_RP2040 0
#endif

#ifdef PICO_RP2350
#define BOARD_HAS_RP2350 1
#else
#define BOARD_HAS_RP2350 0
#endif

#if defined(ESP_PLATFORM) || defined(CARDPUTER) || defined(CROWPANEL_10_1) || defined(CROWPANEL_WATCH_2_01) || defined(WAVESHARE_2_06) || defined(PANCAKE) || defined(V8) || defined(POOM) || defined(WAVESHARE_C6_2_06) || defined(WAVESHARE_C5_3_5) || defined(PICOCALC_ESP32_P4)
#define BOARD_HAS_ESP32 1
#else
#define BOARD_HAS_ESP32 0
#endif

#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4)
#define BOARD_HAS_PICOCALC 1
#else
#define BOARD_HAS_PICOCALC 0
#endif

mp_obj_t picoware_boards_get_current_display_size(void);
mp_obj_t picoware_boards_get_current_name(void);
mp_obj_t picoware_boards_get_device_name(void);
mp_obj_t picoware_boards_get_name(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_get_display_size(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_psram(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_sd_card(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_touch(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_wifi(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_audio(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_bluetooth(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_ir(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_has_ir_rx(mp_obj_t board_id_obj);
mp_obj_t picoware_boards_is_circular(mp_obj_t board_id_obj);
