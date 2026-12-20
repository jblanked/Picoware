#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef CARDPUTER
#define CC_THUMB_STACK_SIZE (8 * 1024)
#else
#define CC_THUMB_STACK_SIZE (32 * 1024)
#endif

// Shared BLX targets for Desktop and ESP32. Bit 0 selects Thumb mode.
#define CC_THUMB_EXTERN 0x10000u
#define CC_THUMB_FLOAT 0x11000u
#define CC_THUMB_RETURN 0x12000u

// Execute Thumb code from `image` (the program space, `CC_PROGRAM_BASE`)
// starting at `entry` (an address or offset into `image`). `argc`/`argv`
// are pushed on the guest stack exactly as the native launch does. Returns
// the guest's r0, or -1 if the guest traps or runs off the end of the image.
int cc_thumb_execute(const void *image, size_t size, uint32_t entry, int argc, char **argv);
