/*
Author: JBlanked
License: GPL-3.0 License
Source: https://github.com/jblanked/Picoware
*/

#include "http_mp.h"
#include "py/nlr.h"
#include "../log/log_mp.h"
#include "../micropython/micropython_mp.h"
#include "../view_manager/view_manager_mp.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static mp_obj_t http_mp_instance = MP_OBJ_NULL;
static bool http_mp_initialized = false;
static bool http_mp_request_started = false;

static bool header_name_is(const char *name, size_t len, const char *needle)
{
    size_t nlen = strlen(needle);
    return len == nlen && strncasecmp(name, needle, nlen) == 0;
}

static void add_header(mp_obj_t dict, const char *key, size_t key_len,
                       const char *value, size_t value_len)
{
    mp_obj_dict_store(dict, mp_obj_new_str(key, key_len),
                      mp_obj_new_str(value, value_len));
}

static void add_header_literal(mp_obj_t dict, const char *key, const char *value)
{
    add_header(dict, key, strlen(key), value, strlen(value));
}

static void mark_header_flags(const char *key, size_t key_len,
                              bool *has_ua, bool *has_accept,
                              bool *has_ctype, bool *has_setting)
{
    if (has_ua && header_name_is(key, key_len, "User-Agent"))
        *has_ua = true;
    if (has_accept && header_name_is(key, key_len, "Accept"))
        *has_accept = true;
    if (has_ctype && header_name_is(key, key_len, "Content-Type"))
        *has_ctype = true;
    if (has_setting && header_name_is(key, key_len, "Setting"))
        *has_setting = true;
}

// Parse JSON object headers.
static bool parse_json_headers(const char *headers, mp_obj_t dict,
                               bool *has_ua, bool *has_accept,
                               bool *has_ctype, bool *has_setting)
{
    const char *p = headers;
    while (*p && isspace((unsigned char)*p))
        p++;
    if (*p != '{')
        return false;
    p++;
    while (*p)
    {
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p == '}')
            return true;
        if (*p != '"')
            return false;
        const char *key = ++p;
        while (*p && *p != '"')
        {
            if (*p == '\\' && p[1] != '\0')
                p += 2;
            else
                p++;
        }
        if (*p != '"')
            return false;
        size_t key_len = (size_t)(p - key);
        p++;
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p != ':')
            return false;
        p++;
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p != '"')
            return false;
        const char *value = ++p;
        while (*p && *p != '"')
        {
            if (*p == '\\' && p[1] != '\0')
                p += 2;
            else
                p++;
        }
        if (*p != '"')
            return false;
        size_t value_len = (size_t)(p - value);
        p++;
        if (key_len == 0)
            return false;
        add_header(dict, key, key_len, value, value_len);
        mark_header_flags(key, key_len, has_ua, has_accept, has_ctype, has_setting);
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p == ',')
        {
            p++;
            continue;
        }
        if (*p == '}')
            return true;
        return false;
    }
    return false;
}

