#pragma once

#include <stddef.h>
#include <stdint.h>

// Synthetic addresses the ESP32 interpreter services. The code generator
// loads these (with bit 0 set, for Thumb) into r3/r12 and branches with
// `blx` when it cannot emit a real host address, mirroring the Desktop
// Unicorn build. `cc_thumb_execute` dispatches them by index.
#define CC_THUMB_EXTERN 0x10000u
#define CC_THUMB_FLOAT 0x11000u
#define CC_THUMB_RETURN 0x12000u

// Execute Thumb code from `image` (the program space, `CC_PROGRAM_BASE`)
// starting at `entry` (an offset into `image`, Thumb bit set). `argc`/`argv`
// are pushed on the guest stack exactly as the native launch does. Returns
// the guest's r0, or -1 if the guest traps or runs off the end of the image.
int cc_thumb_execute(const void *image, size_t size, uint32_t entry, int argc, char **argv);
