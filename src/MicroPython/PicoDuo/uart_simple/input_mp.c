#include "input_mp.h"
#include "pins.h"
#include "uart_simple.h"
#include "../../input/input_buttons.h"

static uart_simple_t *uart = NULL;
static uint8_t last_button = 0;

#include "../../log/log_mp.h"

#ifndef PRINT
#define PRINT(...) LOG_MESSAGE(__VA_ARGS__)
#endif

static void on_uart_rx()
{
    if (!uart)
        return;
    last_button = uart->buffer[0];
    uart_simple_reset(uart);
}

bool pico_duo_input_mp_init(void)
{
    if (uart != NULL)
    {
        return true;
    }

    uart_simple_t *new_uart = uart_simple_alloc();
    if (new_uart == NULL)
    {
        PRINT("Failed to allocate UART buffer");
        return false;
    }
    new_uart->callback = on_uart_rx;

    if (!uart_simple_init(new_uart))
    {
        PRINT("Failed to initialize UART");
        uart_simple_deinit(new_uart);
        uart = NULL;
        return false;
    }

    uart = new_uart;
    return true;
}

void pico_duo_input_mp_deinit(void)
{
    if (uart == NULL)
    {
        return;
    }
    uart_simple_deinit(uart);
    uart = NULL;
}

int pico_duo_input_mp_read(void)
{
    int button = BUTTON_NONE;
    switch (last_button)
    {
    case PICO_DUO_BUTTON_LPAD_UP:
    case PICO_DUO_BUTTON_RPAD_UP:
        button = BUTTON_UP;
        break;
    case PICO_DUO_BUTTON_LPAD_DOWN:
    case PICO_DUO_BUTTON_RPAD_DOWN:
        button = BUTTON_DOWN;
        break;
    case PICO_DUO_BUTTON_LPAD_LEFT:
    case PICO_DUO_BUTTON_RPAD_LEFT:
        button = BUTTON_LEFT;
        break;
    case PICO_DUO_BUTTON_LPAD_RIGHT:
    case PICO_DUO_BUTTON_RPAD_RIGHT:
        button = BUTTON_RIGHT;
        break;
    case PICO_DUO_BUTTON_A:
        button = BUTTON_CENTER;
        break;
    case PICO_DUO_BUTTON_B:
        button = BUTTON_BACK;
        break;
    default:
        button = BUTTON_NONE;
        break;
    }
    last_button = 0;
    return button;
}

mp_obj_t pico_duo_input_init(void)
{
    return mp_obj_new_bool(pico_duo_input_mp_init());
}
static MP_DEFINE_CONST_FUN_OBJ_0(pico_duo_input_init_obj, pico_duo_input_init);

mp_obj_t pico_duo_input_deinit(void)
{
    pico_duo_input_mp_deinit();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(pico_duo_input_deinit_obj, pico_duo_input_deinit);

mp_obj_t pico_duo_input_get_key(void)
{
    return mp_obj_new_int(pico_duo_input_mp_read());
}
static MP_DEFINE_CONST_FUN_OBJ_0(pico_duo_input_get_key_obj, pico_duo_input_get_key);

static const mp_rom_map_elem_t pico_duo_input_module_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_pico_duo_input)},
    {MP_ROM_QSTR(MP_QSTR_init), MP_ROM_PTR(&pico_duo_input_init_obj)},
    {MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&pico_duo_input_deinit_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_key), MP_ROM_PTR(&pico_duo_input_get_key_obj)},
};
static MP_DEFINE_CONST_DICT(pico_duo_input_module_globals,
                            pico_duo_input_module_globals_table);

const mp_obj_module_t pico_duo_input_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&pico_duo_input_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_pico_duo_input, pico_duo_input_module);
