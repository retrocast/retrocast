/* One floating-point operation in one of the console's rounding modes (FCR31's:
 * nearest, to zero, up, down) and the exceptions it raises: by the host's FPU, or
 * in software where a program cannot reach its modes and flags (WebAssembly).
 * vr4300_tests compares the two. */
#ifndef VR4300_FLOAT_H
#define VR4300_FLOAT_H

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

enum { FLOAT_V = 1, FLOAT_Z = 4, FLOAT_O = 8, FLOAT_U = 16, FLOAT_I = 32 };  /* as x86's MXCSR */
enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_SQRT, OP_NEG };

/* -- in software ------------------------------------------------------------- */

typedef unsigned __int128 soft_bits;

static inline int soft_length(soft_bits v)
{
    const uint64_t high = (uint64_t)(v >> 64);
    return high ? 128 - __builtin_clzll(high) : v ? 64 - __builtin_clzll((uint64_t)v) : 0;
}

/* v without its lowest bits, and a unit more by the mode; *exact: nothing was lost */
static inline uint64_t soft_shift(soft_bits v, int drop, bool more, bool negative, unsigned mode, bool *exact)
{
    if (drop <= 0) return *exact = !more, (uint64_t)(v << -drop);  /* `more` only comes with bits to drop */
    const soft_bits rest = drop > 127 ? v : v & (((soft_bits)1 << drop) - 1), half = drop > 127 ? 0 : (soft_bits)1 << (drop - 1);
    uint64_t kept = drop > 127 ? 0 : (uint64_t)(v >> drop);
    *exact = !rest && !more;
    if (*exact) return kept;
    if (mode == 0) kept += half && (rest > half || (rest == half && (more || (kept & 1))));
    else kept += mode == 2 ? !negative : mode == 3 ? negative : 0;
    return kept;
}

/* v * 2^e, and a little further from zero if `more`, as a number with `digits` bits (24 or 53) */
static inline int soft_pack(bool negative, soft_bits v, int e, bool more, int digits, unsigned mode, double *out)
{
    const int max = digits == 24 ? 127 : 1023, min = 1 - max, length = soft_length(v);
    bool exact;
    int drop = length - digits, flags = 0;
    uint64_t kept = soft_shift(v, drop, more, negative, mode, &exact);
    const int top = e + length - 1 + (int)(kept >> digits);      /* rounded up to the next power of two */
    if (top > max) {
        const bool infinite = mode == 0 || mode == (negative ? 3 : 2);
        const double r = infinite ? (double)INFINITY : digits == 24 ? (double)FLT_MAX : DBL_MAX;
        return *out = negative ? -r : r, FLOAT_O | FLOAT_I;
    }
    if (top < min) {                                             /* subnormal: fewer bits */
        drop = min - (digits - 1) - e;
        kept = soft_shift(v, drop, more, negative, mode, &exact);
        flags = exact ? 0 : FLOAT_U;
    }
    const double r = ldexp((double)kept, e + drop);              /* fits: no rounding */
    *out = negative ? -r : r;
    return flags | (exact ? 0 : FLOAT_I);
}

/* A finite number other than 0 as m * 2^e, m with 53 bits */
static inline uint64_t soft_unpack(double v, int *e)
{
    const uint64_t m = (uint64_t)ldexp(frexp(fabs(v), e), 53);
    *e -= 53;
    return m;
}

