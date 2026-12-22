/* The RSP's interpreter. What each instruction does follows ares
 * (docs/sources.md); n64-systemtest checks it against a console's results. */
#include "rsp.h"

#include <stdbool.h>
#include <string.h>

#include "n64.h"

static uint16_t reciprocal[512], inverse_root[512];

void rsp_init(void)
{
    reciprocal[0] = 0xffff;
    for (uint32_t i = 1; i < 512; ++i)
        reciprocal[i] = (uint16_t)((((uint64_t)1 << 34) / (i + 512) + 1) >> 8);
    for (uint32_t i = 0; i < 512; ++i) {
        uint64_t a = (i + 512) >> (i & 1), b = 1 << 17;          /* the largest b below 2^22 / sqrt(a) */
        for (uint64_t bit = 1 << 16; bit; bit >>= 1)
            if (a * (b + bit) * (b + bit) < (uint64_t)1 << 44) b += bit;
        inverse_root[i] = (uint16_t)(b >> 1);
    }
}

void rsp_set_pc(rsp *s, uint32_t pc)
{
    s->pc = pc & 0xffc;
    s->next = (s->pc + 4) & 0xffc;
}

/* -- DMEM: any alignment, wrapping at 4 KB ---------------------------- */

static uint8_t load8(const N64 *n, uint32_t a) { return n->sp_mem[a & 0xfff]; }
static void store8(N64 *n, uint32_t a, unsigned v) { n->sp_mem[a & 0xfff] = (uint8_t)v; }

static uint32_t load(const N64 *n, uint32_t a, unsigned size)
{
    uint32_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | load8(n, a + i);
    return v;
}

static void store(N64 *n, uint32_t a, uint32_t v, unsigned size)
{
    for (unsigned i = size; i-- > 0; v >>= 8) store8(n, a + i, v);
}

/* -- vector registers as 16 bytes, the high byte of lane 0 first ------- */

static uint8_t byte(const uint16_t *v, unsigned i) { return (uint8_t)(v[i >> 1 & 7] >> (i & 1 ? 0 : 8)); }

static void set_byte(uint16_t *v, unsigned i, unsigned b)
{
    uint16_t *e = &v[i >> 1 & 7];
    *e = (uint16_t)(i & 1 ? (*e & 0xff00) | (b & 0xff) : (*e & 0x00ff) | (b & 0xff) << 8);
}

static int32_t offset7(uint32_t op) { return (int32_t)((op & 0x7f) ^ 0x40) - 0x40; }

