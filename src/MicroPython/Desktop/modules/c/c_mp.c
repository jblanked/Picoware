#include "py/objstr.h" // mp_obj_is_str_or_bytes in the shared C binding

// Enable file execution through the simulated SD bridge for this binding.
// The compiler's separate filesystem helpers do not use the firmware FAT driver.
#define C_STORAGE_ENABLED
#include "../../../c/c_mp.c"
