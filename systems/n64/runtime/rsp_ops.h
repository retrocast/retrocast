/* The RSP's instructions, written once. rsp_plain runs one that does not
 * branch, touch COP0 or break: the interpreter (rsp.c) with the word it
 * fetched, recompiled code (rsp_block.h) with a constant, so that the
 * compiler folds the decoding away. What each does follows ares
 * (docs/sources.md); n64-systemtest checks it against a console's results.
 *
 * The vector unit works on all eight lanes at once, in the compiler's vector
 * types: SSE2 or NEON where there is one, plain code elsewhere. */
#ifndef N64_RSP_OPS_H
#define N64_RSP_OPS_H

#include <stdbool.h>
#include <string.h>
#if defined __SSE2__
#include <emmintrin.h>
#endif

#include "n64.h"

#define ALWAYS inline __attribute__((always_inline))

extern uint16_t rsp_reciprocal[512], rsp_inverse_root[512];

typedef uint16_t u16x8 __attribute__((vector_size(16)));
typedef int16_t s16x8 __attribute__((vector_size(16)));

static ALWAYS u16x8 get(const uint16_t *v) { u16x8 r; memcpy(&r, v, sizeof r); return r; }
static ALWAYS void put(uint16_t *v, u16x8 x) { memcpy(v, &x, sizeof x); }
static ALWAYS u16x8 every(unsigned x) { uint16_t v = (uint16_t)x; return (u16x8){v, v, v, v, v, v, v, v}; }
static ALWAYS u16x8 choose(u16x8 mask, u16x8 a, u16x8 b) { return (mask & a) | (~mask & b); }
static ALWAYS u16x8 big(u16x8 v)                                 /* lanes as DMEM has them, or back */
{
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return v;
#else
    return v << 8 | v >> 8;
#endif
}

/* -- DMEM: any alignment, wrapping at 4 KB ---------------------------- */

static ALWAYS uint8_t load8(const N64 *n, uint32_t a) { return n->sp_mem[a & 0xfff]; }
static ALWAYS void store8(N64 *n, uint32_t a, unsigned v) { n->sp_mem[a & 0xfff] = (uint8_t)v; }

static ALWAYS uint32_t rsp_load(const N64 *n, uint32_t a, unsigned size)
{
    a &= 0xfff;
    const uint8_t *m = n->sp_mem;
    if (size == 2 && a < 0xfff) return (uint32_t)m[a] << 8 | m[a + 1];
    if (size == 4 && a < 0xffd) return (uint32_t)m[a] << 24 | (uint32_t)m[a + 1] << 16 | (uint32_t)m[a + 2] << 8 | m[a + 3];
    uint32_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | load8(n, a + i);
    return v;
}

static ALWAYS void rsp_store(N64 *n, uint32_t a, uint32_t v, unsigned size)
{
    for (unsigned i = size; i-- > 0; v >>= 8) store8(n, a + i, v);
}

/* The instruction at pc, 0 to 0xffc */
static ALWAYS uint32_t rsp_word(const N64 *n, uint32_t pc)
{
    const uint8_t *m = n->sp_mem + 0x1000 + pc;
    return (uint32_t)m[0] << 24 | (uint32_t)m[1] << 16 | (uint32_t)m[2] << 8 | m[3];
}

/* -- vector registers as 16 bytes, the high byte of lane 0 first ------- */

static ALWAYS uint8_t byte(const uint16_t *v, unsigned i) { return (uint8_t)(v[i >> 1 & 7] >> (i & 1 ? 0 : 8)); }

static ALWAYS void set_byte(uint16_t *v, unsigned i, unsigned b)
{
    uint16_t *e = &v[i >> 1 & 7];
    *e = (uint16_t)(i & 1 ? (*e & 0xff00) | (b & 0xff) : (*e & 0x00ff) | (b & 0xff) << 8);
}

static inline int32_t offset7(uint32_t op) { return (int32_t)((op & 0x7f) ^ 0x40) - 0x40; }

