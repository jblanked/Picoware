// Enable file execution through the simulated SD bridge for this binding.
// The compiler's separate filesystem helpers do not use the firmware FAT driver.
#define C_STORAGE_ENABLED
#include "../../../c/c_mp.c"
