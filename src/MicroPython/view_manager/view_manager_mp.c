#include "view_manager_mp.h"
#include "../lcd/lcd_config.h"
#include LCD_INCLUDE

mp_obj_t view_manager_global = MP_OBJ_NULL;

void view_manager_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "ViewManager(active=%s, stack_depth=%u, view_count=%u)",
              self->_active ? "true" : "false",
              self->_stack_depth,
              self->_view_count);
}

mp_obj_t view_manager_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // no arguments
    mp_arg_check_num(n_args, n_kw, 0, 0, true);
    view_manager_mp_obj_t *self = mp_obj_malloc_with_finaliser(view_manager_mp_obj_t, &view_manager_mp_type);
    self->base.type = &view_manager_mp_type;
    self->_active = true;
    self->_background_color = 0x0000;
    self->_foreground_color = 0xFFFF;
    self->_current_view = mp_const_none;
    self->_selected_color = 0x001F;
    self->_stack_depth = 0;
    self->_thread_manager = mp_const_none;
    self->_view_count = 0;
    self->views = mp_obj_new_list(10, NULL);
    self->view_stack = mp_obj_new_list(10, NULL);
    view_manager_global = MP_OBJ_FROM_PTR(self);
    return view_manager_global;
}

mp_obj_t view_manager_mp_del(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        self->_active = false;
        self->_current_view = mp_const_none;
        self->_stack_depth = 0;
        self->_thread_manager = mp_const_none;
        self->_view_count = 0;
        self->views = mp_obj_new_list(0, NULL);
        self->view_stack = mp_obj_new_list(0, NULL);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_del_obj, view_manager_mp_del);

