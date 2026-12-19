// Execute the firmware compiler's Thumb output. Only guest offsets cross the
// emulated ABI; display and storage calls use the existing Desktop bridges.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "desktop_c.h"
#include "desktop_bridge.h"
#include "../../../c/pshell/cc/cc.h"
#include "py/runtime.h"
#include <unicorn/unicorn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>

enum { RAM_SIZE = 512 * 1024, STACK_SIZE = 32 * 1024, PAGE_SIZE = 4096 };

typedef struct allocation {
    struct allocation *next;
    uint32_t start;
    uint32_t size;
} allocation_t;

typedef struct {
    uc_engine *cpu;
    uint8_t *ram;
    char *output;
    uint32_t base;
    uint32_t heap_start;
    allocation_t *allocations;
} guest_t;

static void check_cpu(uc_err error)
{
    if (error != UC_ERR_OK)
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("Desktop C: %s"), uc_strerror(error));
}

static uint32_t reg_read(guest_t *g, int reg)
{
    uint32_t val;
    check_cpu(uc_reg_read(g->cpu, reg, &val));
    return val;
}

static void reg_write(guest_t *g, int reg, uint32_t val) { check_cpu(uc_reg_write(g->cpu, reg, &val)); }

static void *guest_ptr(guest_t *g, uint32_t address, size_t length)
{
    uint32_t offset = address - g->base;
    if (offset >= RAM_SIZE || length > RAM_SIZE - offset)
        mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: address outside guest memory"));
    return g->ram + offset;
}

static char *guest_string(guest_t *g, uint32_t address)
{
    char *s = guest_ptr(g, address, 1);
    if (!memchr(s, 0, RAM_SIZE - (address - g->base)))
        mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: unterminated string"));
    return s;
}

static uint32_t guest_alloc(guest_t *g, uint64_t size, bool zero)
{
    if (size == 0 || size > RAM_SIZE)
        return 0;
    uint32_t aligned = (size + 7) & ~7u;
    uint32_t start = g->heap_start;
    allocation_t **slot = &g->allocations;
    while (*slot && (*slot)->start - start < aligned) {
        start = (*slot)->start + (*slot)->size;
        slot = &(*slot)->next;
    }
    if (start + aligned > g->base + RAM_SIZE - STACK_SIZE)
        return 0;
    allocation_t *block = malloc(sizeof(*block));
    if (!block)
        return 0;
    *block = (allocation_t){*slot, start, aligned};
    *slot = block;
    if (zero)
        memset(guest_ptr(g, start, aligned), 0, aligned);
    return start;
}

static void guest_free(guest_t *g, uint32_t address)
{
    if (!address)
        return;
    allocation_t **slot = &g->allocations;
    while (*slot && (*slot)->start != address)
        slot = &(*slot)->next;
    if (!*slot)
        mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: invalid free"));
    allocation_t *block = *slot;
    *slot = block->next;
    free(block);
}

typedef union {
    float f;
    uint32_t bits;
} float_word_t;

static uint32_t soft_float(guest_t *g, unsigned op, uint32_t a, uint32_t b)
{
    float x = ((float_word_t){.bits = a}).f;
    float y = ((float_word_t){.bits = b}).f;
    float result;
    switch (op) {
    case aeabi_idiv: { // The compiler uses r0 for the quotient and r1 for the remainder.
        int64_t dividend = (int32_t)a, divisor = (int32_t)b;
        if (!divisor)
            mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: divide by zero"));
        reg_write(g, UC_ARM_REG_R1, dividend % divisor);
        return dividend / divisor;
    }
    case aeabi_i2f:
        result = (float)(int32_t)a;
        break;
    case aeabi_f2iz:
        return (int32_t)x;
    case aeabi_fadd:
        result = x + y;
        break;
    case aeabi_fsub:
        result = x - y;
        break;
    case aeabi_fmul:
        result = x * y;
        break;
    case aeabi_fdiv:
        result = x / y;
        break;
    case aeabi_fcmple:
        return x <= y;
    case aeabi_fcmpgt:
        return x > y;
    case aeabi_fcmplt:
        return x < y;
    case aeabi_fcmpge:
        return x >= y;
    default:
        mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: unknown arithmetic helper"));
    }
    return ((float_word_t){.f = result}).bits;
}

