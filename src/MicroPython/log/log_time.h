#pragma once
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

// time
#if defined(ESP_PLATFORM)
#include "esp_timer.h"
#define TIME_INCLUDE "freertos/FreeRTOS.h"
#define TIME_MILLIS esp_timer_get_time() / 1000
#define TIME_DELAY_MS(ms) vTaskDelay(pdMS_TO_TICKS(ms))
#elif defined(DESKTOP)
#include "py/mphal.h"
#define TIME_INCLUDE "py/mphal.h"
#define TIME_MILLIS mp_hal_ticks_ms()
#define TIME_DELAY_MS(ms) mp_hal_delay_ms(ms)
#else
#include "pico/time.h"
#define TIME_INCLUDE "py/runtime.h"
#define TIME_MILLIS to_ms_since_boot(get_absolute_time())
#define TIME_DELAY_MS(ms) sleep_ms(ms)
#endif

#ifdef __cplusplus
}
#endif