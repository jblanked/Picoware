/* Shared Thumb-16 interpreter for PShell on Desktop and ESP32.
 * Synthetic blx targets dispatch by index:
 *   CC_THUMB_EXTERN + 2*index  -> externs[index]
 *   CC_THUMB_FLOAT + 2*op      -> aeabi helper op (cc.h enum)
 * Dispatch resumes at the instruction after the `blx`, with r0 set.
 *
 * Only the instruction forms the emitter generates are decoded.
 */

#include "thumb_interp.h"
#include "py/runtime.h"
#include <string.h>

#include "cc.h"

#ifdef DESKTOP
#include "desktop_c.h"
#else
typedef uint32_t (*fn8_t)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                          uint32_t, uint32_t, uint32_t);
#endif

typedef struct
{
    uint32_t r[16]; // r0-r12, sp (13), lr (14), pc (15)
    uint32_t stack_top;
    int n, z, c, v; // APSR flags
    int trap;
#ifdef DESKTOP
    desktop_guest_t *host;
#else
    uint8_t stack[CC_THUMB_STACK_SIZE];
#endif
} guest_t;

// ESP32 uses native 32-bit addresses. Desktop must translate every guest
// address into its private RAM before accessing it, including stack and code.
static inline void *guest_ptr(guest_t *g, uint32_t address, size_t length)
{
#ifdef DESKTOP
    return desktop_c_ptr(g->host, address, length);
#else
    (void)g;
    (void)length;
    return (void *)(uintptr_t)address;
#endif
}

static uint32_t m32(guest_t *g, uint32_t address)
{
    uint32_t v;
    memcpy(&v, guest_ptr(g, address, 4), 4);
    return v;
}

static void m32w(guest_t *g, uint32_t address, uint32_t v)
{
    memcpy(guest_ptr(g, address, 4), &v, 4);
}

static uint32_t ld(guest_t *g, int n) { return g->r[n]; }

static void st(guest_t *g, int n, uint32_t v) { g->r[n] = v; }

static void set_nz(guest_t *g, uint32_t v)
{
    g->n = v >> 31;
    g->z = v == 0;
}

static void set_nzc(guest_t *g, uint32_t v, int carry)
{
    set_nz(g, v);
    g->c = carry;
}

static void set_nzcv_add(guest_t *g, uint32_t a, uint32_t b)
{
    uint64_t sum = (uint64_t)a + b;
    g->c = sum >> 32;
    g->v = ((a ^ (uint32_t)sum) >> 31) & ((b ^ (uint32_t)sum) >> 31);
    set_nz(g, (uint32_t)sum);
}

static void set_nzcv_sub(guest_t *g, uint32_t a, uint32_t b)
{
    uint32_t d = a - b;
    g->c = a >= b; // NOT borrow
    g->v = ((a ^ b) >> 31) & ((a ^ d) >> 31);
    set_nz(g, d);
}

// Keep a single stack pointer so mov sp,r7 and push/pop always agree.
static void push32(guest_t *g, uint32_t v)
{
    if (g->r[13] < g->stack_top - CC_THUMB_STACK_SIZE + 4)
    {
        g->trap = 1;
        return;
    }
    g->r[13] -= 4;
    m32w(g, g->r[13], v);
}

static uint32_t pop32(guest_t *g)
{
    if (g->r[13] > g->stack_top - 4)
    {
        g->trap = 1;
        return 0;
    }
    uint32_t value = m32(g, g->r[13]);
    g->r[13] += 4;
    return value;
}

static int cond_ok(guest_t *g, int cond)
{
    switch (cond)
    {
    case 0x0:
        return g->z == 1; // eq
    case 0x1:
        return g->z == 0; // ne
    case 0x2:
        return g->c == 1; // cs
    case 0x3:
        return g->c == 0; // cc
    case 0x4:
        return g->n == 1; // mi
    case 0x5:
        return g->n == 0; // pl
    case 0x6:
        return g->v == 1; // vs
    case 0x7:
        return g->v == 0; // vc
    case 0x8:
        return g->z == 0 && g->c == 1; // hi
    case 0x9:
        return g->z == 1 || g->c == 0; // ls
    case 0xa:
        return g->n == g->v; // ge
    case 0xb:
        return g->n != g->v; // lt
    case 0xc:
        return g->z == 0 && g->n == g->v; // gt
    case 0xd:
        return g->z == 1 || g->n != g->v; // le
    case 0xe:
        return 1; // al
    default:
        return 0; // 0xf, undefined
    }
}

