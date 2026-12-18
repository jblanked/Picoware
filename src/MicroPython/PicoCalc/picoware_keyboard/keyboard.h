/*
Author: JBlanked
License: MIT License, GPL 3.0
Source: https://github.com/jblanked/Picoware/blob/dev/src/MicroPython/PicoCalc/picoware_keyboard/keyboard.h
*/

#pragma once

#if defined(PICOCALC_ESP32_P4)
#include <stdbool.h>
#include <stdint.h>
#else
#include "pico/stdlib.h"
#endif

// Keyboard key definitions
#define KEY_MOD_ALT (0xA1)
#define KEY_MOD_SHL (0xA2)
#define KEY_MOD_SHR (0xA3)
#define KEY_MOD_SYM (0xA4)
#define KEY_MOD_CTRL (0xA5)

#define KEY_STATE_IDLE (0)
#define KEY_STATE_PRESSED (1)
#define KEY_STATE_HOLD (2)
#define KEY_STATE_RELEASED (3)

#define KEY_BACKSPACE (0x08)
#define KEY_TAB (0x09)
#define KEY_ENTER (0x0A)
#define KEY_RETURN (0x0D)
#define KEY_SPACE (0x20)

#define KEY_ESC (0xB1)

#ifndef KEY_UP
#define KEY_UP (0xB5)
#endif
#ifndef KEY_DOWN
#define KEY_DOWN (0xB6)
#endif
#ifndef KEY_LEFT
#define KEY_LEFT (0xB4)
#endif
#ifndef KEY_RIGHT
#define KEY_RIGHT (0xB7)
#endif

#define KEY_BREAK (0xD0)
#define KEY_INSERT (0xD1)
#define KEY_HOME (0xD2)
#define KEY_DEL (0xD4)
#define KEY_END (0xD5)
#define KEY_PAGE_UP (0xD6)
#define KEY_PAGE_DOWN (0xD7)

#define KEY_CAPS_LOCK (0xC1)
#define KEY_CTRL_UP (0xC2)
#define KEY_CTRL_DOWN (0xC3)
#define KEY_CTRL_0 (0xE0)

#ifndef KEY_F1
#define KEY_F1 (0x81)
#endif
#ifndef KEY_F2
#define KEY_F2 (0x82)
#endif
#ifndef KEY_F3
#define KEY_F3 (0x83)
#endif
#ifndef KEY_F4
#define KEY_F4 (0x84)
#endif
#ifndef KEY_F5
#define KEY_F5 (0x85)
#endif
#ifndef KEY_F6
#define KEY_F6 (0x86)
#endif
#ifndef KEY_F7
#define KEY_F7 (0x87)
#endif
#ifndef KEY_F8
#define KEY_F8 (0x88)
#endif
#ifndef KEY_F9
#define KEY_F9 (0x89)
#endif
#ifndef KEY_F10
#define KEY_F10 (0x90)
#endif

#define KEY_POWER (0x91)

// Keyboard defaults
#define KBD_BUFFER_SIZE (32)
#if defined(PICOCALC_ESP32_P4)
#define KEYBOARD_POLL_MS (10) // poll keyboard every 10 ms
#else
#define KEYBOARD_POLL_MS (50) // poll keyboard every 50 ms
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    // Callback function type for when a key becomes available
    typedef void (*keyboard_key_available_callback_t)(void);

    // Global user interrupt flag
    extern volatile bool user_interrupt;

    // Keyboard Function prototypes
    bool keyboard_init(void);
    void keyboard_set_key_available_callback(keyboard_key_available_callback_t callback);
    bool keyboard_set_background_poll(bool enable);
    void keyboard_poll(void);
    bool keyboard_key_available(void);
    char keyboard_get_key(void);
    void keyboard_deinit(void);
    int keyboard_get_input(void);

    void keyboard_game_mode(bool enable);

#ifdef __cplusplus
}
#endif