static void lwc2(N64 *n, uint32_t op)
{
    rsp *s = &n->rsp;
    unsigned vt = op >> 16 & 31, e = op >> 7 & 15, kind = op >> 11 & 31;
    static const uint8_t scale[12] = {1, 2, 4, 8, 16, 16, 8, 8, 16, 16, 16, 16};
    if (kind >= 12) return;
    uint16_t *v = s->v[vt];
    uint32_t a = s->r[op >> 21 & 31] + (uint32_t)(offset7(op) * scale[kind]);
    switch (kind) {
    case 0: case 1: case 2: case 3:                              /* LBV, LSV, LLV, LDV */
        for (unsigned i = e; i < e + scale[kind] && i < 16; ++i) set_byte(v, i, load8(n, a++));
        break;
    case 4: {                                                    /* LQV: up to the 16-byte line's end */
        unsigned end = e + 16 - (a & 15);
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

static void swc2(N64 *n, uint32_t op)
{
    rsp *s = &n->rsp;
    unsigned vt = op >> 16 & 31, e = op >> 7 & 15, kind = op >> 11 & 31;
    static const uint8_t scale[12] = {1, 2, 4, 8, 16, 16, 8, 8, 16, 16, 16, 16};
    if (kind >= 12) return;
    const uint16_t *v = s->v[vt];
    uint32_t a = s->r[op >> 21 & 31] + (uint32_t)(offset7(op) * scale[kind]), line = a & ~7u;
    switch (kind) {
    case 0: case 1: case 2: case 3:                              /* SBV, SSV, SLV, SDV */
        for (unsigned i = 0; i < scale[kind]; ++i) store8(n, a + i, byte(v, (e + i) & 15));
        break;
    case 4:                                                      /* SQV */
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

static uint16_t clamp16(int32_t v) { return (uint16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }

static int64_t acc_get(const rsp *s, unsigned i)
{
    return (int64_t)(int16_t)s->acch[i] * ((int64_t)1 << 32) + (int64_t)((uint32_t)s->accm[i] << 16 | s->accl[i]);
}

static void acc_set(rsp *s, unsigned i, int64_t v)
{
    s->acch[i] = (uint16_t)(v >> 32);
    s->accm[i] = (uint16_t)(v >> 16);
    s->accl[i] = (uint16_t)v;
}

static int32_t acc_top(const rsp *s, unsigned i) { return (int32_t)((uint32_t)s->acch[i] << 16 | s->accm[i]); }

/* The accumulator's middle, clamped as signed or unsigned; its low half
 * where the top fits 16 bits, else 0 or 0xffff. */
static uint16_t sat_signed(const rsp *s, unsigned i) { return clamp16(acc_top(s, i)); }
static uint16_t sat_unsigned(const rsp *s, unsigned i)
{
    int32_t t = acc_top(s, i);
    return (uint16_t)(t < 0 ? 0 : t > 32767 ? 0xffff : t);
}
static uint16_t sat_low(const rsp *s, unsigned i)
{
    int32_t t = acc_top(s, i);
    return t < -32768 ? 0 : t > 32767 ? 0xffff : s->accl[i];
}

/* VRCP, VRCPL, VRSQ and VRSQL: the table's 16 bits, shifted into place. */
static uint32_t divide(rsp *s, uint16_t lane, bool low, bool root)
{
    int32_t in = low && s->div_high ? (int32_t)((uint32_t)s->div_in << 16 | lane) : (int16_t)lane;
    uint32_t mask = in < 0 ? 0xffffffffu : 0, data = (uint32_t)in ^ mask;
    if (in > -32768) data -= mask;
    if (!data) return 0x7fffffff;
    if (in == -32768) return 0xffff0000u;
    unsigned shift = 0;
    while (!(data << shift & 0x80000000u)) ++shift;
    unsigned index = (data << shift & 0x7fc00000u) >> 22;
    uint32_t bits = root ? inverse_root[(index & 0x1fe) | (shift & 1)] : reciprocal[index];
    return ((0x10000 | bits) << 14 >> (root ? (31 - shift) >> 1 : 31 - shift)) ^ mask;
}

static const uint8_t lanes[16][8] = {
    {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 0, 2, 2, 4, 4, 6, 6}, {1, 1, 3, 3, 5, 5, 7, 7},
    {0, 0, 0, 0, 4, 4, 4, 4}, {1, 1, 1, 1, 5, 5, 5, 5}, {2, 2, 2, 2, 6, 6, 6, 6}, {3, 3, 3, 3, 7, 7, 7, 7},
    {0, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3, 3, 3},
    {4, 4, 4, 4, 4, 4, 4, 4}, {5, 5, 5, 5, 5, 5, 5, 5}, {6, 6, 6, 6, 6, 6, 6, 6}, {7, 7, 7, 7, 7, 7, 7, 7},
};

#define EACH for (unsigned i = 0; i < 8; ++i)
#define CLEAR(f) memset(s->f, 0, sizeof s->f)

static void vector_op(rsp *s, uint32_t op)
{
    unsigned e = op >> 21 & 15, vs = op >> 11 & 31, fn = op & 0x3f;
    const uint16_t *vt = s->v[op >> 16 & 31];
    uint16_t *vd = s->v[op >> 6 & 31];
    uint16_t a[8], b[8], d[8];                                   /* copies: vd may be vs or vt */
    memcpy(a, s->v[vs], sizeof a);
    EACH b[i] = vt[lanes[e][i]];
#define A ((int16_t)a[i])
#define B ((int16_t)b[i])

    switch (fn) {
    case 0x00: EACH { acc_set(s, i, (int64_t)A * B * 2 + 0x8000); d[i] = sat_signed(s, i); } break;    /* VMULF */
    case 0x01: EACH { acc_set(s, i, (int64_t)A * B * 2 + 0x8000); d[i] = sat_unsigned(s, i); } break;  /* VMULU */
    case 0x02: case 0x0a:                                        /* VRNDP, VRNDN: vs's number picks the half */
        EACH {
            int64_t acc = acc_get(s, i), add = vs & 1 ? (int64_t)B * 65536 : B;
            if ((acc < 0) == (fn == 0x0a)) acc_set(s, i, acc + add);
            d[i] = sat_signed(s, i);
        }
        break;
    case 0x03:                                                   /* VMULQ */
        EACH {
            int32_t p = A * B;
            if (p < 0) p += 31;
            acc_set(s, i, (int64_t)p * 65536);
            d[i] = clamp16(p >> 1) & 0xfff0;
        }
        break;
    case 0x04: EACH { acc_set(s, i, (uint32_t)a[i] * b[i] >> 16); d[i] = s->accl[i]; } break;          /* VMUDL */
    case 0x05: EACH { acc_set(s, i, (int64_t)A * b[i]); d[i] = s->accm[i]; } break;                    /* VMUDM */
    case 0x06: EACH { acc_set(s, i, (int64_t)a[i] * B); d[i] = s->accl[i]; } break;                    /* VMUDN */
    case 0x07: EACH { acc_set(s, i, (int64_t)A * B * 65536); d[i] = sat_signed(s, i); } break;         /* VMUDH */
    case 0x08: EACH { acc_set(s, i, acc_get(s, i) + (int64_t)A * B * 2); d[i] = sat_signed(s, i); } break;   /* VMACF */
    case 0x09: EACH { acc_set(s, i, acc_get(s, i) + (int64_t)A * B * 2); d[i] = sat_unsigned(s, i); } break; /* VMACU */
    case 0x0b:                                                   /* VMACQ */
        EACH {
            int32_t p = acc_top(s, i);
            if (!(p & 32)) p += p < 0 ? 32 : p >= 32 ? -32 : 0;
            s->acch[i] = (uint16_t)(p >> 16);
            s->accm[i] = (uint16_t)p;
            d[i] = clamp16(p >> 1) & 0xfff0;
        }
        break;
    case 0x0c: EACH { acc_set(s, i, acc_get(s, i) + ((uint32_t)a[i] * b[i] >> 16)); d[i] = sat_low(s, i); } break; /* VMADL */
    case 0x0d: EACH { acc_set(s, i, acc_get(s, i) + (int64_t)A * b[i]); d[i] = sat_signed(s, i); } break;          /* VMADM */
    case 0x0e: EACH { acc_set(s, i, acc_get(s, i) + (int64_t)a[i] * B); d[i] = sat_low(s, i); } break;             /* VMADN */
    case 0x0f: EACH { acc_set(s, i, acc_get(s, i) + (int64_t)A * B * 65536); d[i] = sat_signed(s, i); } break;     /* VMADH */

    case 0x10: EACH { int32_t r = A + B + s->vcol[i]; s->accl[i] = (uint16_t)r; d[i] = clamp16(r); }   /* VADD */
        CLEAR(vcol); CLEAR(vcoh);
        break;
    case 0x11: EACH { int32_t r = A - B - s->vcol[i]; s->accl[i] = (uint16_t)r; d[i] = clamp16(r); }   /* VSUB */
        CLEAR(vcol); CLEAR(vcoh);
        break;
    case 0x13:                                                   /* VABS */
        EACH { int32_t r = A < 0 ? -B : A ? B : 0; s->accl[i] = (uint16_t)r; d[i] = clamp16(r); }
        break;
    case 0x14:                                                   /* VADDC */
        EACH { uint32_t r = (uint32_t)a[i] + b[i]; d[i] = s->accl[i] = (uint16_t)r; s->vcol[i] = r >> 16; }
        CLEAR(vcoh);
        break;
    case 0x15:                                                   /* VSUBC */
        EACH { d[i] = s->accl[i] = (uint16_t)(a[i] - b[i]); s->vcol[i] = a[i] < b[i]; s->vcoh[i] = a[i] != b[i]; }
        break;
    case 0x1d:                                                   /* VSAR */
        if (e < 8 || e > 10) memset(d, 0, sizeof d);
        else memcpy(d, e == 8 ? s->acch : e == 9 ? s->accm : s->accl, sizeof d);
        break;

    case 0x20: EACH { s->vccl[i] = A < B || (A == B && s->vcol[i] && s->vcoh[i]); } goto select;       /* VLT */
    case 0x21: EACH { s->vccl[i] = a[i] == b[i] && !s->vcoh[i]; } goto select;                         /* VEQ */
    case 0x22: EACH { s->vccl[i] = a[i] != b[i] || s->vcoh[i]; } goto select;                          /* VNE */
    case 0x23: EACH { s->vccl[i] = A > B || (A == B && !(s->vcol[i] && s->vcoh[i])); }                 /* VGE */
    select:
        EACH d[i] = s->accl[i] = s->vccl[i] ? a[i] : b[i];
        CLEAR(vcch); CLEAR(vcol); CLEAR(vcoh);
        break;
    case 0x24:                                                   /* VCL: VCH's comparison, on the low halves */
        EACH {
            if (s->vcol[i]) {
                if (!s->vcoh[i]) {
                    uint32_t sum = (uint32_t)a[i] + b[i];
                    bool zero = !(sum & 0xffff), carry = sum > 0xffff;
                    s->vccl[i] = s->vce[i] ? zero || !carry : zero && !carry;
                }
                d[i] = s->vccl[i] ? (uint16_t)-b[i] : a[i];
            } else {
                if (!s->vcoh[i]) s->vcch[i] = a[i] >= b[i];
                d[i] = s->vcch[i] ? b[i] : a[i];
            }
            s->accl[i] = d[i];
        }
        CLEAR(vcol); CLEAR(vcoh); CLEAR(vce);
        break;
    case 0x25:                                                   /* VCH: clamp a to -b..b */
        EACH {
            bool sign = (a[i] ^ b[i]) >> 15;
            int16_t r = (int16_t)(sign ? a[i] + b[i] : a[i] - b[i]);
            s->vccl[i] = sign ? r <= 0 : B < 0;
            s->vcch[i] = sign ? B < 0 : r >= 0;
            s->vcol[i] = sign;
            s->vcoh[i] = r != 0 && a[i] != (uint16_t)~b[i];
            s->vce[i] = sign && r == -1;
            d[i] = s->accl[i] = sign ? (s->vccl[i] ? (uint16_t)-b[i] : a[i]) : (s->vcch[i] ? b[i] : a[i]);
        }
        break;
    case 0x26:                                                   /* VCR: the same in ones' complement */
        EACH {
            bool sign = (a[i] ^ b[i]) >> 15;
            s->vccl[i] = sign ? A + B + 1 <= 0 : B < 0;
            s->vcch[i] = sign ? B < 0 : A - B >= 0;
            d[i] = s->accl[i] = sign ? (s->vccl[i] ? (uint16_t)~b[i] : a[i]) : (s->vcch[i] ? b[i] : a[i]);
        }
        CLEAR(vcol); CLEAR(vcoh); CLEAR(vce);
        break;
    case 0x27:                                                   /* VMRG */
        EACH d[i] = s->accl[i] = s->vccl[i] ? a[i] : b[i];
        CLEAR(vcol); CLEAR(vcoh);
        break;
    case 0x28: EACH d[i] = s->accl[i] = a[i] & b[i]; break;                                            /* VAND */
    case 0x29: EACH d[i] = s->accl[i] = (uint16_t)~(a[i] & b[i]); break;                               /* VNAND */
    case 0x2a: EACH d[i] = s->accl[i] = a[i] | b[i]; break;                                            /* VOR */
    case 0x2b: EACH d[i] = s->accl[i] = (uint16_t)~(a[i] | b[i]); break;                               /* VNOR */
    case 0x2c: EACH d[i] = s->accl[i] = a[i] ^ b[i]; break;                                            /* VXOR */
    case 0x2d: EACH d[i] = s->accl[i] = (uint16_t)~(a[i] ^ b[i]); break;                               /* VNXOR */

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
        memcpy(s->accl, b, sizeof b);
        vd[vs & 7] = out;
        return;
    }
    case 0x37: case 0x3f: return;                                /* VNOP, VNULL */
    default:                                                     /* the rest: a sum in the accumulator, 0 in vd */
        EACH { s->accl[i] = (uint16_t)(a[i] + b[i]); d[i] = 0; }
        break;
    }
    memcpy(vd, d, sizeof d);
#undef A
#undef B
}

static void cop2(rsp *s, uint32_t op)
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
        s->r[rt] = (uint32_t)(int16_t)(byte(s->v[rd], e) << 8 | byte(s->v[rd], (e + 1) & 15));
        break;
    case 2: {                                                    /* CFC2 */
        unsigned v = 0;
        EACH v |= (unsigned)lo[i] << i | (hi ? (unsigned)hi[i] << (8 + i) : 0);
        s->r[rt] = (uint32_t)(int16_t)v;
        break;
    }
    case 4:                                                      /* MTC2 */
        set_byte(s->v[rd], e, s->r[rt] >> 8);
        if (e != 15) set_byte(s->v[rd], e + 1, s->r[rt]);
        break;
    case 6:                                                      /* CTC2 */
        EACH {
            lo[i] = s->r[rt] >> i & 1;
            if (hi) hi[i] = s->r[rt] >> (8 + i) & 1;
        }
        break;
    }
}

/* -- the scalar unit --------------------------------------------------- */

static void step(N64 *n)
{
    rsp *s = &n->rsp;
    uint32_t pc = s->pc, op = 0;
    for (unsigned i = 0; i < 4; ++i) op = op << 8 | n->sp_mem[0x1000 + pc + i];
    unsigned rs = op >> 21 & 31, rt = op >> 16 & 31, rd = op >> 11 & 31, sa = op >> 6 & 31;
    uint32_t a = s->r[rs], b = s->r[rt], imm = (uint32_t)(int16_t)op, uimm = op & 0xffff;
    uint32_t target = pc + 4 + (imm << 2), link = (pc + 8) & 0xfff;
    s->pc = s->next;
    s->next = (s->next + 4) & 0xffc;
#define BRANCH(to) (s->next = (to) & 0xffc)

    switch (op >> 26) {
    case 0x00:
        switch (op & 0x3f) {
        case 0x00: s->r[rd] = b << sa; break;
        case 0x02: s->r[rd] = b >> sa; break;
        case 0x03: s->r[rd] = (uint32_t)((int32_t)b >> sa); break;
        case 0x04: s->r[rd] = b << (a & 31); break;
        case 0x06: s->r[rd] = b >> (a & 31); break;
        case 0x07: s->r[rd] = (uint32_t)((int32_t)b >> (a & 31)); break;
        case 0x08: BRANCH(a); break;
        case 0x09: BRANCH(a); s->r[rd] = link; break;
        case 0x0d: n64_rsp_break(n); break;
        case 0x20: case 0x21: s->r[rd] = a + b; break;
        case 0x22: case 0x23: s->r[rd] = a - b; break;
        case 0x24: s->r[rd] = a & b; break;
        case 0x25: s->r[rd] = a | b; break;
        case 0x26: s->r[rd] = a ^ b; break;
        case 0x27: s->r[rd] = ~(a | b); break;
        case 0x2a: s->r[rd] = (int32_t)a < (int32_t)b; break;
        case 0x2b: s->r[rd] = a < b; break;
        default: s->r[rd] = a >> (a & 31); break;                /* no such instruction: what the console does */
        }
        break;
    case 0x01:
        if ((rt & 0x0e) == 0) {                                  /* BLTZ, BGEZ, BLTZAL, BGEZAL */
            if ((a >> 31) != (rt & 1)) BRANCH(target);
            if (rt & 0x10) s->r[31] = link;
        }
        break;
    case 0x03: s->r[31] = link; BRANCH(op << 2); break;
    case 0x02: BRANCH(op << 2); break;
    case 0x04: if (a == b) BRANCH(target); break;
    case 0x05: if (a != b) BRANCH(target); break;
    case 0x06: if ((int32_t)a <= 0) BRANCH(target); break;
    case 0x07: if ((int32_t)a > 0) BRANCH(target); break;
    case 0x08: case 0x09: s->r[rt] = a + imm; break;
    case 0x0a: s->r[rt] = (int32_t)a < (int32_t)imm; break;
    case 0x0b: s->r[rt] = a < imm; break;
    case 0x0c: s->r[rt] = a & uimm; break;
    case 0x0d: s->r[rt] = a | uimm; break;
    case 0x0e: s->r[rt] = a ^ uimm; break;
    case 0x0f: s->r[rt] = uimm << 16; break;
    case 0x10:
        if (rs == 0) s->r[rt] = n64_rsp_cop0_read(n, rd & 15);
        else if (rs == 4) n64_rsp_cop0_write(n, rd & 15, b);
        break;
    case 0x12: cop2(s, op); break;
    case 0x20: s->r[rt] = (uint32_t)(int8_t)load8(n, a + imm); break;
    case 0x21: s->r[rt] = (uint32_t)(int16_t)load(n, a + imm, 2); break;
    case 0x23: case 0x27: s->r[rt] = load(n, a + imm, 4); break;
    case 0x24: s->r[rt] = load8(n, a + imm); break;
    case 0x25: s->r[rt] = load(n, a + imm, 2); break;
    case 0x28: store8(n, a + imm, b); break;
    case 0x29: store(n, a + imm, b, 2); break;
    case 0x2b: store(n, a + imm, b, 4); break;
    case 0x32: lwc2(n, op); break;
    case 0x3a: swc2(n, op); break;
    default: break;
    }
    s->r[0] = 0;
#undef BRANCH
}

void rsp_run(N64 *n, uint64_t until)
{
    while (!(n->sp_status & 1) && n->rsp.clock < until) {
        /* shortcut: every instruction takes one RCP cycle; pairing, load and
         * vector stalls come with the timing tests (docs/roadmap.md) */
        n->rsp.clock += 3;
        step(n);
    }
}
