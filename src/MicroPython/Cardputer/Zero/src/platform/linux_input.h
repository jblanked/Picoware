#pragma once

#include "lvgl.h"

#include <cstdint>

namespace platform {

constexpr uint32_t kSpecialKeyBase = 0x200000U;
constexpr uint32_t kKeyPrintScreen = kSpecialKeyBase | 18U;
constexpr uint32_t kKeyHelp = kSpecialKeyBase | 19U;
constexpr uint32_t kKeyInsert = kSpecialKeyBase | 20U;
constexpr uint32_t kKeyPageUp = kSpecialKeyBase | 21U;
constexpr uint32_t kKeyPageDown = kSpecialKeyBase | 22U;
constexpr uint32_t kKeyF1 = kSpecialKeyBase | 32U; // F1 to F10 are consecutive

using GlobalKeyListener = bool (*)(uint32_t key, const char* key_name, bool long_pressed, void* user_data);
using RawKeyListener = void (*)(uint32_t key, bool pressed, void* user_data);

void init_key_input(lv_display_t* display);
void attach_key_router(lv_indev_t* indev);
void set_raw_key_listener(RawKeyListener listener, void* user_data);
void clear_raw_key_listener(RawKeyListener listener, void* user_data);
void set_global_key_listener(GlobalKeyListener listener, void* user_data);
void clear_global_key_listener(GlobalKeyListener listener, void* user_data);
const char* describe_key(uint32_t key);

} // namespace platform