// Parse "Key: value" lines.
static void parse_raw_headers(const char *headers, mp_obj_t dict,
                              bool *has_ua, bool *has_accept,
                              bool *has_ctype, bool *has_setting)
{
    const char *p = headers;
    while (*p)
    {
        while (*p && (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t'))
            p++;
        if (!*p)
            break;
        const char *line_start = p;
        const char *line_end = p;
        while (*line_end && *line_end != '\n')
            line_end++;
        while (line_end > line_start &&
               (line_end[-1] == '\r' || line_end[-1] == ' ' || line_end[-1] == '\t'))
            line_end--;
        const char *colon = memchr(line_start, ':', (size_t)(line_end - line_start));
        if (colon)
        {
            const char *key = line_start;
            const char *key_end = colon;
            while (key_end > key && (key_end[-1] == ' ' || key_end[-1] == '\t'))
                key_end--;
            const char *value = colon + 1;
            while (value < line_end && (*value == ' ' || *value == '\t'))
                value++;
            if (key_end > key && value <= line_end)
            {
                add_header(dict, key, (size_t)(key_end - key),
                           value, (size_t)(line_end - value));
                mark_header_flags(key, (size_t)(key_end - key),
                                  has_ua, has_accept, has_ctype, has_setting);
            }
        }
        p = (*line_end == '\n') ? line_end + 1 : line_end;
    }
}

// Build header dict, add defaults.
static mp_obj_t build_headers(const char *headers, bool has_payload)
{
    mp_obj_t dict = mp_obj_new_dict(0);
    bool has_ua = false;
    bool has_accept = false;
    bool has_ctype = false;
    bool has_setting = false;
    if (headers && headers[0])
    {
        const char *h = headers;
        while (*h && isspace((unsigned char)*h))
            h++;
        if (*h == '{')
        {
            if (!parse_json_headers(headers, dict, &has_ua, &has_accept,
                                    &has_ctype, &has_setting))
            {
                LOG_MESSAGE("[Http] Invalid JSON headers\n");
                return MP_OBJ_NULL;
            }
        }
        else
        {
            parse_raw_headers(headers, dict, &has_ua, &has_accept,
                              &has_ctype, &has_setting);
        }
    }
    if (!has_ua)
        add_header_literal(dict, "User-Agent", "Raspberry Pi Pico W");
    if (!has_accept)
        add_header_literal(dict, "Accept", "application/json, text/plain, */*");
    if (!has_setting)
        add_header_literal(dict, "Setting", "X-Flipper-Redirect");
    if (has_payload && !has_ctype)
        add_header_literal(dict, "Content-Type", "application/json");
    return dict;
}

static void http_mp_init(void)
{
    if (http_mp_initialized)
    {
        return;
    }
    if (view_manager_global == mp_const_none || view_manager_global == MP_OBJ_NULL)
    {
        LOG_MESSAGE("[Http] View manager not initialized\n");
        return;
    }
    mp_obj_t args[3] = {
        mp_obj_new_int(4 * 1024), // chunk_size
        mp_const_none,            // thread_manager
        view_manager_global,      // view_manager
    };
    http_mp_instance = micropython_load_module("picoware.system.http", MP_QSTR_HTTP, args, 3);
    if (http_mp_instance == MP_OBJ_NULL)
    {
        return;
    }
    http_mp_initialized = true;
    http_mp_request_started = false;
}

bool http_send_request(const char *url, const char *method,
                       const char *headers, const char *payload)
{
    if (!url || !url[0] || !method || !method[0])
        return false;
    if (!http_mp_initialized)
        http_mp_init();
    if (!http_mp_initialized || http_mp_instance == MP_OBJ_NULL)
    {
        LOG_MESSAGE("[Http] HTTP module not initialized\n");
        return false;
    }
    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        nlr_pop();
        return false;
    }
    mp_obj_t headers_dict = build_headers(headers, payload && payload[0]);
    if (headers_dict == MP_OBJ_NULL)
    {
        nlr_pop();
        return false;
    }
    mp_obj_t http_request_async_fun = mp_load_attr(http_mp_instance, MP_QSTR_request_async);
    mp_obj_t args[4] = {
        mp_obj_new_str(method, strlen(method)),                             // method
        mp_obj_new_str(url, strlen(url)),                                   // url
        payload ? mp_obj_new_str(payload, strlen(payload)) : mp_const_none, // payload
        headers_dict,                                                       // headers
    };
    mp_obj_t result = mp_call_function_n_kw(http_request_async_fun, 4, 0, args);
    nlr_pop();
    bool started = mp_obj_is_true(result);
    if (started)
        http_mp_request_started = true;
    return started;
}

bool http_file_download(const char *url, const char *destination_path)
{
    if (!url || !url[0] || !destination_path || !destination_path[0])
        return false;
    if (!http_mp_initialized)
        http_mp_init();
    if (!http_mp_initialized || http_mp_instance == MP_OBJ_NULL)
    {
        LOG_MESSAGE("[Http] HTTP module not initialized\n");
        return false;
    }
    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        nlr_pop();
        return false;
    }
    mp_obj_t headers_dict = build_headers(
        "Accept: application/octet-stream, */*\r\n"
        "Content-Type: application/octet-stream\r\n",
        false);
    if (headers_dict == MP_OBJ_NULL)
    {
        nlr_pop();
        return false;
    }
    mp_obj_t storage = mp_load_attr(view_manager_global, qstr_from_str("storage"));
    if (storage == MP_OBJ_NULL || storage == mp_const_none)
    {
        LOG_MESSAGE("[Http] Storage not available\n");
        nlr_pop();
        return false;
    }
    mp_obj_t get_async_fun = mp_load_attr(http_mp_instance, MP_QSTR_get_async);
    mp_obj_t args[7] = {
        mp_obj_new_str(url, strlen(url)), // url
        MP_OBJ_NEW_QSTR(qstr_from_str("headers")),
        headers_dict,
        MP_OBJ_NEW_QSTR(qstr_from_str("save_to_file")),
        mp_obj_new_str(destination_path, strlen(destination_path)),
        MP_OBJ_NEW_QSTR(qstr_from_str("storage")),
        storage,
    };
    mp_obj_t result = mp_call_function_n_kw(get_async_fun, 1, 3, args);
    nlr_pop();
    bool started = mp_obj_is_true(result);
    if (started)
        http_mp_request_started = true;
    return started;
}

bool http_is_finished(void)
{
    if (!http_mp_initialized || http_mp_instance == MP_OBJ_NULL ||
        !http_mp_request_started)
        return true; // no request in progress
    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        nlr_pop();
        return true;
    }
    mp_obj_t result = mp_load_attr(http_mp_instance, MP_QSTR_is_finished);
    nlr_pop();
    return mp_obj_is_true(result);
}

bool http_get_http_response(char *buffer, size_t buffer_size)
{
    if (!buffer || buffer_size == 0 || !http_mp_initialized ||
        http_mp_instance == MP_OBJ_NULL || !http_mp_request_started)
        return false;
    if (!http_is_finished())
        return false;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        nlr_pop();
        return false;
    }
    mp_obj_t response = mp_load_attr(http_mp_instance, MP_QSTR_response);
    if (response == MP_OBJ_NULL || response == mp_const_none)
    {
        LOG_MESSAGE("[Http] HTTP response not available\n");
        nlr_pop();
        return false;
    }
    mp_obj_t text = mp_load_attr(response, MP_QSTR_text);
    if (text == MP_OBJ_NULL || text == mp_const_none)
    {
        LOG_MESSAGE("[Http] HTTP response text not available\n");
        nlr_pop();
        return false;
    }
    size_t len;
    const char *data = mp_obj_str_get_data(text, &len);
    if (!data)
    {
        nlr_pop();
        return false;
    }
    size_t copy_len = len < buffer_size - 1 ? len : buffer_size - 1;
    memcpy(buffer, data, copy_len);
    buffer[copy_len] = '\0';
    nlr_pop();
    return true;
}

void http_deinit(void)
{
    if (!http_mp_initialized || http_mp_instance == MP_OBJ_NULL)
        return;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) != 0)
    {
        nlr_pop();
    }
    else
    {
        mp_obj_t close_method = mp_load_attr(http_mp_instance, MP_QSTR_close);
        mp_call_function_0(close_method);
        nlr_pop();
    }
    micropython_unload_module(http_mp_instance);
    http_mp_instance = MP_OBJ_NULL;
    http_mp_initialized = false;
    http_mp_request_started = false;
}