static ALWAYS void lwc2(N64 *n, uint32_t op)
{
    rsp *s = &n->rsp;
    unsigned vt = op >> 16 & 31, e = op >> 7 & 15, kind = op >> 11 & 31;
    static const uint8_t scale[12] = {1, 2, 4, 8, 16, 16, 8, 8, 16, 16, 16, 16};
    if (kind >= 12) return;
    uint16_t *v = s->v[vt];
    uint32_t a = s->r[op >> 21 & 31] + (uint32_t)(offset7(op) * scale[kind]);
    switch (kind) {
    case 0: case 1: case 2: case 3:                              /* LBV, LSV, LLV, LDV */
        if (kind == 3 && !(e & 1) && e <= 8 && (a & 0xfff) <= 0xff8) {
            u16x8 half = {0};
            memcpy(&half, n->sp_mem + (a & 0xfff), 8);
            half = big(half);
            memcpy(v + e / 2, &half, 8);
            break;
        }
        if (!(e & 1) && kind && e + scale[kind] <= 16) {
            for (unsigned i = 0; i < scale[kind]; i += 2) v[(e + i) / 2] = (uint16_t)rsp_load(n, a + i, 2);
            break;
        }
        for (unsigned i = e; i < e + scale[kind] && i < 16; ++i) set_byte(v, i, load8(n, a++));
        break;
    case 4: {                                                    /* LQV: up to the 16-byte line's end */
        unsigned end = e + 16 - (a & 15);
        if (!e && end == 16) {
            u16x8 line;
            memcpy(&line, n->sp_mem + (a & 0xfff), 16);
            put(v, big(line));
            break;
        }
        for (unsigned i = e; i < end && i < 16; ++i) set_byte(v, i, load8(n, a++));
        break;
    }
    case 5:                                                      /* LRV: the line's start, to the register's end */
        for (unsigned i = 16 - (a & 15) + e, line = a & ~15u; i < 16; ++i) set_byte(v, i, load8(n, line++));
        break;
    case 6: case 7: case 8: {                                    /* LPV, LUV, LHV: a byte per lane */
        unsigned index = (a & 7) - e, step = kind == 8 ? 2 : 1, shift = kind == 6 ? 8 : 7;
        for (unsigned i = 0; i < 8; ++i)
            v[i] = (uint16_t)(load8(n, (a & ~7u) + ((index + i * step) & 15)) << shift);
        break;
    }
    case 9: {                                                    /* LFV: every fourth byte, half the register */
        unsigned index = (a & 7) - e;
        uint16_t t[8];
        for (unsigned i = 0; i < 4; ++i) {
            t[i] = (uint16_t)(load8(n, (a & ~7u) + ((index + i * 4) & 15)) << 7);
            t[i + 4] = (uint16_t)(load8(n, (a & ~7u) + ((index + i * 4 + 8) & 15)) << 7);
        }
        for (unsigned i = e; i < e + 8 && i < 16; ++i) set_byte(v, i, byte(t, i));
        break;
    }
    case 11: {                                                   /* LTV: a diagonal across eight registers */
        uint32_t line = a & ~7u;
        unsigned at = (e + (a & 8)) & 15;
        for (unsigned i = 0; i < 16; ++i)
            set_byte(s->v[(vt & ~7u) + (((e >> 1) + (i >> 1)) & 7)], i, load8(n, line + ((at + i) & 15)));
        break;
    }
    }
}