// Read-only seeded SD entries can be links to project assets. A guest write
// must never follow those links back into the source checkout.
static bool sd_path_allowed(const char *path, bool write)
{
    const char *component = path;
    for (const char *p = path;; ++p) {
        if (*p != '/' && *p != '\\' && *p != 0)
            continue;
        if (p - component == 2 && component[0] == '.' && component[1] == '.')
            return false;
        if (!*p)
            break;
        component = p + 1;
    }
    if (!write)
        return true;

    mp_obj_t runtime = mp_import_name(MP_QSTR_sim_runtime, mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
    mp_obj_t root = mp_load_attr(runtime, MP_QSTR_sd_root);
    mp_obj_t host =
        mp_call_function_1(mp_load_attr(runtime, MP_QSTR_host_path), mp_obj_new_str(path, strlen(path)));
    const char *host_path = mp_obj_str_get_str(host);
    size_t root_len = strlen(mp_obj_str_get_str(root));
    char buf[PATH_MAX];
    if (strlen(host_path) >= sizeof(buf) || strlen(host_path) <= root_len)
        return false;
    strcpy(buf, host_path);
    for (char *p = buf + root_len + 1;; ++p) {
        if (*p != '/' && *p != 0)
            continue;
        char delimiter = *p;
        *p = 0;
        struct stat st;
        if (lstat(buf, &st) == 0 && S_ISLNK(st.st_mode))
            return false;
        *p = delimiter;
        if (!delimiter)
            break;
    }
    return true;
}

// A '*' consumes an integer before the value. Bound both literal and
// dynamic fields before asking libc to pad or convert a float.
static bool format_field(const char **fmt, const uint32_t *args, unsigned *count,
                         uint32_t floats, int *field)
{
    if (**fmt == '*') {
        if (!*count || ((floats >> (*count - 1)) & 1))
            return false;
        ++*fmt;
        *field = (int32_t)args[--*count];
        return *field >= -99999 && *field <= 99999;
    }
    *field = 0;
    while (**fmt >= '0' && **fmt <= '9') {
        *field = *field * 10 + (**fmt - '0');
        ++*fmt;
        if (*field > 99999)
            return false;
    }
    return true;
}

// PShell leaves variadic arguments on the Thumb stack, last argument first.
// R0 encodes the count in bits 0..4 and a float mask starting at bit 10.
// Translate one conversion at a time so libc never receives guest pointers
// or an unchecked format. Stage output separately from guest strings.
static int guest_format(guest_t *g, uint32_t types, bool to_string)
{
    unsigned count = types & 31;
    uint32_t args[31];
    if (count < (to_string ? 2u : 1u))
        return -1;
    check_cpu(uc_mem_read(g->cpu, reg_read(g, UC_ARM_REG_SP), args, count * sizeof(*args)));
    uint32_t dest = to_string ? args[--count] : 0;
    const char *fmt = guest_string(g, args[--count]);
    if (!g->output) {
        g->output = malloc(RAM_SIZE);
        if (!g->output)
            return -1;
    }
    size_t used = 0;
    while (*fmt) {
        if (used == RAM_SIZE - 1)
            return -1;
        if (*fmt != '%' || fmt[1] == '%') {
            if (*fmt == '%')
                ++fmt;
            g->output[used++] = *fmt++;
            continue;
        }

        const char *start = fmt++;
        fmt += strspn(fmt, "-+ #0");
        size_t prefix = fmt - start;
        char spec[32];
        int width, precision = -1;
        uint32_t floats = types >> 10;
        if (prefix > sizeof(spec) - 5 || !format_field(&fmt, args, &count, floats, &width))
            return -1;
        if (*fmt == '.') {
            ++fmt;
            if (!format_field(&fmt, args, &count, floats, &precision))
                return -1;
            if (precision < 0)
                precision = 0; // Pico SDK clamps negative dynamic precision.
        }
        // A guest long is one 32-bit word, even on a 64-bit host.
        bool long_arg = *fmt == 'l';
        if (long_arg)
            ++fmt;
        if (!*fmt || !count)
            return -1;
        char conversion = *fmt++;
        if (long_arg && !strchr("diuoxXaAeEfFgG", conversion))
            return -1;
        memcpy(spec, start, prefix);
        memcpy(spec + prefix, "*.*", 3);
        spec[prefix + 3] = conversion;
        spec[prefix + 4] = 0;
        uint32_t value = args[--count];
        bool is_float = (floats >> count) & 1;
        // MicroPython overrides snprintf and does not parse '*' widths.
        // Use libc for a single bounded conversion, then stage the bytes.
        char *part;
        int n;
        if (is_float && strchr("aAeEfFgG", conversion))
            n = asprintf(&part, spec, width, precision, (double)((float_word_t){.bits = value}).f);
        else if (is_float)
            return -1;
        else if (conversion == 'p')
            // Pico prints the guest address as eight uppercase hex digits.
            n = asprintf(&part, "%08X", value);
        else if (conversion == 's')
            n = asprintf(&part, spec, width, precision, guest_string(g, value));
        else if (strchr("dic", conversion))
            n = asprintf(&part, spec, width, precision, (int32_t)value);
        else if (strchr("uoxX", conversion))
            n = asprintf(&part, spec, width, precision, value);
        else
            return -1;
        if (n < 0)
            return -1;
        if ((size_t)n >= RAM_SIZE - used) {
            free(part);
            return -1;
        }
        memcpy(g->output + used, part, n);
        free(part);
        used += n;
    }
    g->output[used] = 0;
    if (to_string)
        memcpy(guest_ptr(g, dest, used + 1), g->output, used + 1);
    else {
        fwrite(g->output, 1, used, stdout);
        fflush(stdout);
    }
    return used;
}

static uint32_t call_external(guest_t *g, unsigned index)
{
    unsigned argc;
    const char *name = desktop_c_extern(index, &argc);
    uint32_t a[8] = {0};
    if (!name || argc > 8)
        mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: unknown external call"));
    for (unsigned i = 0; i < argc && i < 4; ++i)
        a[i] = reg_read(g, UC_ARM_REG_R0 + i);
    if (argc > 4)
        check_cpu(uc_mem_read(g->cpu, reg_read(g, UC_ARM_REG_SP), a + 4, (argc - 4) * 4));

        // The table in cc_extrns.h supplies the names and argument counts.
#define IS(fn) (strcmp(name, #fn) == 0)
    if (IS(time_ms))
        return c_mp_time_ms();
    if (IS(printf) || IS(sprintf))
        return guest_format(g, a[0], IS(sprintf));
    if (IS(delay_ms)) {
        if ((int32_t)a[0] > 0)
            c_mp_delay_ms((int32_t)a[0]);
    } else if (IS(input_get_button)) {
        return c_mp_input_get_button();
    } else if (IS(input_get_char) || IS(input_get)) {
        // Validate optional guest outputs before consuming a key. Copy integers
        // from aligned locals since the guest addresses need not be aligned.
        bool char_only = IS(input_get_char);
        int capitalized, button;
        char character;
        void *cap_out = a[0] ? guest_ptr(g, a[0], sizeof(capitalized)) : NULL;
        void *button_out = !char_only && a[1] ? guest_ptr(g, a[1], sizeof(button)) : NULL;
        char *char_out = !char_only && a[2] ? guest_ptr(g, a[2], sizeof(character)) : NULL;
        if (char_only)
            character = c_mp_input_get_char(&capitalized);
        else
            c_mp_get_input(&capitalized, &button, &character);

        // Match c_mp_get_input's write order when guest outputs overlap.
        if (cap_out)
            memcpy(cap_out, &capitalized, sizeof(capitalized));
        if (char_out)
            *char_out = character;
        if (button_out)
            memcpy(button_out, &button, sizeof(button));
        // PicoCalc returns char as an unsigned byte, even on an empty read.
        return char_only ? (uint8_t)character : 0;
    } else if (IS(lcd_fill))
        c_mp_lcd_fill(a[0]);
    else if (IS(lcd_swap))
        c_mp_lcd_swap();
    else if (IS(lcd_pixel))
        c_mp_lcd_pixel(a[0], a[1], a[2]);
    else if (IS(lcd_char))
        c_mp_lcd_char(a[0], a[1], a[2], a[3]);
    else if (IS(lcd_text))
        c_mp_lcd_text(a[0], a[1], guest_string(g, a[2]), a[3]);
    else if (IS(lcd_circle))
        c_mp_lcd_circle(a[0], a[1], a[2], a[3]);
    else if (IS(lcd_fill_circle))
        c_mp_lcd_fill_circle(a[0], a[1], a[2], a[3]);
    else if (IS(lcd_line))
        c_mp_lcd_line(a[0], a[1], a[2], a[3], a[4]);
    else if (IS(lcd_rectangle))
        c_mp_lcd_rectangle(a[0], a[1], a[2], a[3], a[4]);
    else if (IS(lcd_fill_rectangle))
        c_mp_lcd_fill_rectangle(a[0], a[1], a[2], a[3], a[4]);
    else if (IS(lcd_fill_round_rectangle))
        c_mp_lcd_fill_round_rectangle(a[0], a[1], a[2], a[3], a[4], a[5]);
    else if (IS(lcd_triangle))
        c_mp_lcd_triangle(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    else if (IS(lcd_fill_triangle))
        c_mp_lcd_fill_triangle(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    else if (IS(lcd_fill_triangle_alpha))
        c_mp_lcd_fill_triangle_alpha(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    else if (IS(lcd_blit) || IS(lcd_blit_16bit)) {
        uint16_t w = a[2], h = a[3];
        size_t pixels = (size_t)w * h;
        if (IS(lcd_blit))
            c_mp_lcd_blit(a[0], a[1], w, h, guest_ptr(g, a[4], pixels));
        else {
            if (pixels > RAM_SIZE / 2)
                mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: invalid bitmap size"));
            c_mp_lcd_blit_16bit(a[0], a[1], w, h, guest_ptr(g, a[4], pixels * 2));
        }
    } else if (IS(storage_file_size) || IS(storage_file_read) || IS(storage_file_write)) {
        const char *path = guest_string(g, a[0]);
        if (!sd_path_allowed(path, IS(storage_file_write)))
            return 0;
        if (IS(storage_file_size))
            return desktop_storage_file_size(path);
        void *buffer = guest_ptr(g, a[1], a[2]);
        if (IS(storage_file_read))
            return desktop_storage_file_read(path, buffer, a[2]);
        return desktop_storage_file_write(path, buffer, a[2]);
    } else if (IS(malloc))
        return guest_alloc(g, a[0], false);
    else if (IS(calloc))
        return guest_alloc(g, (uint64_t)a[0] * a[1], true);
    else if (IS(free))
        guest_free(g, a[0]);
    else if (IS(atoi))
        return atoi(guest_string(g, a[0]));
    else if (IS(memset)) {
        memset(guest_ptr(g, a[0], a[2]), a[1], a[2]);
        return a[0];
    } else if (IS(memcpy)) {
        memmove(guest_ptr(g, a[0], a[2]), guest_ptr(g, a[1], a[2]), a[2]);
        return a[0];
    } else if (!IS(wfi)) {
        float x = ((float_word_t){.bits = a[0]}).f;
        float result;
        if (IS(sinf))
            result = sinf(x);
        else if (IS(cosf))
            result = cosf(x);
        else if (IS(asinf))
            result = asinf(x);
        else if (IS(acosf))
            result = acosf(x);
        else if (IS(atanf))
            result = atanf(x);
        else if (IS(sqrt))
            result = sqrtf(x);
        else
            mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("Desktop C: unsupported external %s"), name);
        return ((float_word_t){.f = result}).bits;
    }
#undef IS
    return 0;
}

static int execute(guest_t *g, const void *image, size_t size, uint32_t pc, int argc, char **argv)
{
    // PShell embeds 32-bit data addresses in the image. Map it at its original
    // numeric address in the guest, backed by a separate private RAM buffer.
    uint32_t start = (uintptr_t)image;
    g->base = start & ~(PAGE_SIZE - 1);
    g->heap_start = (start + size + 7) & ~7u;
    memcpy(guest_ptr(g, start, size), image, size);
    check_cpu(uc_open(UC_ARCH_ARM, UC_MODE_THUMB, &g->cpu));
    check_cpu(uc_mem_map_ptr(g->cpu, g->base, RAM_SIZE, UC_PROT_ALL, g->ram));
    uint32_t args = guest_alloc(g, (argc + 1) * sizeof(uint32_t), true);
    uint32_t *guest_argv = guest_ptr(g, args, (argc + 1) * sizeof(uint32_t));
    for (int i = 0; i < argc; ++i) {
        size_t length = strlen(argv[i]) + 1;
        guest_argv[i] = guest_alloc(g, length, false);
        memcpy(guest_ptr(g, guest_argv[i], length), argv[i], length);
    }
    // PShell pushes argc then argv before calling main.
    uint32_t sp = g->base + RAM_SIZE - 8;
    uint32_t frame[] = {args, (uint32_t)argc};
    memcpy(guest_ptr(g, sp, sizeof(frame)), frame, sizeof(frame));
    reg_write(g, UC_ARM_REG_SP, sp);
    reg_write(g, UC_ARM_REG_LR, DESKTOP_C_RETURN | 1);
    while (pc != DESKTOP_C_RETURN) {
        uc_err status = uc_emu_start(g->cpu, pc | 1u, DESKTOP_C_RETURN, 0, 50000);
        pc = reg_read(g, UC_ARM_REG_PC);
        if (status == UC_ERR_FETCH_UNMAPPED && pc >= DESKTOP_C_EXTERN && pc < DESKTOP_C_RETURN) {
            uint32_t result;
            if (pc < DESKTOP_C_FLOAT)
                result = call_external(g, (pc - DESKTOP_C_EXTERN) / 2);
            else
                result = soft_float(g, (pc - DESKTOP_C_FLOAT) / 2, reg_read(g, UC_ARM_REG_R0),
                                    reg_read(g, UC_ARM_REG_R1));
            reg_write(g, UC_ARM_REG_R0, result);
            pc = reg_read(g, UC_ARM_REG_LR) & ~1u;
        } else if (pc != DESKTOP_C_RETURN) {
            check_cpu(status);
        }
        mp_handle_pending(true);
    }
    return (int32_t)reg_read(g, UC_ARM_REG_R0);
}

int desktop_c_execute(const void *image, size_t size, uint32_t entry, int argc, char **argv)
{
    // Keep resources outside the setjmp frame so exception cleanup also works
    // if a display swap exits the simulator or a program is interrupted.
    guest_t *guest = calloc(1, sizeof(*guest) + RAM_SIZE);
    if (!guest)
        return -1;
    guest->ram = (uint8_t *)(guest + 1);
    nlr_buf_t nlr;
    int result = -1;
    if (nlr_push(&nlr) == 0) {
        result = execute(guest, image, size, entry, argc, argv);
        nlr_pop();
    } else {
        mp_sched_exception(MP_OBJ_FROM_PTR(nlr.ret_val));
    }
    if (guest->cpu)
        uc_close(guest->cpu);
    while (guest->allocations)
        guest_free(guest, guest->allocations->start);
    free(guest->output);
    free(guest);
    return result;
}
