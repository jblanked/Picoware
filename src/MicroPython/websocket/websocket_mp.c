/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/

#include "websocket_mp.h"
#include "py/nlr.h"
#include "../log/log_mp.h"
#include <stdio.h>

// Stack for the connection thread. A TLS handshake needs about 4 KB, and Wi-Fi
// interrupts can run on top of it. HTTP requests use the same size.
#define WEBSOCKET_STACK_SIZE (8 * 1024)

// GC root slots — scanned by the GC on every collection, no runtime
// register/deregister needed.  Mirror variables keep the local fast-path.
MP_REGISTER_ROOT_POINTER(mp_obj_t websocket_mp_class);
MP_REGISTER_ROOT_POINTER(mp_obj_t websocket_mp_instance);

static mp_obj_t websocket_mp_class = MP_OBJ_NULL;    // the WebSocketAsync class  (cached, reused)
static mp_obj_t websocket_mp_instance = MP_OBJ_NULL; // live WebSocketAsync(uri) instance
static bool websocket_mp_initialized = false;

// Full teardown — releases both class and instance.
static void websocket_mp_deinit(void)
{
    websocket_mp_instance = MP_STATE_VM(websocket_mp_instance) = MP_OBJ_NULL;
    websocket_mp_class = MP_STATE_VM(websocket_mp_class) = MP_OBJ_NULL;
    websocket_mp_initialized = false;
}

// Imports and caches the WebSocketAsync class (once per power-on).
// The instance is created separately in http_websocket_start().
static bool websocket_mp_init(void)
{
    if (websocket_mp_initialized)
    {
        return true;
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }

    // from picoware.system.websocket import WebSocketAsync
    mp_obj_t import_name = mp_obj_new_str("picoware.system.websocket", strlen("picoware.system.websocket"));
    mp_obj_t import_fromlist = mp_obj_new_list(1, NULL);
    mp_obj_list_append(import_fromlist, MP_OBJ_NEW_QSTR(MP_QSTR_WebSocketAsync));
    mp_obj_t websocket_mod = mp_import_name(mp_obj_str_get_qstr(import_name), import_fromlist, MP_OBJ_NEW_SMALL_INT(0));
    websocket_mp_class = MP_STATE_VM(websocket_mp_class) = mp_load_attr(websocket_mod, MP_QSTR_WebSocketAsync);

    websocket_mp_initialized = true;
    nlr_pop();
    return true;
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
    if (!websocket_mp_init())
    {
        return false;
    }

    // Refuse to start a second connection without stopping the first
    if (websocket_mp_instance != MP_OBJ_NULL)
    {
        return false;
    }

    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        return false;
    }

    // instance = WebSocketAsync(url, stack_size=WEBSOCKET_STACK_SIZE)
    mp_obj_t args[] = {
        mp_obj_new_str(url, strlen(url)),
        MP_OBJ_NEW_QSTR(MP_QSTR_stack_size),
        MP_OBJ_NEW_SMALL_INT(WEBSOCKET_STACK_SIZE),
    };
    websocket_mp_instance = MP_STATE_VM(websocket_mp_instance) = mp_call_function_n_kw(websocket_mp_class, 1, 1, args);

    // instance.connect()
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
        // Null the instance even on failure to avoid a dangling reference
        websocket_mp_instance = MP_STATE_VM(websocket_mp_instance) = MP_OBJ_NULL;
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