static ALWAYS void swc2(N64 *n, uint32_t op)
{
    rsp *s = &n->rsp;
    unsigned vt = op >> 16 & 31, e = op >> 7 & 15, kind = op >> 11 & 31;
    static const uint8_t scale[12] = {1, 2, 4, 8, 16, 16, 8, 8, 16, 16, 16, 16};
    if (kind >= 12) return;
    const uint16_t *v = s->v[vt];
    uint32_t a = s->r[op >> 21 & 31] + (uint32_t)(offset7(op) * scale[kind]), line = a & ~7u;
    switch (kind) {
    case 0: case 1: case 2: case 3:                              /* SBV, SSV, SLV, SDV */
        if (kind == 3 && !(e & 1) && e <= 8 && (a & 0xfff) <= 0xff8) {
            u16x8 half = {0};
            memcpy(&half, v + e / 2, 8);
            half = big(half);
            memcpy(n->sp_mem + (a & 0xfff), &half, 8);
            break;
        }
        if (!(e & 1) && kind) {
            for (unsigned i = 0; i < scale[kind]; i += 2) rsp_store(n, a + i, v[(e + i) / 2 & 7], 2);
            break;
        }
        for (unsigned i = 0; i < scale[kind]; ++i) store8(n, a + i, byte(v, (e + i) & 15));
        break;
    case 4:                                                      /* SQV */
        if (!e && !(a & 15)) {
            u16x8 line = big(get(v));
            memcpy(n->sp_mem + (a & 0xfff), &line, 16);
            break;
        }
        for (unsigned i = 0; i < 16 - (a & 15); ++i) store8(n, a + i, byte(v, (e + i) & 15));
        break;
    case 5:                                                      /* SRV */
        for (unsigned i = 0; i < (a & 15); ++i)
            store8(n, (a & ~15u) + i, byte(v, (e + i + 16 - (a & 15)) & 15));
        break;
    case 6: case 7:                                              /* SPV, SUV: each the other's in the upper half */
        for (unsigned i = e; i < e + 8; ++i)
            store8(n, a++, v[i & 7] >> (((i & 15) < 8) == (kind == 6) ? 8 : 7));
        break;
    case 8:                                                      /* SHV */
        for (unsigned i = 0; i < 16; i += 2)
            store8(n, line + (((a & 7) + i) & 15), byte(v, (e + i) & 15) << 1 | byte(v, (e + i + 1) & 15) >> 7);
        break;
    case 9: {                                                    /* SFV: only these elements store lanes, the others 0 */
        static const int8_t first[16] = {0, 6, -1, -1, 1, 7, -1, -1, 4, -1, -1, 3, 5, -1, -1, 0};
        for (unsigned i = 0; i < 4; ++i) {
            int f = first[e];
            unsigned lane = f < 0 ? 0 : ((unsigned)f & 4) | (((unsigned)f + i) & 3);
            store8(n, line + (((a & 7) + i * 4) & 15), f < 0 ? 0 : v[lane] >> 7);
        }
        break;
    }
    case 10:                                                     /* SWV */
        for (unsigned i = 0; i < 16; ++i) store8(n, line + (((a & 7) + i) & 15), byte(v, (e + i) & 15));
        break;
    case 11:                                                     /* STV */
        for (unsigned i = 0; i < 16; ++i)
            store8(n, line + (((a & 7) - (e & ~1u) + i) & 15),
                   byte(s->v[(vt & ~7u) + (i >> 1)], (16 - (e & ~1u) + i) & 15));
        break;
    }
}

/* -- the vector unit --------------------------------------------------- */

/* The high halves of the lanes' products, both unsigned or both signed. */
static ALWAYS u16x8 high_unsigned(u16x8 a, u16x8 b)
{
#if defined __SSE2__
    return (u16x8)_mm_mulhi_epu16((__m128i)a, (__m128i)b);
#else
    for (unsigned i = 0; i < 8; ++i) a[i] = (uint16_t)((uint32_t)a[i] * b[i] >> 16);
    return a;
#endif
}

static ALWAYS u16x8 sign(u16x8 a) { return (u16x8)((s16x8)a >> 15); }
static ALWAYS u16x8 high_mixed(u16x8 a, u16x8 b) { return high_unsigned(a, b) - (sign(a) & b); }  /* a signed */
static ALWAYS u16x8 high_signed(u16x8 a, u16x8 b)
{
#if defined __SSE2__
    return (u16x8)_mm_mulhi_epi16((__m128i)a, (__m128i)b);
#else
    return high_mixed(a, b) - (sign(b) & a);
#endif
}

/* The accumulator: 48 bits a lane */
typedef struct acc { u16x8 h, m, l; } acc;

static ALWAYS acc acc_add(acc a, acc b)
{
    u16x8 l = a.l + b.l, carry = (u16x8)(l < b.l), m = a.m + b.m, over = (u16x8)(m < b.m);
    m -= carry;                                                  /* a mask is -1 */
    return (acc){a.h + b.h - over - (carry & (u16x8)(m == 0)), m, l};
}