void view_manager_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (!self)
        return;
    if (destination[0] == MP_OBJ_NULL)
    {
        switch (attribute)
        {
        case MP_QSTR__active:
            destination[0] = mp_obj_new_bool(self->_active);
            break;
        case MP_QSTR__background_color:
            destination[0] = mp_obj_new_int(self->_background_color);
            break;
        case MP_QSTR__current_view:
            destination[0] = self->_current_view;
            break;
        case MP_QSTR__foreground_color:
            destination[0] = mp_obj_new_int(self->_foreground_color);
            break;
        case MP_QSTR__selected_color:
            destination[0] = mp_obj_new_int(self->_selected_color);
            break;
        case MP_QSTR__stack_depth:
            destination[0] = mp_obj_new_int(self->_stack_depth);
            break;
        case MP_QSTR_thread_manager:
        case MP_QSTR__thread_manager:
            destination[0] = self->_thread_manager;
            break;
        case MP_QSTR__view_count:
            destination[0] = mp_obj_new_int(self->_view_count);
            break;
        case MP_QSTR_views:
            destination[0] = self->views;
            break;
        case MP_QSTR_view_stack:
            destination[0] = self->view_stack;
            break;
        case MP_QSTR___del__:
            destination[0] = MP_OBJ_FROM_PTR(&view_manager_mp_del_obj);
            destination[1] = self_in;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL;
            break;
        };
    }
    else
    {
        switch (attribute)
        {
        case MP_QSTR__active:
            view_manager_mp_set_active(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__background_color:
            view_manager_mp_set_background_color(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__current_view:
            view_manager_mp_set_current_view(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__foreground_color:
            view_manager_mp_set_foreground_color(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__selected_color:
            view_manager_mp_set_selected_color(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__stack_depth:
            view_manager_mp_set_stack_depth(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__view_count:
            view_manager_mp_set_view_count(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR__thread_manager:
            view_manager_mp_set_thread_manager(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR_views:
            view_manager_mp_set_views(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        case MP_QSTR_view_stack:
            view_manager_mp_set_view_stack(self_in, destination[1]);
            destination[0] = MP_OBJ_NULL;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL;
            break;
        };
    }
}

mp_obj_t view_manager_mp_set_active(mp_obj_t self_in, mp_obj_t active)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_active = mp_obj_is_true(active);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_active_obj, view_manager_mp_set_active);

mp_obj_t view_manager_mp_set_background_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_background_color = mp_obj_get_int(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_background_color_obj, view_manager_mp_set_background_color);

mp_obj_t view_manager_mp_set_current_view(mp_obj_t self_in, mp_obj_t view)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_current_view = view;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_current_view_obj, view_manager_mp_set_current_view);

mp_obj_t view_manager_mp_set_foreground_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_foreground_color = mp_obj_get_int(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_foreground_color_obj, view_manager_mp_set_foreground_color);

mp_obj_t view_manager_mp_set_selected_color(mp_obj_t self_in, mp_obj_t color)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_selected_color = mp_obj_get_int(color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_selected_color_obj, view_manager_mp_set_selected_color);

mp_obj_t view_manager_mp_set_stack_depth(mp_obj_t self_in, mp_obj_t depth)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_stack_depth = mp_obj_get_int(depth);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_stack_depth_obj, view_manager_mp_set_stack_depth);

mp_obj_t view_manager_mp_set_thread_manager(mp_obj_t self_in, mp_obj_t thread_manager)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_thread_manager = thread_manager;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_thread_manager_obj, view_manager_mp_set_thread_manager);

mp_obj_t view_manager_mp_set_view_count(mp_obj_t self_in, mp_obj_t count)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->_view_count = mp_obj_get_int(count);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_view_count_obj, view_manager_mp_set_view_count);

mp_obj_t view_manager_mp_set_views(mp_obj_t self_in, mp_obj_t views)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->views = views;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_views_obj, view_manager_mp_set_views);

mp_obj_t view_manager_mp_set_view_stack(mp_obj_t self_in, mp_obj_t view_stack)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
        self->view_stack = view_stack;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_set_view_stack_obj, view_manager_mp_set_view_stack);

mp_obj_t view_manager_mp_clear(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        LCD_MP_CLEAR(self->_background_color);
        LCD_SWAP();
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_obj, view_manager_mp_clear);

mp_obj_t view_manager_mp_clear_stack(mp_obj_t self_in)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        size_t length = mp_obj_get_int(mp_obj_len(self->view_stack));
        for (size_t i = 0; i < length; ++i)
        {
            mp_obj_subscr(self->view_stack, MP_OBJ_NEW_SMALL_INT(i), mp_const_none);
        }
        self->_stack_depth = 0;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(view_manager_mp_clear_stack_obj, view_manager_mp_clear_stack);

mp_obj_t view_manager_mp_get_view(mp_obj_t self_in, mp_obj_t view_name)
{
    view_manager_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self)
    {
        mp_obj_t item;
        mp_obj_iter_buf_t iter_buf;
        mp_obj_t iterable = mp_getiter(self->views, &iter_buf);
        while ((item = mp_iternext(iterable)) != MP_OBJ_STOP_ITERATION)
        {
            if (item == mp_const_none)
                continue;
            mp_obj_t name = mp_load_attr(item, MP_QSTR_name);
            if (strcmp(mp_obj_str_get_str(name), mp_obj_str_get_str(view_name)) == 0)
            {
                return item;
            }
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(view_manager_mp_get_view_obj, view_manager_mp_get_view);

static const mp_rom_map_elem_t view_manager_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_set_active), MP_ROM_PTR(&view_manager_mp_set_active_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_background_color), MP_ROM_PTR(&view_manager_mp_set_background_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_current_view), MP_ROM_PTR(&view_manager_mp_set_current_view_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_foreground_color), MP_ROM_PTR(&view_manager_mp_set_foreground_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_selected_color), MP_ROM_PTR(&view_manager_mp_set_selected_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_stack_depth), MP_ROM_PTR(&view_manager_mp_set_stack_depth_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_thread_manager), MP_ROM_PTR(&view_manager_mp_set_thread_manager_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_count), MP_ROM_PTR(&view_manager_mp_set_view_count_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_views), MP_ROM_PTR(&view_manager_mp_set_views_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_view_stack), MP_ROM_PTR(&view_manager_mp_set_view_stack_obj)},
    //
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&view_manager_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_stack), MP_ROM_PTR(&view_manager_mp_clear_stack_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_view), MP_ROM_PTR(&view_manager_mp_get_view_obj)},
};
static MP_DEFINE_CONST_DICT(view_manager_mp_locals_dict, view_manager_mp_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    view_manager_mp_type,
    MP_QSTR_ViewManager,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, view_manager_mp_print,
    make_new, view_manager_mp_make_new,
    attr, view_manager_mp_attr,
    locals_dict, &view_manager_mp_locals_dict);

static const mp_rom_map_elem_t view_manager_mp_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_view_manager)},
    {MP_ROM_QSTR(MP_QSTR_ViewManager), MP_ROM_PTR(&view_manager_mp_type)},
};
static MP_DEFINE_CONST_DICT(view_manager_mp_globals, view_manager_mp_globals_table);

const mp_obj_module_t view_manager_mp_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&view_manager_mp_globals,
};

MP_REGISTER_MODULE(MP_QSTR_view_manager, view_manager_mp_module);