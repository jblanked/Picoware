#pragma once
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

#if defined(PICOCALC_ESP32_P4)
#include "../PicoCalc/sd/storage.h"
static inline size_t storage_read(const char *file_path, char *buffer, size_t buffer_size)
{
    size_t bytes_read = storage_file_read(file_path, buffer, buffer_size);
    if (bytes_read < buffer_size)
    {
        buffer[bytes_read] = '\0';
    }
    return bytes_read;
}
#else
#if defined(WAVESHARE_1_43) || defined(WAVESHARE_3_49) || defined(PICOCALC) || defined(PICO_DUO)
#include "../sd/fat32.h"
#endif

#include "../log/log_mp.h"

#ifndef PRINT
#define PRINT(...) LOG_MESSAGE(__VA_ARGS__)
#endif

    static inline size_t storage_read(const char *file_path, char *buffer, size_t buffer_size)
    {
        if (!fat32_is_mounted())
        {
            fat32_error_t err = fat32_mount();
            if (err != FAT32_OK)
            {
                PRINT("Failed to mount SD card: %s\n", fat32_error_string(err));
                return 0;
            }
        }
        fat32_file_t file;
        fat32_error_t err = fat32_open(&file, file_path);
        if (err != FAT32_OK)
        {
            PRINT("Failed to open file for reading: %s\n", fat32_error_string(err));
            return 0;
        }
        size_t bytes_read = 0;
        bool status = fat32_read(&file, buffer, buffer_size, &bytes_read) == FAT32_OK;
        buffer[bytes_read] = '\0'; // Null-terminate the buffer
        fat32_close(&file);
        return status ? bytes_read : 0;
    }
#endif

#ifdef __cplusplus
}
#endif
