#pragma once
#include "../../../ghouls/Ghouls/src/general.hpp"

// The desktop display height is dynamic; C++ member arrays need a constant
// bound. Reserve enough bands for the uint16_t display-coordinate range.
#undef GROUND_MAX_BANDS
#undef SKY_MAX_BANDS
#define GROUND_MAX_BANDS (UINT16_MAX / 2 / GROUND_ROWS + 1)
#define SKY_MAX_BANDS (UINT16_MAX / 2 / SKY_HORIZON_ROWS + 1)