static inline int soft_op(unsigned mode, unsigned op, double a, double b, int digits, double *out)
{
    double r;                                                    /* right as it is with zeros and infinities */
    if (op == OP_SUB) b = -b, op = OP_ADD;
    switch (op) {
    case OP_ADD: r = a + b; break;
    case OP_MUL: r = a * b; break;
    case OP_DIV: r = a / b; break;
    case OP_SQRT: r = sqrt(a), b = 1; break;
    default: return *out = -a, 0;
    }
    *out = r;
    if (isnan(a) || isnan(b)) return 0;
    if (isnan(r)) return FLOAT_V;
    if (op == OP_ADD && r == 0) {
        if (signbit(a) != signbit(b)) *out = mode == 3 ? -0.0 : 0.0;
        return 0;
    }
    if (op == OP_ADD && (a == 0 || b == 0)) return 0;
    if (isinf(a) || isinf(b) || a == 0) return 0;
    if (b == 0) return op == OP_DIV ? FLOAT_Z : 0;

    int ea, eb;
    uint64_t x = soft_unpack(a, &ea), y = soft_unpack(b, &eb);
    bool negative = signbit(a) != signbit(b), more = false;
    soft_bits v;
    if (op == OP_ADD) {
        negative = signbit(a);
        const bool differ = signbit(a) != signbit(b);
        if (ea < eb || (ea == eb && x < y)) {
            const uint64_t t = x; x = y; y = t;
            const int k = ea; ea = eb; eb = k;
            negative = signbit(b);
        }
        const int apart = ea - eb < 70 ? ea - eb : 70;
        v = (soft_bits)x << apart;
        ea -= apart;
        if (apart == 70) v -= differ, more = true;               /* the other is less than a unit */
        else v = differ ? v - y : v + y;
    } else if (op == OP_MUL) {
        v = (soft_bits)x * y;
        ea += eb;
    } else if (op == OP_DIV) {
        const soft_bits n = (soft_bits)x << 66;
        v = n / y;
        more = v * y != n;
        ea -= eb + 66;
    } else {
        negative = false;
        const int up = ea & 1 ? 63 : 64;                         /* an even power of two */
        const soft_bits n = (soft_bits)x << up;
        uint64_t root = 0;
        for (uint64_t bit = 1ull << 58; bit; bit >>= 1) if ((soft_bits)(root | bit) * (root | bit) <= n) root |= bit;
        v = root;
        more = v * v != n;
        ea = (ea - up) / 2;
    }
    return soft_pack(negative, v, ea, more, digits, mode, out);
}

static inline int soft_op32(unsigned mode, unsigned op, float a, float b, float *out)
{
    /* nearly always: to the nearest, and the result a normal number. A double holds a product whole, a sum
     * if `lost` is 0, and what a quotient or a root times itself is away from the operand. */
    if (mode == 0 && op < OP_NEG) {
        const double x = a, y = b;
        double whole, of;
        float r;
        if (op == OP_DIV) r = a / b, whole = (double)r * y, of = x;
        else if (op == OP_SQRT) r = sqrtf(a), whole = (double)r * r, of = x;
        else if (op == OP_MUL) of = x * y, r = (float)of, whole = r;
        else {
            const double z = op == OP_SUB ? -y : y;
            of = x + z;
            const double back = of - x, lost = (x - (of - back)) + (z - back);
            r = lost == 0 ? (float)of : 0;
            whole = r;
        }
        if (fabsf(r) > FLT_MIN && fabsf(r) < FLT_MAX) return *out = r, whole == of ? 0 : FLOAT_I;
    }
    double r;
    const int flags = soft_op(mode, op, a, b, 24, &r);
    *out = (float)r;
    return flags;
}

static inline int soft_op64(unsigned mode, unsigned op, double a, double b, double *out) { return soft_op(mode, op, a, b, 53, out); }

static inline int soft_to32(unsigned mode, double a, float *out)
{
    const float near = (float)a;
    if (mode == 0 && fabsf(near) > FLT_MIN && fabsf(near) < FLT_MAX) return *out = near, near == a ? 0 : FLOAT_I;
    if (a == 0 || !isfinite(a)) return *out = near, 0;
    int e;
    const uint64_t m = soft_unpack(a, &e);
    double r;
    const int flags = soft_pack(signbit(a), m, e, false, 24, mode, &r);
    *out = (float)r;
    return flags;
}

static inline int soft_int_to64(unsigned mode, int64_t a, double *out)
{
    if (!a) return *out = 0, 0;
    return soft_pack(a < 0, a < 0 ? -(uint64_t)a : (uint64_t)a, 0, false, 53, mode, out);
}

