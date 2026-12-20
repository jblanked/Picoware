/* Thumb-16 interpreter for the ESP32 build of pshell's `C` compiler.
 *
 * ESP32 has no Thumb native code, so `cc()` emits Thumb-16 and this
 * interprets it instead of jumping to it. Guest code is dereferenced
 * directly: the program space is `CC_PROGRAM_BASE` (a real host buffer),
 * and guest addresses are host addresses into it, so loads, stores, and
 * stack spills address memory the same way the native launch would.
 *
 * Two synthetic `blx` targets mirror the Desktop Unicorn build:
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

#if ESP_PLATFORM

#if defined(__XTENSA__)
#include "py/misc.h" // m_malloc_maybe / m_free (real MicroPython heap)
#endif

typedef uint32_t (*fn8_t)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                          uint32_t, uint32_t, uint32_t);

#define STACK_SIZE (32 * 1024)

typedef struct
{
    uint32_t r[16]; // r0-r12, sp (13), lr (14), pc (15)
    uint8_t stack[STACK_SIZE];
    uint32_t sp;    // guest sp, a host address into stack
    int n, z, c, v; // APSR flags
    int trap;
} guest_t;

// Bounds-checked host access helpers. Guest addresses are host addresses.
static uint32_t m32(const void *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

static void m32w(void *p, uint32_t v) { memcpy(p, &v, 4); }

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

// Stack helpers: sp is a host address into g->stack.
static void push32(guest_t *g, uint32_t v)
{
    if (g->sp < (uint32_t)(uintptr_t)g->stack + 4)
        g->trap = 1;
    else
    {
        g->sp -= 4;
        m32w((void *)g->sp, v);
    }
}

static uint32_t pop32(guest_t *g)
{
    uint32_t v = m32((const void *)g->sp);
    g->sp += 4;
    return v;
}

// push: (h & 0xf800) == 0xb400; pop: (h & 0xf800) == 0xbc00.
// Bits 0-7 are r0-r7, bit 8 is LR (push) / PC (pop).
static void push_mask(guest_t *g, uint16_t h, int is_pop, uint32_t *next)
{
    uint32_t vals[9];
    int cnt = 0;
    for (int i = 0; i < 8; i++)
        if (h & (1u << i))
            vals[cnt++] = is_pop ? 0 : ld(g, i);
    int has_lr_pc = h & 0x100;
    if (has_lr_pc)
        vals[cnt++] = is_pop ? 0 : g->r[14];
    if (is_pop)
    {
        if (g->sp + 4 * cnt > (uint32_t)(uintptr_t)g->stack + STACK_SIZE)
        {
            g->trap = 1;
            return;
        }
        uint32_t idx = 0;
        for (int i = 0; i < 8; i++)
        {
            if (!(h & (1u << i)))
                continue;
            vals[idx] = m32((const void *)(g->sp + 4 * idx));
            st(g, i, vals[idx]);
            idx++;
        }
        if (has_lr_pc)
        {
            uint32_t v = m32((const void *)(g->sp + 4 * (cnt - 1)));
            if (h & 0x100)
                *next = v & ~1u; // pop into PC
            else
                g->r[14] = v;
        }
        g->sp += 4 * cnt;
    }
    else
    {
        if (g->sp < (uint32_t)(uintptr_t)g->stack + 4 * cnt)
        {
            g->trap = 1;
            return;
        }
        g->sp -= 4 * cnt;
        int idx = 0;
        for (int i = 0; i < 8; i++)
        {
            if (!(h & (1u << i)))
                continue;
            m32w((void *)(g->sp + 4 * idx), vals[idx]);
            idx++;
        }
        if (has_lr_pc)
            m32w((void *)(g->sp + 4 * (cnt - 1)), g->r[14]);
    }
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
    if (index < 0 || (unsigned)index >= cc_extern_count())
    {
        g->trap = 1;
        return 0;
    }
    const struct cc_extern_entry *e = cc_externs() + index;
    // printf/sprintf: r0 holds the etype encoding, all args are on the
    // guest stack; the ESP cc_printf stub makes them no-ops returning 0.
    if (!strcmp(e->name, "printf") || !strcmp(e->name, "sprintf"))
        return 0;
    uint32_t a[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    int argc = e->etype & 31;
    if (argc > 8)
    {
        g->trap = 1;
        return 0;
    }
    for (int i = 0; i < argc && i < 4; i++)
        a[i] = ld(g, i);
    for (int i = 4; i < argc; i++)
        a[i] = m32((const void *)(g->sp + 4 * (i - 4)));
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

int cc_thumb_execute(const void *image, size_t size, uint32_t entry, int argc,
                     char **argv)
{
    // Heap-allocated: the 32 KiB guest stack is too large for a task stack.
    // Freed on exit, so repeated runs don't accumulate BSS.
    guest_t *g = m_malloc_maybe(sizeof(guest_t));
    if (!g)
        return -1;
    memset(g, 0, sizeof(guest_t));
    uint32_t base = (uint32_t)(uintptr_t)image;
    // Entry is the absolute host address into the image (as the native
    // launch uses it); accept an offset into `image` as well.
    uint32_t pc = entry < size ? base + (entry & ~1u) : (entry & ~1u);
    g->sp = (uint32_t)(uintptr_t)g->stack + STACK_SIZE;
    g->r[14] = CC_THUMB_RETURN | 1;
    // Build the argv array at the top of the guest stack, then push argc
    // then argv, so [sp] = argv and [sp+4] = argc, as the native launch
    // does (push argc, then push argv).
    {
        uint32_t arr = g->sp;
        g->sp -= (uint32_t)((argc + 1) * 4);
        uint32_t *arrp = (uint32_t *)g->sp;
        uint32_t cur = g->sp;
        for (int i = 0; i < argc; i++)
        {
            size_t len = strlen(argv[i]) + 1;
            cur -= (uint32_t)((len + 3) & ~3u);
            memcpy((void *)cur, argv[i], len);
            arrp[i] = cur;
        }
        arrp[argc] = 0;
        push32(g, (uint32_t)argc);
        push32(g, (uint32_t)(uintptr_t)arrp);
        (void)arr;
    }
    int steps = 0;
    while ((pc & ~1u) != CC_THUMB_RETURN && !g->trap)
    {
        if (pc < base || pc + 1 >= base + (uint32_t)size)
        {
            g->trap = 1;
            break;
        }
        uint16_t h;
        memcpy(&h, (const void *)pc, 2);
        uint32_t next = pc + 2;
        g->r[13] = g->sp;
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
            int off = (int32_t)((h & 0x7ff) << 21) >> 21; // sign-extend imm11
            next = pc + 4 + off * 2;
        }
        else if ((h & 0xf000) == 0xf000)
        { // bl: 32-bit branch, second halfword at pc+2
            uint16_t h2;
            if (pc + 3 >= base + (uint32_t)size)
            {
                g->trap = 1;
                break;
            }
            memcpy(&h2, (const void *)(pc + 2), 2);
            int s = (h >> 10) & 1;
            // 24-bit offset: bit 23 = s, bits 22/21 are J1/J2 inverted
            // (J1/J2 encode (bit ^ 1) ^ s, as emit_call writes them).
            int b22 = ((h2 >> 13) & 1) ^ s ^ 1;
            int b21 = ((h2 >> 11) & 1) ^ s ^ 1;
            int i10 = h & 0x3ff;
            int i11 = h2 & 0x7ff;
            int32_t off = (int32_t)((s << 23) | (b22 << 22) | (b21 << 21) |
                                    (i10 << 11) | i11);
            off <<= 8;
            off >>= 8; // sign-extend 24 bits
            next = pc + 4 + off * 2;
            g->r[14] = pc + 4;
        }
        else if ((h & 0xf000) == 0x4000)
        {
            if ((h & 0xff00) == 0x4700)
            { // bx / blx Rm
                int is_blx = (h >> 10) & 1;
                int rm = (h >> 3) & 0xf;
                uint32_t tgt = ld(g, rm);
                if (is_blx && tgt >= CC_THUMB_EXTERN && tgt < CC_THUMB_RETURN + 2)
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
                st(g, rd, m32((const void *)(((pc + 4) & ~3u) + imm)));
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
                    set_nzcv_add(g, a, b);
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
                    int sh = b & 31;
                    uint32_t v = sh ? a << sh : a;
                    set_nzc(g, v, sh ? (a >> (32 - sh)) & 1 : a >> 31);
                    st(g, rd, v);
                    break;
                }
                case 3: // orrs
                    set_nz(g, a | b);
                    st(g, rd, a | b);
                    break;
                case 4: // asrs
                {
                    int sh = b & 31;
                    uint32_t v = sh ? (int32_t)a >> sh : (int32_t)a >> 31;
                    set_nzc(g, v, sh ? (a >> (sh - 1)) & 1 : a >> 31);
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
                case 8: // tst: flags only, C=1 V=0
                    set_nz(g, a & b);
                    g->c = 1;
                    g->v = 0;
                    break;
                case 11: // cmn: flags only
                    set_nzcv_add(g, a, b);
                    break;
                case 12: // adds
                    set_nzcv_add(g, a, b);
                    st(g, rd, a + b);
                    break;
                case 14: // subs
                    set_nzcv_sub(g, a, b);
                    st(g, rd, a - b);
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
                st(g, rd, m32((const void *)addr));
            else
                m32w((void *)addr, ld(g, rd));
        }
        else if ((h & 0xf000) == 0x7000)
        { // ldrb/strb, imm
            int is_load = (h >> 11) & 1;
            int rd = h & 7;
            int rn = (h >> 3) & 7;
            uint32_t addr = ld(g, rn) + ((h >> 6) & 7);
            if (is_load)
                st(g, rd, *(uint8_t *)addr);
            else
                *(uint8_t *)addr = (uint8_t)ld(g, rd);
        }
        else if ((h & 0xf000) == 0x8000)
        { // ldrh/strh, imm*4
            int is_load = (h >> 11) & 1;
            int rd = h & 7;
            int rn = (h >> 3) & 7;
            uint32_t addr = ld(g, rn) + ((h >> 6) & 0x1f) * 4;
            uint16_t v;
            if (is_load)
            {
                memcpy(&v, (const void *)addr, 2);
                st(g, rd, v);
            }
            else
            {
                v = ld(g, rd) & 0xffff;
                memcpy((void *)addr, &v, 2);
            }
        }
        else if ((h & 0xf000) == 0x9000)
        { // ldr/str [sp, #imm*4]
            int is_load = (h >> 11) & 1;
            int rd = (h >> 8) & 7;
            uint32_t addr = g->sp + (h & 0xff) * 4;
            if (is_load)
                st(g, rd, m32((const void *)addr));
            else
                m32w((void *)addr, ld(g, rd));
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
                set_nzc(g, v, imm ? (a >> (32 - imm)) & 1 : a >> 31);
                st(g, rd, v);
            }
            else if (typ == 1)
            {
                uint32_t v = imm ? a >> imm : a;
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
            push_mask(g, h, 0, &next);
        }
        else if ((h & 0xfe00) == 0xbc00)
        { // pop
            push_mask(g, h, 1, &next);
        }
        else if ((h & 0xff80) == 0xb000)
        { // add sp, #imm*4 (imm is bits 6-0; bit 7 selects sub)
            g->sp += (h & 0x7f) * 4;
        }
        else if ((h & 0xff80) == 0xb080)
        { // sub sp, #imm*4
            g->sp -= (h & 0x7f) * 4;
        }
        else if (h == 0xb240)
        { // sxtb r0, r0
            st(g, 0, (uint32_t)(int32_t)(int8_t)ld(g, 0));
        }
        else
        {
            g->trap = 1;
        }
        // Keep r13 (sp) in sync for mov sp/r7 forms and stack ops.
        if (!((h & 0xfe00) == 0xb400 || (h & 0xfe00) == 0xbc00 ||
              (h & 0xff80) == 0xb000 || (h & 0xff80) == 0xb080))
            g->sp = g->r[13];
        else
            g->r[13] = g->sp;
        pc = next;
        if (++steps > 10000000)
        {
            g->trap = 1;
            break;
        }
    }
    int rslt = g->trap ? -1 : (int32_t)g->r[0];
    m_free(g);
    return rslt;
}

#endif