static uint32_t call_extern(guest_t *g, int index)
{
    const struct cc_extern_entry *e = cc_extern(index);
    if (!e)
    {
        g->trap = 1;
        return 0;
    }
    uint32_t a[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    int argc = e->etype & 31;
    if (argc > 8 || (argc > 4 && g->stack_top - g->r[13] < (unsigned)(argc - 4) * 4))
    {
        g->trap = 1;
        return 0;
    }
    for (int i = 0; i < argc && i < 4; i++)
        a[i] = ld(g, i);
    for (int i = 4; i < argc; i++)
        a[i] = m32(g, g->r[13] + 4 * (i - 4));
#ifdef DESKTOP
    return desktop_c_call(g->host, e->name, a, g->r[13]);
#else
    // ESP32 uses the cc_printf stub. Variadic arguments live on the guest stack.
    if (!strcmp(e->name, "printf") || !strcmp(e->name, "sprintf"))
        return 0;
    if (e->ret_float)
    {
        union
        {
            float f;
            uint32_t u;
        } in, out;
        in.u = a[0];
        out.f = ((float (*)(float))e->extrn)(in.f);
        return out.u;
    }
    return ((fn8_t)e->extrn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
#endif
}

static uint32_t soft_float(guest_t *g, int op, uint32_t a, uint32_t b)
{
    union
    {
        float f;
        uint32_t u;
    } x, y, r;
    x.u = a;
    y.u = b;
    switch (op)
    {
    case aeabi_idiv:
    {
        int32_t d = (int32_t)a, v = (int32_t)b;
#ifdef DESKTOP
        if (!v)
            mp_raise_ValueError(MP_ERROR_TEXT("Desktop C: divide by zero"));
#endif
        if (d == INT32_MIN && v == -1)
        {
            st(g, 1, 0);
            return a;
        }
        st(g, 1, v ? d % v : 0);
        return v ? d / v : 0;
    }
    case aeabi_i2f:
        r.f = (float)(int32_t)a;
        return r.u;
    case aeabi_f2iz:
        return (uint32_t)(int32_t)x.f;
    case aeabi_fadd:
        r.f = x.f + y.f;
        return r.u;
    case aeabi_fsub:
        r.f = x.f - y.f;
        return r.u;
    case aeabi_fmul:
        r.f = x.f * y.f;
        return r.u;
    case aeabi_fdiv:
        r.f = x.f / y.f;
        return r.u;
    case aeabi_fcmple:
        return x.f <= y.f;
    case aeabi_fcmpgt:
        return x.f > y.f;
    case aeabi_fcmplt:
        return x.f < y.f;
    case aeabi_fcmpge:
        return x.f >= y.f;
    default:
        g->trap = 1;
        return 0;
    }
}

static int execute(guest_t *g, uint32_t base, size_t size, uint32_t entry, int argc, char **argv)
{
    uint32_t pc = entry < size ? base + (entry & ~1u) : (entry & ~1u);
    g->r[14] = CC_THUMB_RETURN | 1;
    // Keep the argument strings above the frame, out of reach of pushes.
    if (argc < 0 || argc > (CC_THUMB_STACK_SIZE / 4) - 3)
        return -1;
    uint32_t args = g->stack_top - (argc + 1) * 4;
    g->r[13] = args;
    for (int i = 0; i < argc; ++i)
    {
        size_t len = strlen(argv[i]) + 1;
        if (len > g->r[13] - (g->stack_top - CC_THUMB_STACK_SIZE))
            return -1;
        g->r[13] -= (len + 3) & ~3u;
        memcpy(guest_ptr(g, g->r[13], len), argv[i], len);
        m32w(g, args + i * 4, g->r[13]);
    }
    m32w(g, args + argc * 4, 0);
    push32(g, argc);
    push32(g, args);
    int steps = 0;
    while ((pc & ~1u) != CC_THUMB_RETURN && !g->trap)
    {
        if (pc < base || pc - base > size - 2 || g->stack_top - g->r[13] > CC_THUMB_STACK_SIZE)
        {
            g->trap = 1;
            break;
        }
        uint16_t h;
        memcpy(&h, guest_ptr(g, pc, 2), 2);
        uint32_t next = pc + 2;
        if ((h & 0xf000) == 0xd000)
        { // bcond
            int cond = (h >> 8) & 0xf;
            if (cond_ok(g, cond))
            {
                int off = (int8_t)(h & 0xff);
                next = pc + 4 + off * 2;
            }
        }
        else if ((h & 0xf000) == 0xe000)
        { // b
            int off = (h & 0x3ff) - (h & 0x400); // sign-extend imm11
            next = pc + 4 + off * 2;
        }
        else if ((h & 0xf000) == 0xf000)
        { // bl: 32-bit branch, second halfword at pc+2
            uint16_t h2;
            if (size - (pc - base) < 4)
            {
                g->trap = 1;
                break;
            }
            memcpy(&h2, guest_ptr(g, pc + 2, 2), 2);
            int s = (h >> 10) & 1;
            // 24-bit offset: bit 23 = s, bits 22/21 are J1/J2 inverted
            // (J1/J2 encode (bit ^ 1) ^ s, as emit_call writes them).
            int b22 = ((h2 >> 13) & 1) ^ s ^ 1;
            int b21 = ((h2 >> 11) & 1) ^ s ^ 1;
            int i10 = h & 0x3ff;
            int i11 = h2 & 0x7ff;
            int32_t off = (b22 << 22) | (b21 << 21) | (i10 << 11) | i11;
            off -= s << 23; // sign-extend 24 bits
            next = pc + 4 + off * 2;
            g->r[14] = (pc + 4) | 1;
        }
        else if ((h & 0xf000) == 0x4000)
        {
            if ((h & 0xff00) == 0x4700)
            { // bx / blx Rm
                int is_blx = (h >> 7) & 1;
                int rm = (h >> 3) & 0xf;
                uint32_t tgt = ld(g, rm);
                if (is_blx)
                    g->r[14] = next | 1;
                if (is_blx && tgt >= CC_THUMB_EXTERN && tgt < CC_THUMB_RETURN)
                {
                    if (tgt < CC_THUMB_FLOAT)
                        st(g, 0, call_extern(g, (int)((tgt - CC_THUMB_EXTERN) / 2)));
                    else
                        st(g, 0, soft_float(g, (int)((tgt - CC_THUMB_FLOAT) / 2), ld(g, 0), ld(g, 1)));
                }
                else
                {
                    next = tgt & ~1u;
                    if (tgt == 0)
                        g->trap = 1;
                }
            }
            else if ((h & 0xf800) == 0x4800)
            { // ldr Rd, [pc, #imm*4]
                int rd = (h >> 8) & 7;
                int imm = (h & 0xff) * 4;
                st(g, rd, m32(g, ((pc + 4) & ~3u) + imm));
            }
            else if ((h & 0xfe00) == 0x4400 || (h & 0xfe00) == 0x4600)
            { // high-register: op = bits 11-8
                int op = (h >> 8) & 0xf;
                int rd = ((h & 0x80) ? 8 : 0) | (h & 7);
                int rn = ((h & 0x40) ? 8 : 0) | ((h >> 3) & 7);
                uint32_t a = ld(g, rd);
                uint32_t b = ld(g, rn);
                if (op == 4) // add
                {
                    st(g, rd, a + b);
                }
                else if (op == 5) // cmp
                    set_nzcv_sub(g, a, b);
                else if (op == 6) // mov
                    st(g, rd, b);
                else
                    g->trap = 1;
            }
            else
            { // 0x4000-0x43ff: data processing, op = bits 11-6
                int op = (h >> 6) & 0x3f;
                int rn = (h >> 3) & 7;
                int rd = h & 7;
                uint32_t a = ld(g, rd);
                uint32_t b = ld(g, rn);
                switch (op)
                {
                case 0: // ands
                    set_nz(g, a & b);
                    st(g, rd, a & b);
                    break;
                case 1: // eors
                    set_nz(g, a ^ b);
                    st(g, rd, a ^ b);
                    break;
                case 2: // lsls
                {
                    unsigned sh = b & 0xff;
                    uint32_t v = sh < 32 ? a << sh : 0;
                    int carry = !sh ? g->c : sh <= 32 ? (int)((a >> (32 - sh)) & 1) : 0;
                    set_nzc(g, v, carry);
                    st(g, rd, v);
                    break;
                }
                case 4: // asrs
                {
                    unsigned sh = b & 0xff;
                    uint32_t v = (int32_t)a >> (sh < 32 ? sh : 31);
                    int carry = sh ? (int)((a >> (sh < 32 ? sh - 1 : 31)) & 1) : g->c;
                    set_nzc(g, v, carry);
                    st(g, rd, v);
                    break;
                }
                case 5: // adcs
                {
                    uint32_t carry = g->c;
                    set_nzcv_add(g, a, b + carry);
                    st(g, rd, a + b + carry);
                    break;
                }
                case 6: // sbcs
                {
                    uint32_t borrow = g->c ? 0 : 1;
                    set_nzcv_sub(g, a, b + borrow);
                    st(g, rd, a - b - borrow);
                    break;
                }
                case 12: // orrs
                    set_nz(g, a | b);
                    st(g, rd, a | b);
                    break;
                case 13: // muls
                    set_nz(g, a * b);
                    st(g, rd, a * b);
                    break;
                case 9: // negs: Rd = -Rm
                    set_nzcv_sub(g, 0, b);
                    st(g, rd, -b);
                    break;
                case 10: // cmp: Rd - Rm, flags only
                    set_nzcv_sub(g, a, b);
                    break;
                case 8: // tst
                    set_nz(g, a & b);
                    break;
                case 11: // cmn: flags only
                    set_nzcv_add(g, a, b);
                    break;
                default:
                    g->trap = 1;
                }
            }
        }
        else if ((h & 0xf000) == 0x6000)
        { // ldr/str, imm*4
            int is_load = (h >> 11) & 1;
            int rd = h & 7;
            int rn = (h >> 3) & 7;
            uint32_t addr = ld(g, rn) + ((h >> 6) & 0x1f) * 4;
            if (is_load)
                st(g, rd, m32(g, addr));
            else
                m32w(g, addr, ld(g, rd));
        }
        else if ((h & 0xf000) == 0x7000)
        { // ldrb/strb, imm
            int is_load = (h >> 11) & 1;
            int rd = h & 7;
            int rn = (h >> 3) & 7;
            uint32_t addr = ld(g, rn) + ((h >> 6) & 0x1f);
            if (is_load)
                st(g, rd, *(uint8_t *)guest_ptr(g, addr, 1));
            else
                *(uint8_t *)guest_ptr(g, addr, 1) = (uint8_t)ld(g, rd);
        }
        else if ((h & 0xf000) == 0x8000)
        { // ldrh/strh, imm*2
            int is_load = (h >> 11) & 1;
            int rd = h & 7;
            int rn = (h >> 3) & 7;
            uint32_t addr = ld(g, rn) + ((h >> 6) & 0x1f) * 2;
            uint16_t v;
            if (is_load)
            {
                memcpy(&v, guest_ptr(g, addr, 2), 2);
                st(g, rd, v);
            }
            else
            {
                v = ld(g, rd) & 0xffff;
                memcpy(guest_ptr(g, addr, 2), &v, 2);
            }
        }
        else if ((h & 0xf000) == 0x9000)
        { // ldr/str [sp, #imm*4]
            int is_load = (h >> 11) & 1;
            int rd = (h >> 8) & 7;
            uint32_t addr = g->r[13] + (h & 0xff) * 4;
            if (is_load)
                st(g, rd, m32(g, addr));
            else
                m32w(g, addr, ld(g, rd));
        }
        else if ((h & 0xe000) == 0x2000)
        { // movs/cmp Rd, #imm8 (bit12=0) and adds/subs Rd, #imm8 (bit12=1);
          // bit 11 selects cmp/subs vs movs/adds.
            int rd = (h >> 8) & 7;
            if ((h >> 12) & 1)
            {
                uint32_t a = ld(g, rd);
                if ((h >> 11) & 1)
                {
                    set_nzcv_sub(g, a, h & 0xff);
                    st(g, rd, a - (h & 0xff));
                }
                else
                {
                    set_nzcv_add(g, a, h & 0xff);
                    st(g, rd, a + (h & 0xff));
                }
            }
            else if ((h >> 11) & 1)
                set_nzcv_sub(g, ld(g, rd), h & 0xff);
            else
            {
                set_nz(g, h & 0xff);
                st(g, rd, h & 0xff);
            }
        }
        else if ((h & 0xf800) == 0x1800)
        { // adds/subs Rd, Rn, Rm / #imm3 (bit 10: register/imm, bit 9: sub)
            int is_sub = (h >> 9) & 1;
            int is_imm = (h >> 10) & 1;
            int rn = (h >> 3) & 7;
            int rd = h & 7;
            uint32_t a = ld(g, rn);
            uint32_t b = is_imm ? (uint32_t)((h >> 6) & 7) : ld(g, (h >> 6) & 7);
            if (is_sub)
            {
                set_nzcv_sub(g, a, b);
                st(g, rd, a - b);
            }
            else
            {
                set_nzcv_add(g, a, b);
                st(g, rd, a + b);
            }
        }
        else if ((h & 0xe000) == 0x0000)
        {                            // movs / lsls / lsrs / asrs, imm5 (bits 11-10 select, bit 11 is
                                     // the imm5 MSB in the 0x1800 group above, checked first)
            int typ = (h >> 11) & 3; // 0 mov/lsl, 1 lsr, 2 asr
            int imm = (h >> 6) & 0x1f;
            int rn = (h >> 3) & 7;
            int rd = h & 7;
            uint32_t a = ld(g, rn);
            if (typ == 0)
            {
                uint32_t v = imm == 0 ? a : a << imm;
                set_nzc(g, v, imm ? (int)((a >> (32 - imm)) & 1) : g->c);
                st(g, rd, v);
            }
            else if (typ == 1)
            {
                uint32_t v = imm ? a >> imm : 0;
                set_nzc(g, v, imm ? (a >> (imm - 1)) & 1 : a >> 31);
                st(g, rd, v);
            }
            else if (typ == 2)
            {
                uint32_t v = imm ? (int32_t)a >> imm : (int32_t)a >> 31;
                set_nzc(g, v, imm ? (a >> (imm - 1)) & 1 : a >> 31);
                st(g, rd, v);
            }
            else
                g->trap = 1;
        }
        else if ((h & 0xfe00) == 0xb400)
        { // push
            if (h & 0x100)
                push32(g, g->r[14]);
            for (int i = 7; i >= 0; --i)
                if (h & (1u << i))
                    push32(g, ld(g, i));
        }
        else if ((h & 0xfe00) == 0xbc00)
        { // pop
            for (int i = 0; i < 8; ++i)
                if (h & (1u << i))
                    st(g, i, pop32(g));
            if (h & 0x100)
                next = pop32(g) & ~1u;
        }
        else if ((h & 0xff80) == 0xb000)
        { // add sp, #imm*4 (imm is bits 6-0; bit 7 selects sub)
            g->r[13] += (h & 0x7f) * 4;
        }
        else if ((h & 0xff80) == 0xb080)
        { // sub sp, #imm*4
            g->r[13] -= (h & 0x7f) * 4;
        }
        else if (h == 0xb240)
        { // sxtb r0, r0
            st(g, 0, (uint32_t)(int32_t)(int8_t)ld(g, 0));
        }
        else
        {
            g->trap = 1;
        }
        pc = next;
#ifdef DESKTOP
        if (++steps == 50000)
        {
            mp_handle_pending(true);
            steps = 0;
        }
#else
        if (++steps > 10000000)
            g->trap = 1;
#endif
    }
    return g->trap ? -1 : (int32_t)g->r[0];
}

int cc_thumb_execute(const void *image, size_t size, uint32_t entry, int argc, char **argv)
{
    if (size < 2)
        return -1;
    uint32_t base = (uint32_t)(uintptr_t)image;
#ifdef DESKTOP
    desktop_guest_t *host = desktop_c_create(image, size);
    if (!host)
        return -1;
    // Keep the allocation outside the exception frame for interrupted programs.
    guest_t guest = {.host = host, .stack_top = base + DESKTOP_C_RAM_SIZE};
    nlr_buf_t nlr;
    int result = -1;
    if (nlr_push(&nlr) == 0)
    {
        result = execute(&guest, base, size, entry, argc, argv);
        nlr_pop();
    }
    else
        mp_sched_exception(MP_OBJ_FROM_PTR(nlr.ret_val));
    desktop_c_destroy(host);
#else
    // The guest stack is too large for an ESP32 task stack.
    guest_t *g = m_malloc_maybe(sizeof(*g));
    if (!g)
        return -1;
    memset(g, 0, sizeof(*g));
    g->stack_top = (uint32_t)(uintptr_t)(g->stack + sizeof(g->stack));
    int result = execute(g, base, size, entry, argc, argv);
    m_free(g);
#endif
    return result;
}
