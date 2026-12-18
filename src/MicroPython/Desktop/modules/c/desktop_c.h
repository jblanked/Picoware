#pragma once

#include <stdint.h>
#include <stddef.h>

// Thumb calls to these unmapped addresses are serviced by the simulator.
#define DESKTOP_C_EXTERN 0x10000u
#define DESKTOP_C_FLOAT 0x11000u
#define DESKTOP_C_RETURN 0x12000u

int desktop_c_execute(const void *image, size_t size, uint32_t entry, int argc, char **argv);
const char *desktop_c_extern(unsigned index, unsigned *argc);