static inline int soft_int_to32(unsigned mode, int64_t a, float *out)
{
    double r = 0;
    const int flags = a ? soft_pack(a < 0, a < 0 ? -(uint64_t)a : (uint64_t)a, 0, false, 24, mode, &r) : 0;
    *out = (float)r;
    return flags;
}

#ifndef __EMSCRIPTEN__
/* -- by the host ------------------------------------------------------------- */

/* Around one operation: the rounding mode set and the flags cleared, then the
 * flags read and the mode put back. x86-64 has both in one register; fenv.h's
 * functions are several times slower there. */
#ifdef __x86_64__
#include <xmmintrin.h>
static inline void host_begin(unsigned mode)
{
    static const unsigned round[4] = {0x0000, 0x6000, 0x4000, 0x2000};
    _mm_setcsr(0x1f80 | round[mode]);
}

static inline int host_end(void)
{
    unsigned f = _mm_getcsr();
    _mm_setcsr(0x1f80);
    return f & 0x3d;
}
#define EARLY(flags, r, min) false
#else
#include <fenv.h>
static inline void host_begin(unsigned mode)
{
    static const int round[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    fesetround(round[mode]);
    feclearexcept(FE_ALL_EXCEPT);
}

static inline int host_end(void)
{
    int f = fetestexcept(FE_DIVBYZERO | FE_INEXACT | FE_UNDERFLOW | FE_OVERFLOW | FE_INVALID);
    fesetround(FE_TONEAREST);
    return (f & FE_INVALID ? FLOAT_V : 0) | (f & FE_DIVBYZERO ? FLOAT_Z : 0) | (f & FE_OVERFLOW ? FLOAT_O : 0) |
           (f & FE_UNDERFLOW ? FLOAT_U : 0) | (f & FE_INEXACT ? FLOAT_I : 0);
}
/* Arm looks for a result too small before it is rounded, x86 and the console after: they
 * can differ where it became the smallest normal number, and the software tells. */
#define EARLY(flags, r, min) (((flags) & FLOAT_U) && fabs(r) == (min))
#endif

/* The volatile copies keep the compiler from moving the operation past the mode changes. */
#define HOST_OP(name, type, root, soft, min) \
static inline int name(unsigned mode, unsigned op, type a, type b, type *out) \
{ \
    host_begin(mode); \
    volatile type x = a, y = b, r; \
    switch (op) { \
    case OP_ADD: r = x + y; break; \
    case OP_SUB: r = x - y; break; \
    case OP_MUL: r = x * y; break; \
    case OP_DIV: r = x / y; break; \
    case OP_SQRT: r = root(x); break; \
    default: r = -x; break; \
    } \
    *out = r; \
    const int flags = host_end(); \
    return EARLY(flags, r, min) ? soft(mode, op, a, b, out) : flags; \
}
HOST_OP(host_op32, float, sqrtf, soft_op32, FLT_MIN)
HOST_OP(host_op64, double, sqrt, soft_op64, DBL_MIN)

#define HOST_CONVERT(name, from, to, soft, min) \
static inline int name(unsigned mode, from a, to *out) \
{ \
    host_begin(mode); \
    volatile from x = a; \
    volatile to r = (to)x; \
    *out = r; \
    const int flags = host_end(); \
    return EARLY(flags, r, min) ? soft(mode, a, out) : flags; \
}
HOST_CONVERT(host_to32, double, float, soft_to32, FLT_MIN)
HOST_CONVERT(host_int_to32, int64_t, float, soft_int_to32, FLT_MIN)
HOST_CONVERT(host_int_to64, int64_t, double, soft_int_to64, DBL_MIN)
#else
#define host_op32 soft_op32
#define host_op64 soft_op64
#define host_to32 soft_to32
#define host_int_to32 soft_int_to32
#define host_int_to64 soft_int_to64
#endif

#endif