/* The accumulator's middle, clamped as signed or unsigned; its low half
 * where the top fits 16 bits, else 0 or 0xffff. */
static ALWAYS u16x8 sat_signed(acc a) { return choose((u16x8)(a.h == sign(a.m)), a.m, sign(a.h) ^ 0x7fff); }
static ALWAYS u16x8 sat_unsigned(acc a) { return ~sign(a.h) & (a.m | (u16x8)((a.h | sign(a.m)) != 0)); }
static ALWAYS u16x8 sat_low(acc a) { return choose((u16x8)(a.h == sign(a.m)), a.l, ~sign(a.h)); }

static inline int16_t clamp16(int32_t v) { return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

/* VRCP, VRCPL, VRSQ and VRSQL: the table's 16 bits, shifted into place. */
static inline uint32_t divide(rsp *s, uint16_t lane, bool low, bool root)
{
    int32_t in = low && s->div_high ? (int32_t)((uint32_t)s->div_in << 16 | lane) : (int16_t)lane;
    uint32_t mask = in < 0 ? 0xffffffffu : 0, data = (uint32_t)in ^ mask;
    if (in > -32768) data -= mask;
    if (!data) return 0x7fffffff;
    if (in == -32768) return 0xffff0000u;
    unsigned shift = (unsigned)__builtin_clz(data);
    unsigned index = (data << shift & 0x7fc00000u) >> 22;
    uint32_t bits = root ? rsp_inverse_root[(index & 0x1fe) | (shift & 1)] : rsp_reciprocal[index];
    return ((0x10000 | bits) << 14 >> (root ? (31 - shift) >> 1 : 31 - shift)) ^ mask;
}

/* vt's lanes as e picks them: all, the even or odd, one of each half, or one. */
static ALWAYS u16x8 elements(const uint16_t *vt, unsigned e)
{
#define PAIRS(k) (u16x8){vt[k], vt[k], vt[2 + (k)], vt[2 + (k)], vt[4 + (k)], vt[4 + (k)], vt[6 + (k)], vt[6 + (k)]}
#define HALVES(k) (u16x8){vt[k], vt[k], vt[k], vt[k], vt[4 + (k)], vt[4 + (k)], vt[4 + (k)], vt[4 + (k)]}
    if (e < 2) return get(vt);
    if (e >= 8) return every(vt[e & 7]);
    return e < 4 ? PAIRS(e & 1) : HALVES(e & 3);
#undef PAIRS
#undef HALVES
}

static ALWAYS void vector_op(rsp *s, uint32_t op)
{
    unsigned e = op >> 21 & 15, vs = op >> 11 & 31, fn = op & 0x3f;
    const uint16_t *vt = s->v[op >> 16 & 31];
    uint16_t *vd = s->v[op >> 6 & 31];
    const u16x8 a = get(s->v[vs]), b = elements(vt, e), zero = {0};
    u16x8 d = zero;
#define KEEP() (put(s->acch, x.h), put(s->accm, x.m), put(s->accl, x.l))
#define ACC (acc){get(s->acch), get(s->accm), get(s->accl)}
#define FLAG(f) (-get(s->f))                                     /* as a mask */
#define SET(f, mask) put(s->f, (u16x8)(mask) & 1)
#define CLEAR(f) put(s->f, zero)

    switch (fn) {
    case 0x00: case 0x01: case 0x08: case 0x09: {                /* VMULF, VMULU, VMACF, VMACU: twice the product */
        u16x8 low = a * b, high = high_signed(a, b);
        acc x = {sign(high), high << 1 | low >> 15, low << 1};
        x = acc_add(x, fn < 8 ? (acc){zero, zero, every(0x8000)} : ACC);
        KEEP();
        d = fn & 1 ? sat_unsigned(x) : sat_signed(x);
        break;
    }
    case 0x02: case 0x0a: {                                      /* VRNDP, VRNDN: vs's number picks the half */
        acc x = ACC, add = vs & 1 ? (acc){sign(b), b, zero} : (acc){sign(b), sign(b), b};
        u16x8 on = fn == 0x0a ? sign(x.h) : ~sign(x.h);
        x = acc_add(x, (acc){add.h & on, add.m & on, add.l & on});
        KEEP();
        d = sat_signed(x);
        break;
    }
    case 0x03:                                                   /* VMULQ */
        for (unsigned i = 0; i < 8; ++i) {
            int32_t p = (int16_t)a[i] * (int16_t)b[i];
            if (p < 0) p += 31;
            s->acch[i] = (uint16_t)(p >> 16);
            s->accm[i] = (uint16_t)p;
            s->accl[i] = 0;
            d[i] = clamp16(p >> 1) & 0xfff0;
        }
        break;
    case 0x0b:                                                   /* VMACQ */
        for (unsigned i = 0; i < 8; ++i) {
            int32_t p = (int32_t)((uint32_t)s->acch[i] << 16 | s->accm[i]);
            if (!(p & 32)) p += p < 0 ? 32 : p >= 32 ? -32 : 0;
            s->acch[i] = (uint16_t)(p >> 16);
            s->accm[i] = (uint16_t)p;
            d[i] = clamp16(p >> 1) & 0xfff0;
        }
        break;
    case 0x04: case 0x0c: {                                      /* VMUDL, VMADL */
        acc x = {zero, zero, high_unsigned(a, b)};
        if (fn & 8) x = acc_add(ACC, x);
        KEEP();
        d = fn & 8 ? sat_low(x) : x.l;
        break;
    }
    case 0x05: case 0x0d: {                                      /* VMUDM, VMADM */
        u16x8 high = high_mixed(a, b);
        acc x = {sign(high), high, a * b};
        if (fn & 8) x = acc_add(ACC, x);
        KEEP();
        d = fn & 8 ? sat_signed(x) : x.m;
        break;
    }
    case 0x06: case 0x0e: {                                      /* VMUDN, VMADN */
        u16x8 high = high_mixed(b, a);
        acc x = {sign(high), high, a * b};
        if (fn & 8) x = acc_add(ACC, x);
        KEEP();
        d = fn & 8 ? sat_low(x) : x.l;
        break;
    }
    case 0x07: case 0x0f: {                                      /* VMUDH, VMADH */
        acc x = {high_signed(a, b), a * b, zero};
        if (fn & 8) x = acc_add(ACC, x);
        KEEP();
        d = sat_signed(x);
        break;
    }

    case 0x10: case 0x11: {                                      /* VADD, VSUB, clamped where the sign overflows */
        u16x8 r = fn & 1 ? a - b - get(s->vcol) : a + b + get(s->vcol);
        u16x8 over = sign(fn & 1 ? (a ^ b) & (a ^ r) : (a ^ r) & (b ^ r));
        put(s->accl, r);
        d = choose(over, sign(a) ^ 0x7fff, r);
        CLEAR(vcol); CLEAR(vcoh);
        break;
    }
    case 0x13: {                                                 /* VABS */
        u16x8 r = choose(sign(a), -b, b & (u16x8)(a != 0));
        put(s->accl, r);
        d = r + (sign(a) & (u16x8)(b == 0x8000));                /* 32768 to 32767 */
        break;
    }
    case 0x14:                                                   /* VADDC */
        d = a + b;
        put(s->accl, d);
        SET(vcol, d < a);
        CLEAR(vcoh);
        break;
    case 0x15:                                                   /* VSUBC */
        d = a - b;
        put(s->accl, d);
        SET(vcol, a < b);
        SET(vcoh, a != b);
        break;
    case 0x1d:                                                   /* VSAR */
        if (e >= 8 && e <= 10) d = get(e == 8 ? s->acch : e == 9 ? s->accm : s->accl);
        break;

    case 0x20: case 0x21: case 0x22: case 0x23: {                /* VLT, VEQ, VNE, VGE */
        u16x8 same = (u16x8)(a == b), low = FLAG(vcol), high = FLAG(vcoh);
        u16x8 on = fn == 0x20 ? (u16x8)((s16x8)a < (s16x8)b) | (same & low & high) : fn == 0x21 ? same & ~high
                 : fn == 0x22 ? ~same | high : (u16x8)((s16x8)a > (s16x8)b) | (same & ~(low & high));
        SET(vccl, on);
        d = choose(on, a, b);
        put(s->accl, d);
        CLEAR(vcch); CLEAR(vcol); CLEAR(vcoh);
        break;
    }
    case 0x24: {                                                 /* VCL: VCH's comparison, on the low halves */
        u16x8 low = FLAG(vcol), high = FLAG(vcoh), le = FLAG(vccl), ge = FLAG(vcch), sum = a + b;
        u16x8 none = (u16x8)(sum == 0), fits = (u16x8)(sum >= a);   /* no carry */
        le = choose(low & ~high, choose(FLAG(vce), none | fits, none & fits), le);
        ge = choose(~low & ~high, (u16x8)(a >= b), ge);
        SET(vccl, le);
        SET(vcch, ge);
        d = choose(low, choose(le, -b, a), choose(ge, b, a));
        put(s->accl, d);
        CLEAR(vcol); CLEAR(vcoh); CLEAR(vce);
        break;
    }
    case 0x25: case 0x26: {                                      /* VCH, VCR: clamp a to -b..b; VCR in ones' complement */
        u16x8 differ = sign(a ^ b), r = choose(differ, a + b, a - b), negative = sign(b);
        u16x8 le = choose(differ, sign(r) | (fn == 0x25 ? (u16x8)(r == 0) : zero), negative);
        u16x8 ge = choose(differ, negative, ~sign(r));
        SET(vccl, le);
        SET(vcch, ge);
        d = choose(differ, choose(le, fn == 0x25 ? -b : ~b, a), choose(ge, b, a));
        put(s->accl, d);
        if (fn == 0x25) {
            SET(vcol, differ);
            SET(vcoh, (u16x8)(r != 0) & (u16x8)(a != ~b));
            SET(vce, differ & (u16x8)(r == 0xffff));
        } else {
            CLEAR(vcol); CLEAR(vcoh); CLEAR(vce);
        }
        break;
    }
    case 0x27:                                                   /* VMRG */
        d = choose(FLAG(vccl), a, b);
        put(s->accl, d);
        CLEAR(vcol); CLEAR(vcoh);
        break;
    case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d:  /* VAND, VNAND, VOR, VNOR, VXOR, VNXOR */
        d = fn < 0x2a ? a & b : fn < 0x2c ? a | b : a ^ b;
        if (fn & 1) d = ~d;
        put(s->accl, d);
        break;

    case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: {
        /* one lane: vs's number picks vd's, e's low bits vt's */
        uint16_t lane = vt[e & 7], out;
        if (fn == 0x33) {                                        /* VMOV */
            out = b[vs & 7];
        } else if (fn == 0x32 || fn == 0x36) {                   /* VRCPH, VRSQH */
            out = s->div_out;
            s->div_in = lane;
            s->div_high = 1;
        } else {                                                 /* VRCP, VRCPL, VRSQ, VRSQL */
            uint32_t r = divide(s, lane, fn & 1, fn >= 0x34);
            out = (uint16_t)r;
            s->div_out = (uint16_t)(r >> 16);
            s->div_high = 0;
        }
        put(s->accl, b);
        vd[vs & 7] = out;
        return;
    }
    case 0x37: case 0x3f: return;                                /* VNOP, VNULL */
    default: put(s->accl, a + b); break;                         /* the rest: a sum in the accumulator, 0 in vd */
    }
    put(vd, d);
#undef KEEP
#undef ACC
#undef FLAG
#undef SET
#undef CLEAR
}

static ALWAYS void cop2(rsp *s, uint32_t op)
{
    unsigned rt = op >> 16 & 31, rd = op >> 11 & 31, e = op >> 7 & 15;
    uint16_t *lo = (rd & 3) == 0 ? s->vcol : (rd & 3) == 1 ? s->vccl : s->vce;
    uint16_t *hi = (rd & 3) == 0 ? s->vcoh : (rd & 3) == 1 ? s->vcch : NULL;
    if (op & 1u << 25) {
        vector_op(s, op);
        return;
    }
    switch (op >> 21 & 15) {
    case 0:                                                      /* MFC2 */
        if (rt) s->r[rt] = (uint32_t)(int16_t)(byte(s->v[rd], e) << 8 | byte(s->v[rd], (e + 1) & 15));
        break;
    case 2: {                                                    /* CFC2 */
        unsigned v = 0;
        for (unsigned i = 0; i < 8; ++i) v |= (unsigned)lo[i] << i | (hi ? (unsigned)hi[i] << (8 + i) : 0);
        if (rt) s->r[rt] = (uint32_t)(int16_t)v;
        break;
    }
    case 4:                                                      /* MTC2 */
        set_byte(s->v[rd], e, s->r[rt] >> 8);
        if (e != 15) set_byte(s->v[rd], e + 1, s->r[rt]);
        break;
    case 6:                                                      /* CTC2 */
        for (unsigned i = 0; i < 8; ++i) {
            lo[i] = s->r[rt] >> i & 1;
            if (hi) hi[i] = s->r[rt] >> (8 + i) & 1;
        }
        break;
    }
}

/* -- the scalar unit --------------------------------------------------- */

/* A branch's condition; true for the jumps. */
static ALWAYS bool rsp_taken(const rsp *s, uint32_t op)
{
    uint32_t a = s->r[op >> 21 & 31], b = s->r[op >> 16 & 31];
    switch (op >> 26) {
    case 0x01: return (a >> 31) != (op >> 16 & 1);               /* BLTZ, BGEZ and with a link */
    case 0x04: return a == b;
    case 0x05: return a != b;
    case 0x06: return (int32_t)a <= 0;
    case 0x07: return (int32_t)a > 0;
    default: return true;
    }
}

static ALWAYS void rsp_plain(N64 *n, uint32_t op)
{
    rsp *s = &n->rsp;
    unsigned rt = op >> 16 & 31, rd = op >> 11 & 31, sa = op >> 6 & 31;
    uint32_t a = s->r[op >> 21 & 31], b = s->r[rt], imm = (uint32_t)(int16_t)op, uimm = op & 0xffff, v;
    switch (op >> 26) {
    case 0x00:
        switch (op & 0x3f) {
        case 0x00: v = b << sa; break;
        case 0x02: v = b >> sa; break;
        case 0x03: v = (uint32_t)((int32_t)b >> sa); break;
        case 0x04: v = b << (a & 31); break;
        case 0x06: v = b >> (a & 31); break;
        case 0x07: v = (uint32_t)((int32_t)b >> (a & 31)); break;
        case 0x20: case 0x21: v = a + b; break;
        case 0x22: case 0x23: v = a - b; break;
        case 0x24: v = a & b; break;
        case 0x25: v = a | b; break;
        case 0x26: v = a ^ b; break;
        case 0x27: v = ~(a | b); break;
        case 0x2a: v = (int32_t)a < (int32_t)b; break;
        case 0x2b: v = a < b; break;
        default: v = a >> (a & 31); break;                       /* no such instruction: what the console does */
        }
        if (rd) s->r[rd] = v;
        return;
    case 0x08: case 0x09: v = a + imm; break;
    case 0x0a: v = (int32_t)a < (int32_t)imm; break;
    case 0x0b: v = a < imm; break;
    case 0x0c: v = a & uimm; break;
    case 0x0d: v = a | uimm; break;
    case 0x0e: v = a ^ uimm; break;
    case 0x0f: v = uimm << 16; break;
    case 0x12: cop2(s, op); return;
    case 0x20: v = (uint32_t)(int8_t)load8(n, a + imm); break;
    case 0x21: v = (uint32_t)(int16_t)rsp_load(n, a + imm, 2); break;
    case 0x23: case 0x27: v = rsp_load(n, a + imm, 4); break;
    case 0x24: v = load8(n, a + imm); break;
    case 0x25: v = rsp_load(n, a + imm, 2); break;
    case 0x28: store8(n, a + imm, b); return;
    case 0x29: rsp_store(n, a + imm, b, 2); return;
    case 0x2b: rsp_store(n, a + imm, b, 4); return;
    case 0x32: lwc2(n, op); return;
    case 0x3a: swc2(n, op); return;
    default: return;
    }
    if (rt) s->r[rt] = v;
}

#endif
