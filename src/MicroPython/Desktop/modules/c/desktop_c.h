#pragma once

#include <stdint.h>
#include <stddef.h>

#define DESKTOP_C_RAM_SIZE (512 * 1024)

typedef struct desktop_guest desktop_guest_t;

desktop_guest_t *desktop_c_create(const void *image, size_t size);
void desktop_c_destroy(desktop_guest_t *g);
void *desktop_c_ptr(desktop_guest_t *g, uint32_t address, size_t length);
uint32_t desktop_c_call(desktop_guest_t *g, const char *name, const uint32_t *args, uint32_t sp);
