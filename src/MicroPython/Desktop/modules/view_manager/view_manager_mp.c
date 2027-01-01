#include "../../../lcd/lcd_mp.h"
#include "../../../picoware_boards/picoware_boards.h"

// The simulator's Draw inherits from a Python LCD, so it has no native
// subobject. Keep the shared ViewManager's transition and scaling rules,
// passing the original object through to set_scaling without dereferencing it.
static const mp_obj_type_t desktop_lcd_marker;

static mp_obj_t desktop_native_base(mp_obj_t obj, mp_const_obj_t type)
{
    if (type != MP_OBJ_FROM_PTR(&desktop_lcd_marker))
        return mp_obj_cast_to_native_base(obj, type);
    mp_obj_t method[2];
    mp_load_method_maybe(obj, MP_QSTR_set_scaling, method);
    return method[0] != MP_OBJ_NULL ? obj : MP_OBJ_NULL;
}

void lcd_mp_set_scale(lcd_mp_obj_t *lcd, float x, float y, bool position)
{
    mp_obj_t args[5];
    mp_load_method(MP_OBJ_FROM_PTR(lcd), MP_QSTR_set_scaling, args);
    args[2] = mp_obj_new_float(x);
    args[3] = mp_obj_new_float(y);
    args[4] = mp_obj_new_bool(position);
    mp_call_method_n_kw(3, 0, args);
}

static mp_obj_t desktop_boards(void)
{
    return mp_import_name(MP_QSTR_picoware_boards, mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
}

mp_obj_t picoware_boards_get_display_size(mp_obj_t board_id)
{
    return mp_call_function_1(mp_load_attr(desktop_boards(), MP_QSTR_get_display_size), board_id);
}

#undef BOARD_ID
#undef LCD_MP_WIDTH
#undef LCD_MP_HEIGHT
#define BOARD_ID mp_obj_get_int(mp_load_attr(desktop_boards(), MP_QSTR_BOARD_ID))
#define LCD_MP_WIDTH desktop_lcd_width()
#define LCD_MP_HEIGHT desktop_lcd_height()
#define lcd_mp_type desktop_lcd_marker
#define mp_obj_cast_to_native_base desktop_native_base
#include "../../../view_manager/view_manager_mp.c"
