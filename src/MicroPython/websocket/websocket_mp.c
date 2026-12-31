/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/

#include "websocket_mp.h"
#include "py/nlr.h"
#include "../log/log_mp.h"
#include "../micropython/micropython_mp.h"
#include "../view_manager/view_manager_mp.h"
#include <stdio.h>

#define WEBSOCKET_STACK_SIZE (8 * 1024)

static mp_obj_t websocket_mp_instance = MP_OBJ_NULL;
static bool websocket_mp_initialized = false;

static void websocket_mp_deinit(void)
{
    micropython_unload_module(websocket_mp_instance);
    websocket_mp_instance = MP_OBJ_NULL;
    websocket_mp_initialized = false;
}

static void websocket_mp_init(const char *url)
{
    if (websocket_mp_initialized)
    {
        return;
    }
    if (view_manager_global == mp_const_none || view_manager_global == MP_OBJ_NULL)
    {
        LOG_MESSAGE("[WebSocket] View manager not initialized\n");
        return;
    }
    mp_obj_t native_view = mp_obj_cast_to_native_base(view_manager_global, MP_OBJ_FROM_PTR(&view_manager_mp_type));
    view_manager_mp_obj_t *view_manager = native_view == MP_OBJ_NULL ? NULL : (view_manager_mp_obj_t *)MP_OBJ_TO_PTR(native_view);
    if (view_manager == NULL)
    {
        LOG_MESSAGE("[WebSocket] Failed to get native view manager\n");
        return;
    }
    // instance = WebSocketAsync(url, stack_size=WEBSOCKET_STACK_SIZE)
    mp_obj_t args[6] = {
        mp_obj_new_str(url, strlen(url)),     // uri
        mp_const_none,                        // headers
        mp_obj_new_float(10.0),               // timeout
        mp_const_none,                        // on_receive callback
        view_manager->_thread_manager,        // thread manager
        mp_obj_new_int(WEBSOCKET_STACK_SIZE), // stack size
    };
    websocket_mp_instance = micropython_load_module("picoware.system.websocket", MP_QSTR_WebSocketAsync, args, 6);
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return;
    }
    websocket_mp_initialized = true;
}

// Write the reason a connection failed to the log.
static void websocket_mp_log_error(void)
{
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0)
    {
        mp_obj_t error = mp_load_attr(websocket_mp_instance, MP_QSTR_error);
        if (mp_obj_is_str(error) && mp_obj_is_true(error))
        {
            LOG_MESSAGE("[WebSocket] %s\n", mp_obj_str_get_str(error));
        }
        nlr_pop();
    }
}

bool http_websocket_start(const char *url, uint16_t port)
{
    websocket_mp_init(url);
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return false;
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }
    // WebSocketAsync.connect()
    mp_obj_t connect_method = mp_load_attr(websocket_mp_instance, MP_QSTR_connect);
    bool started = mp_obj_is_true(mp_call_function_0(connect_method));
    nlr_pop();

    if (!started)
    {
        websocket_mp_log_error();
        websocket_mp_deinit();
    }
    return started;
}

bool http_websocket_stop(void)
{
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return false; // no active instance
    }

    websocket_mp_log_error();

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        websocket_mp_deinit();
        return false;
    }

    mp_obj_t close_method = mp_load_attr(websocket_mp_instance, MP_QSTR_close);
    mp_call_function_0(close_method);
    nlr_pop();
    websocket_mp_deinit();
    return true;
}

bool http_websocket_send(const char *message)
{
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return false; // no active instance
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }

    mp_obj_t send_method = mp_load_attr(websocket_mp_instance, MP_QSTR_send);
    mp_obj_t message_obj = mp_obj_new_str(message, strlen(message));
    mp_obj_t sent = mp_call_function_1(send_method, message_obj);
    nlr_pop();
    return mp_obj_is_true(sent);
}

bool http_websocket_is_connected(void)
{
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return false; // no active instance
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }

    mp_obj_t is_connected_attr = mp_load_attr(websocket_mp_instance, MP_QSTR_is_connected);
    nlr_pop();
    return mp_obj_is_true(is_connected_attr);
}

bool http_get_websocket_response(char *buffer, size_t buffer_size)
{
    if (websocket_mp_instance == MP_OBJ_NULL)
    {
        return false; // no active instance
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }

    mp_obj_t last_received = mp_load_attr(websocket_mp_instance, MP_QSTR_last_received);
    if (last_received == mp_const_none)
    {
        nlr_pop();
        return false; // no message waiting
    }

    const char *response_str = mp_obj_str_get_str(last_received);
    snprintf(buffer, buffer_size, "%s", response_str);
    mp_obj_t clear_method = mp_load_attr(websocket_mp_instance, MP_QSTR_clear);
    mp_call_function_0(clear_method);
    nlr_pop();
    return true;
}