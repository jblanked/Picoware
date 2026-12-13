#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#include "py/runtime.h"
#include "py/obj.h"

    bool pico_duo_input_mp_init(void);
    void pico_duo_input_mp_deinit(void);
    int pico_duo_input_mp_read(void);

    mp_obj_t pico_duo_input_init(void);
    mp_obj_t pico_duo_input_deinit(void);
    mp_obj_t pico_duo_input_get_key(void);

#ifdef __cplusplus
}
#endif
