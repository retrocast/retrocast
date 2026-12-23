/* The RDP in software. The pixel pipeline (spans, interpolation, the texture
 * unit, LOD, combiner, blender, depth and coverage) is adapted from
 * ParaLLEl-RDP's shaders, which match angrylion's renderer:
 *
 * Copyright (c) 2020 Themaister
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Compiled with -fwrapv: the interpolators wrap at 32 bits. */
#include "rdp.h"

#include <stddef.h>
#include <string.h>

#include "n64.h"
#include "pool.h"

enum { FMT_RGBA, FMT_YUV, FMT_CI, FMT_IA, FMT_I };
enum { CYCLE_1, CYCLE_2, CYCLE_COPY, CYCLE_FILL };
enum { DPC_XBUS = 1, DPC_FREEZE = 2, DPC_FLUSH = 4, DPC_GCLK = 8, DPC_TMEM = 16, DPC_PIPE = 32,
       DPC_CMD = 64, DPC_READY = 128, DPC_END_VALID = 512, DPC_START_VALID = 1024 };

static int32_t rcp_base[65];            /* 1/w: 64 segments */
static uint8_t blend_divide[0x8000];    /* the blender's divider: divisor << 11 | dividend */

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t max(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t min(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t sext(uint32_t v, unsigned bits) { return (int32_t)(v << (32 - bits)) >> (32 - bits); }
static int msb(uint32_t v) { return v ? 31 - __builtin_clz(v) : -1; }

void rdp_init(void)
{
    for (int32_t i = 0; i <= 64; ++i) rcp_base[i] = ((2 << 20) / (64 + i) + 1) / 2;
    rcp_base[6] = 0x3a83;                                        /* the ROM's one entry off the formula */
    for (unsigned i = 0; i < 0x8000; ++i) {                      /* a non-restoring divider of 8 steps */
        unsigned d = i >> 11, n = i & 0x7ff, inverse = ~d & 15, rem = (inverse + (n >> 8) + 1) & 7, bit = 0, q = 0;
        for (int k = 7; k >= 0; --k) {
            unsigned t = (bit ? inverse + 1 : d) + (rem << 1) + (n >> k & 1);
            rem = t & 7;
            bit = t >> 4 & 1;
            q |= bit << k;
        }
        blend_divide[i] = (uint8_t)q;
    }
}

/* -- memory: RDRAM with its ninth bits (two per 16 bits, in n->hidden),
 * -- or its scaled copy (scaled.h) ---------------------------------------- */

static uint32_t ram8(const N64 *n, uint32_t a) { a &= 0xffffff; return a < N64_RDRAM ? n->rdram[a] : 0; }
static uint32_t ram16(const N64 *n, uint32_t a) { return ram8(n, a) << 8 | ram8(n, a + 1); }

static uint32_t get8(const rdp_plane *o, uint32_t a) { a &= o->mask; return a < o->size ? o->ram[a] : 0; }
static uint32_t get16(const rdp_plane *o, uint32_t a) { return get8(o, a) << 8 | get8(o, a + 1); }
static unsigned hidden16(const rdp_plane *o, uint32_t a) { a &= o->mask; return a < o->size ? o->hidden[a >> 1] : 0; }

static void put16(const rdp_plane *o, uint32_t a, uint32_t v, unsigned hidden)
{
    a &= o->mask & ~1u;
    if (a >= o->size) return;
    o->ram[a] = (uint8_t)(v >> 8);
    o->ram[a + 1] = (uint8_t)v;
    o->hidden[a >> 1] = (uint8_t)hidden;
}

/* What a value has grown by after so many of the 2^log2 steps in a pixel of the console's. */
static inline int32_t steps(int32_t slope, int32_t count, unsigned log2)
{
    return (count >> log2) * slope + (count & ((1 << log2) - 1)) * (slope >> log2);
}

/* -- the primitive and its spans ----------------------------------------- */

enum { S, T, Z, W };

typedef struct prim {
    int32_t xh, xm, xl, dxhdy, dxmdy, dxldy;    /* 16.15 */
    int32_t yh, ym, yl;                         /* 12.2 */
    bool flip, offset, rectangle;               /* offset: attributes latched on the last subline */
    uint32_t tile, max_level;
    int32_t c[4], cdx[4], cde[4], cdy[4];       /* RGBA, 16.16 */
    int32_t t[4], tdx[4], tde[4], tdy[4];       /* S, T, Z, W */
    int32_t dz, dz_log;
} prim;

typedef struct span {
    int32_t c[4], t[4];
    int32_t left[4], right[4];                  /* per subline, in eighths of a pixel */
    int32_t base_x, start, end, lod_length;
    int32_t full, full_end;                     /* the pixels wholly inside */
    bool valid;
} span;

/* The modes decoded once per primitive. */
typedef struct modes {
    int cycle;
    bool perspective, detail, sharpen, tex_lod, tlut, tlut_ia, quad, mid, bilerp[2], convert_one;
    bool force_blend, alpha_cvg, cvg_alpha, color_on_cvg, image_read, z_update, z_compare, aa, alpha_test, alpha_dither;
    int rgb_dither, a_dither, cvg_dest, z_mode;
    uint8_t blend[2][4];                        /* 1a, 1b, 2a, 2b of each cycle */
    uint8_t rgb[2][4], alpha[2][4];             /* the combiner's selectors: a, b, c, d */
    uint8_t pick[2][4][4];                      /* and for each channel their places in `inputs` */
    bool shade;                                 /* the shade is read */
    bool texel0, texel1, later0, later1, lod, noise;    /* later: the next pixel's */
} modes;

static void attribute(int32_t out[4], const int32_t v[4], const int32_t dx[4], const int32_t de[4], const int32_t dy[4],
                      int32_t lines, int32_t xfrac, bool offset, unsigned log2)
{
    for (int i = 0; i < 4; ++i) {
        int32_t diff = 0;
        if (offset) {
            int32_t e = de[i] & ~0x1ff, y = dy[i] & ~0x1ff;
            diff = e - (e >> 2) - y + (y >> 2);
        }
        out[i] = (((v[i] + steps(de[i], lines, log2)) & ~0x1ff) + diff - steps((dx[i] >> 8) & ~1, xfrac, log2)) & ~0x3ff;
    }
}

/* Line y of a picture 2^log2 times the console's */
static void span_setup(const rdp *r, const prim *p, const modes *m, int32_t y, unsigned log2, span *s)
{
    const int32_t top = (p->yh & ~3) << log2;
    int32_t lines = y - (top >> 2), xh = (p->xh << log2) + lines * (p->dxhdy << 2);
    if (p->offset) xh += (3 << log2) * p->dxhdy;
    int32_t xfrac = m->cycle == CYCLE_COPY ? 0 : xh >> 7 & 0xff;
    s->base_x = xh >> 15;
    attribute(s->c, p->c, p->cdx, p->cde, p->cdy, lines, xfrac, p->offset, log2);
    attribute(s->t, p->t, p->tdx, p->tde, p->tdy, lines, xfrac, p->offset, log2);

    int32_t lo = r->sxlo << (1 + log2), hi = r->sxhi << (1 + log2);
    int32_t ylo = max(p->yh, r->sylo) << log2, yhi = min(p->yl, r->syhi) << log2;
    bool over = true, under = true, any = false;
    s->start = 0xffff;
    s->end = 0;
    int32_t most_left = 0, least_right = 0xffff;
    for (int i = 0; i < 4; ++i) {
        int32_t sub = y * 4 + i;
        int32_t h = (p->xh << log2) + (sub - top) * p->dxhdy;
        int32_t l = sub < p->ym << log2 ? (p->xm << log2) + (sub - top) * p->dxmdy : (p->xl << log2) + (sub - (p->ym << log2)) * p->dxldy;
        h = sext((uint32_t)h, 27 + log2);
        l = sext((uint32_t)l, 27 + log2);
        h = h >> 12 | ((h & 0xfff) != 0);
        l = l >> 12 | ((l & 0xfff) != 0);
        int32_t left = p->flip ? h : l, right = p->flip ? l : h;
        bool invalid = left >> 1 > right >> 1 || sub < ylo || sub >= yhi;
        over &= min(left, right) >= hi;
        under &= max(left, right) < lo;
        s->left[i] = invalid ? 0xffff : min(max(left, lo), hi);
        s->right[i] = invalid ? 0 : min(max(right, lo), hi);
        s->start = min(s->start, s->left[i]);
        s->end = max(s->end, s->right[i]);
        most_left = max(most_left, s->left[i]);
        least_right = min(least_right, s->right[i]);
        any |= !invalid;
    }
    s->full = (most_left + 7) >> 3;
    s->full_end = least_right >> 3;
    s->start >>= 3;
    s->end >>= 3;
    s->valid = any && !over && !under && !(r->interlace && (y >> log2 & 1) != r->keep_odd);
    s->lod_length = p->flip ? s->end - s->base_x : s->base_x - s->start;
}

/* Eight samples a pixel, two on each subline; bit 0 is the first in scan order. */
static unsigned coverage_mask(const span *s, int32_t x)
{
    static const uint8_t at[8] = {0, 4, 2, 6, 0, 4, 2, 6};
    if (x >= s->full && x < s->full_end) return 0xff;
    unsigned mask = 0;
    for (int i = 0; i < 8; ++i) {
        int32_t sx = x * 8 + at[i];
        mask |= (unsigned)(sx >= s->left[i >> 1] && sx < s->right[i >> 1]) << i;
    }
    return mask;
}

static int32_t clamp9(int32_t v) { return clamp(sext((uint32_t)(v - 0x80), 9) + 0x80, 0, 0xff); }

/* -- perspective and LOD -------------------------------------------------- */

/* s and t of the span at a point: 17 bits, still to be clamped to 16. */
static void divide_st(const modes *m, int32_t s, int32_t t, int32_t w, int32_t st[2], bool *overflow)
{
    st[0] = s >> 16;
    st[1] = t >> 16;
    if (!m->perspective) return;
    w >>= 16;
    bool carry = w <= 0;
    w &= 0x7fff;
    int shift = min(14 - msb((uint32_t)w), 14);
    int32_t norm = (w << shift) & 0x3fff, i = norm >> 8;
    int32_t rcp = ((rcp_base[i + 1] - rcp_base[i]) * (norm & 0xff) >> 8) + rcp_base[i];
    int32_t mask = 0x3fffffff & -((1 << 29) >> shift);
    for (int k = 0; k < 2; ++k) {
        int32_t prod = st[k] * rcp, out = prod & mask;
        int32_t v = shift == 14 ? prod << 1 : prod >> (13 - shift);
        /* the sign is tested after the shift, as the reference does */
        int32_t sign = shift == 14 ? prod : v;
        if (out != mask && out != 0) {
            v = sign & 1 << 29 ? -0x8000 : 0x7fff;
            *overflow = true;
        }
        if (carry) {
            v = 0x7fff;
            *overflow = true;
        }
        st[k] = clamp(v, -0x10000, 0xffff);
    }
}

static int32_t select_lod(const rdp *r, const prim *p, const modes *m, const int32_t st[2], const int32_t dx[2], const int32_t dy[2],
                          bool overflow, uint32_t *tile0, uint32_t *tile1)
{
    bool magnify = false, distant = false;
    uint32_t offset = 0;
    int32_t frac = 0xff;
    if (overflow) {
        distant = true;
    } else {
        int32_t d = 0;
        for (int k = 0; k < 2; ++k) {
            int32_t a = dx[k] - st[k], b = dy[k] - st[k];
            d = max(d, max(a ^ a >> 31, b ^ b >> 31));
        }
        if (d >= 0x4000) {
            distant = true;
            offset = p->max_level;
        } else if (d < 32) {
            distant = p->max_level == 0;
            magnify = true;
            if (!m->sharpen && !m->detail) frac = distant ? 0xff : 0;
            else frac = (max(r->prim_min_lod, d) << 3) + (m->sharpen ? -0x100 : 0);
        } else {
            int level = max(msb((uint32_t)d >> 5), 0);
            distant = (uint32_t)level >= p->max_level;
            if (!distant || m->sharpen || m->detail) {
                frac = (d << 3 >> level) & 0xff;
                offset = (uint32_t)level;
            }
        }
    }
    if (m->tex_lod) {
        if (distant) offset = p->max_level;
        if (!m->detail) {
            *tile0 = (*tile0 + offset) & 7;
            *tile1 = distant || (!m->sharpen && magnify) ? *tile0 : (*tile0 + 1) & 7;
        } else {
            *tile1 = (*tile0 + offset + (distant || magnify ? 1 : 2)) & 7;
            *tile0 = (*tile0 + offset + (magnify ? 0 : 1)) & 7;
        }
    }
    return frac;
}

/* In two cycles the LOD comes from the pixels beside and below this one. */
static int32_t lod_two_cycles(const rdp *r, const prim *p, const modes *m, const int32_t a[4], const int32_t step[4],
                              const int32_t st[2], bool overflow, uint32_t *tile0, uint32_t *tile1)
{
    int32_t dx[2], dy[2], below[4];
    for (int i = 0; i < 4; ++i) below[i] = a[i] + (p->tdy[i] & ~0x7fff);
    divide_st(m, a[S] + step[S], a[T] + step[T], a[W] + step[W], dx, &overflow);
    divide_st(m, below[S], below[T], below[W], dy, &overflow);
    return select_lod(r, p, m, st, dx, dy, overflow, tile0, tile1);
}

/* -- the texture unit ------------------------------------------------------ */

static uint32_t tmem16(const rdp *r, uint32_t a) { return (uint32_t)r->tmem[a & 0xffe] << 8 | r->tmem[a | 1]; }

/* A texel in 16-bit lanes: red the lowest, then green, blue and alpha. */
static uint64_t grey(uint32_t v, uint32_t alpha) { return v * 0x100010001ull | (uint64_t)alpha << 48; }
static uint64_t ia16(uint32_t v) { return grey(v >> 8, v & 0xff); }
static uint64_t pairs(uint32_t v) { return (v >> 8) * 0x100000001ull | (v & 0xff) * 0x1000000010000ull; }

static uint64_t rgba16(uint32_t v)
{
    uint64_t c = (v >> 11 & 31) | (v >> 6 & 31) << 16 | (uint64_t)(v >> 1 & 31) << 32;
    return (c * 33 >> 2 & 0xff00ff00ffull) | (v & 1 ? 0xffull << 48 : 0);
}

static void unpack(uint64_t v, int32_t out[4])
{
    for (int i = 0; i < 4; ++i) out[i] = (int32_t)(v >> (16 * i) & 0xffff);
}

/* One texel, not YUV; odd lines have the halves of each 8 bytes swapped. */
static inline uint64_t texel(const rdp *r, const rdp_tile *t, uint32_t s, uint32_t line)
{
    uint32_t a = t->addr + t->line * line, swap = (line & 1) << 2, v;
    switch (t->size) {
    case 0:
        v = r->tmem[((a + (s >> 1)) & 0xfff) ^ swap] >> (~s & 1) * 4 & 15;
        if (t->fmt == FMT_IA) {
            uint32_t i = v & 14;
            return grey(i << 4 | i << 1 | i >> 2, v & 1 ? 0xff : 0);
        }
        v |= t->fmt == FMT_CI ? t->palette << 4 : v << 4;
        return grey(v, v);
    case 1:
        v = r->tmem[((a + s) & 0xfff) ^ swap];
        return t->fmt == FMT_IA ? grey((v >> 4) * 0x11, (v & 15) * 0x11) : grey(v, v);
    case 3:
        if (t->fmt == FMT_RGBA) {                                /* 32 bits: RG in the low half, BA in the high */
            a = ((a + s * 2) & 0x7ff) ^ swap;
            uint32_t rg = tmem16(r, a), ba = tmem16(r, a | 0x800);
            return rg >> 8 | (rg & 0xff) << 16 | (uint64_t)(ba >> 8) << 32 | (uint64_t)(ba & 0xff) << 48;
        }
        return pairs(tmem16(r, ((a + s * 2) & 0xfff) ^ swap));
    default:
        v = tmem16(r, ((a + s * 2) & 0xfff) ^ swap);
        return t->fmt == FMT_RGBA ? rgba16(v) : t->fmt == FMT_IA ? ia16(v) : pairs(v);
    }
}

/* YUV: chroma in the low half, luma in the high. */
static void texel_yuv(const rdp *r, const rdp_tile *t, uint32_t s, uint32_t line, int32_t out[4])
{
    uint32_t a = t->addr + t->line * line, swap = (line & 1) << 2;
    uint32_t c = tmem16(r, ((a + (s & ~1u)) & 0x7ff) ^ swap);
    out[0] = (int32_t)(c >> 8) - 0x80;
    out[1] = (int32_t)(c & 0xff) - 0x80;
    out[2] = out[3] = r->tmem[(((a + s) & 0x7ff) ^ swap) | 0x800];
}

/* A texel through the TLUT, which holds each colour four times: a bank for
 * each texel of the quad. */
static inline uint64_t texel_tlut(const rdp *r, const rdp_tile *t, uint32_t s, uint32_t line, unsigned bank, bool ia)
{
    uint32_t a = t->addr + t->line * line, swap = (line & 1) << 2, v;
    if (t->size == 0) v = (r->tmem[((a + (s >> 1)) & 0x7ff) ^ swap] >> (~s & 1) * 4 & 15) | t->palette << 4;
    else if (t->size == 1) v = r->tmem[((a + s) & 0x7ff) ^ swap];
    else v = r->tmem[((a + s * 2) & 0x7ff & ~1u) ^ swap];
    v = tmem16(r, 0x800 + v * 8 + bank * 2);
    return ia ? ia16(v) : rgba16(v);
}

static int32_t shift_coord(int32_t v, uint32_t shift)
{
    v = clamp(v, -0x8000, 0x7fff);
    return shift < 11 ? v >> shift : (int32_t)((uint32_t)v << (32 - shift)) >> 16;
}

static int32_t tile_coord(bool clamped, int32_t v, int32_t lo, int32_t hi, uint32_t shift)
{
    v = shift_coord(v, shift);
    if (!clamped) return v - (lo << 3);
    return v >> 3 >= hi ? (((hi >> 2) - (lo >> 2)) & 0x3ff) << 5 : max(v - (lo << 3), 0);
}

static int32_t wrap(int32_t v, uint32_t bits, bool mirror)
{
    if (!bits) return v;
    int32_t size = 1 << bits;
    if (mirror) v ^= max((v & size) - 1, 0);
    return v & (size - 1);
}

/* YUV to RGB, or whatever else the K factors make of it. */
static void convert(const rdp *r, const int32_t in[4], int32_t out[4])
{
    int32_t u = sext((uint32_t)in[0], 9), v = sext((uint32_t)in[1], 9), y = sext((uint32_t)in[2], 9);
    out[0] = y + ((r->convert[0] * v + 0x80) >> 8);
    out[1] = y + ((r->convert[1] * u + r->convert[2] * v + 0x80) >> 8);
    out[2] = y + ((r->convert[3] * u + 0x80) >> 8);
    out[3] = y;
}

/* A filtered texel. The filter takes three of the quad's four: the corner
 * nearest and its two neighbours, or all four at its exact centre. */
static void sample(const rdp *r, const modes *m, const rdp_tile *t, const int32_t st[2], bool bilerp, bool convert_one,
                   const int32_t prev[4], int32_t out[4])
{
    int32_t s = tile_coord(t->clamp_s, st[0], t->slo, t->shi, t->shift_s);
    int32_t v = tile_coord(t->clamp_t, st[1], t->tlo, t->thi, t->shift_t);
    bool yuv = t->fmt == FMT_YUV && !m->tlut;
    int32_t fs = m->quad || m->tlut ? s & 31 : 0, ft = m->quad || m->tlut ? v & 31 : 0;
    s >>= 5;
    v >>= 5;
    int32_t s0 = wrap(s, t->mask_s, t->mirror_s), s1 = wrap(s + 1, t->mask_s, t->mirror_s);
    int32_t t0 = wrap(v, t->mask_t, t->mirror_t), t1 = wrap(v + 1, t->mask_t, t->mirror_t);
    t1 = (t0 & 0xff) + max(t1 - t0, -255);
    t0 &= 0xff;

    bool mid = m->mid && bilerp && fs == 16 && ft == 16;
    bool upper = fs + ft >= 32, take_upper = upper && !mid;
    if (m->quad && bilerp && !mid && !yuv && !convert_one) {     /* most pixels: three texels, by weight */
        uint32_t sb = (uint32_t)(upper ? s1 : s0), tb = (uint32_t)(upper ? t1 : t0);
        uint64_t base, a, b;
        if (m->tlut) {
            unsigned flip = upper ? 3 : 0;
            base = texel_tlut(r, t, sb, tb, 0, m->tlut_ia);      /* 3 ^ flip, or flip */
            a = texel_tlut(r, t, (uint32_t)s1, (uint32_t)t0, 1 ^ flip, m->tlut_ia);
            b = texel_tlut(r, t, (uint32_t)s0, (uint32_t)t1, 2 ^ flip, m->tlut_ia);
        } else {
            base = texel(r, t, sb, tb);
            a = texel(r, t, (uint32_t)s1, (uint32_t)t0);
            b = texel(r, t, (uint32_t)s0, (uint32_t)t1);
        }
        uint32_t wa = (uint32_t)(upper ? 32 - ft : fs), wb = (uint32_t)(upper ? 32 - fs : ft);
        unpack((base * (32 - wa - wb) + a * wa + b * wb + 0x10001000100010ull) >> 5 & 0xff00ff00ff00ffull, out);
        return;
    }
    int32_t q[4][4];                                             /* the base, s+1, t+1, both */
    bool quad = m->quad || (m->tlut && bilerp);
    if (m->tlut) {
        /* without the quad all four are one texel, from the TLUT's four banks */
        int32_t su = m->quad ? s1 : s0, tu = m->quad ? t1 : t0;
        unsigned flip = upper ? 3 : 0;
        if (take_upper) unpack(texel_tlut(r, t, (uint32_t)su, (uint32_t)tu, 3 ^ flip, m->tlut_ia), q[0]);
        else unpack(texel_tlut(r, t, (uint32_t)s0, (uint32_t)t0, flip, m->tlut_ia), q[0]);
        if (bilerp) {
            unpack(texel_tlut(r, t, (uint32_t)su, (uint32_t)t0, 1 ^ flip, m->tlut_ia), q[1]);
            unpack(texel_tlut(r, t, (uint32_t)s0, (uint32_t)tu, 2 ^ flip, m->tlut_ia), q[2]);
        } else {
            memcpy(q[1], q[0], sizeof q[0]);
            memcpy(q[2], q[0], sizeof q[0]);
        }
        if (mid) unpack(texel_tlut(r, t, (uint32_t)su, (uint32_t)tu, 3 ^ flip, m->tlut_ia), q[3]);
    } else if (yuv) {
        /* chroma has half the resolution: its own fraction and neighbours */
        int32_t next = s1 + (s1 - s0);
        texel_yuv(r, t, (uint32_t)s0, (uint32_t)t0, q[0]);
        if (quad) {
            int32_t c[4];
            texel_yuv(r, t, (uint32_t)s1, (uint32_t)t0, q[1]);
            texel_yuv(r, t, (uint32_t)next, (uint32_t)t0, c);
            q[1][0] = c[0]; q[1][1] = c[1];
            texel_yuv(r, t, (uint32_t)s0, (uint32_t)t1, q[2]);
            texel_yuv(r, t, (uint32_t)s1, (uint32_t)t1, q[3]);
            texel_yuv(r, t, (uint32_t)next, (uint32_t)t1, c);
            q[3][0] = c[0]; q[3][1] = c[1];
        }
    } else {
        unpack(texel(r, t, (uint32_t)(take_upper ? s1 : s0), (uint32_t)(take_upper ? t1 : t0)), q[0]);
        if (quad) {
            unpack(texel(r, t, (uint32_t)s1, (uint32_t)t0), q[1]);
            unpack(texel(r, t, (uint32_t)s0, (uint32_t)t1), q[2]);
            if (mid) unpack(texel(r, t, (uint32_t)s1, (uint32_t)t1), q[3]);
        }
    }

    int32_t p[3] = {0};
    if (convert_one) for (int i = 0; i < 3; ++i) p[i] = sext((uint32_t)prev[i], 9);
    if (convert_one && !m->quad) {
        out[0] = out[1] = out[2] = out[3] = p[2];
        return;
    }
    int32_t chroma = (s0 & 1) << 4 | fs >> 1;
    for (int i = 0; i < 4; ++i) {
        bool chan_yuv = yuv && i < 2;
        int32_t f = chan_yuv ? chroma : fs;
        bool centre = chan_yuv ? m->mid && (convert_one || bilerp) && f == 16 && ft == 16 : mid;
        bool up = f + ft >= 32 && !centre;
        int32_t base = yuv && up && quad ? q[3][i] : q[0][i];
        if (convert_one) {
            int32_t fa = up ? p[1] : p[0], fb = up ? p[0] : p[1];
            int32_t v1 = centre ? fa * (q[2][i] - q[3][i]) + fb * (q[1][i] - q[3][i]) + ((q[0][i] - q[3][i]) << 6)
                                : fa * (q[1][i] - base) + fb * (q[2][i] - base);
            out[i] = ((v1 + 0x80) >> 8) + p[2];
        } else if (centre && quad) {
            out[i] = (q[0][i] + q[1][i] + q[2][i] + q[3][i] + 2) >> 2;
        } else if (bilerp && quad) {
            int32_t a = up ? 32 - ft : f, c = up ? 32 - f : ft;
            out[i] = (((q[1][i] - base) * a + (q[2][i] - base) * c + 0x10) >> 5) + base;
        } else {
            out[i] = base;
        }
    }
    if (!bilerp && !convert_one) {
        int32_t in[4];
        memcpy(in, out, sizeof in);
        convert(r, in, out);
    }
}

/* Copy mode: four 16-bit texels a cycle, unfiltered. */
static uint32_t sample_copy(const rdp *r, const modes *m, const rdp_tile *t, const int32_t st[2], int32_t offset)
{
    if (r->color_size == 0) return 0;
    bool bytes = r->color_size == 1;
    int32_t k = bytes ? offset >> 1 : offset;
    int32_t s = (shift_coord(st[0], t->shift_s) - (t->slo << 3)) >> 5;
    int32_t line = wrap((shift_coord(st[1], t->shift_t) - (t->tlo << 3)) >> 5, t->mask_t, t->mirror_t);
    uint32_t base = (t->addr + t->line * (uint32_t)line) * 2, swap = ((uint32_t)line & 1) * 8, v;
    uint32_t shift = t->size < 2 ? t->size : 2, wrap_at = t->size == 3 || m->tlut ? 0x7ff : 0xfff;
    if (k < 2 && t->size != 2 && !m->tlut) {                     /* the first two hold two decoded texels each */
        v = 0;
        for (int32_t i = 0; i < 2; ++i) {
            uint32_t u = (uint32_t)wrap(s + 2 * k + i, t->mask_s, t->mirror_s);
            int32_t c[4];
            if (t->fmt == FMT_YUV) texel_yuv(r, t, u, (uint32_t)line, c);
            else unpack(texel(r, t, u, (uint32_t)line), c);
            v = v << 8 | (uint32_t)(c[0] & 0xff);
        }
    } else {
        uint32_t nibble = (base + ((uint32_t)wrap(s + k, t->mask_s, t->mirror_s) << shift)) & 0x1fff;
        nibble ^= swap;
        v = tmem16(r, nibble >> 1 & wrap_at & ~1u);
        if (m->tlut) {
            if (t->size == 0) v = (v >> (12 - 4 * (nibble & 3)) & 15) | t->palette << 4;
            else v = v >> (8 - 4 * (nibble & 2)) & 0xff;
            v = tmem16(r, 0x800 | (v * 8 + (uint32_t)(k & 3) * 2));
        }
    }
    return bytes ? v >> (offset & 1 ? 0 : 8) & 0xff : v;
}

/* -- the colour combiner: (a - b) * c + d ---------------------------------- */

typedef union inputs {
    struct {
        int32_t combined[4], texel0[4], texel1[4], shade[4], lod_frac, noise;
        int32_t prim[4], env[4], key_center[3], key_scale[3], prim_lod_frac, k4, k5, zero, one;
    };
    int32_t at[37];
} inputs;
#define AT(field) (offsetof(inputs, field) / sizeof(int32_t))

static int32_t channel(uint32_t rgba, int i) { return (int32_t)(rgba >> (24 - 8 * i) & 0xff); }
static int32_t special9(int32_t v) { return sext((uint32_t)(v - 0x80), 9) + 0x80; }

/* Where selector x takes input k (a, b, c, d) of channel i from. */
static uint8_t picked(unsigned x, int k, int i)
{
    static const uint8_t vectors[6] = {AT(combined), AT(texel0), AT(texel1), AT(prim), AT(shade), AT(env)};
    static const uint8_t more[8] = {AT(texel0) + 3, AT(texel1) + 3, AT(prim) + 3, AT(shade) + 3, AT(env) + 3,
                                    AT(lod_frac), AT(prim_lod_frac), AT(k5)};
    if (x == 0 && k == 2 && i == 3) return AT(lod_frac);
    if (x < 6) return (uint8_t)(vectors[x] + i);
    if (x == 6) return k == 1 && i < 3 ? (uint8_t)(AT(key_center) + i) : k != 2 ? AT(one)
                     : i == 3 ? AT(prim_lod_frac) : (uint8_t)(AT(key_scale) + i);
    if (x == 7) return i == 3 || k == 3 ? AT(zero) : k == 0 ? AT(noise) : k == 1 ? AT(k4) : AT(combined) + 3;
    return k == 2 && x < 16 ? more[x - 8] : AT(zero);
}

static void constants(const rdp *r, inputs *in)
{
    memset(in, 0, sizeof *in);
    for (int i = 0; i < 4; ++i) {
        in->prim[i] = channel(r->prim, i);
        in->env[i] = channel(r->env, i);
    }
    memcpy(in->key_center, r->key_center, sizeof in->key_center);
    memcpy(in->key_scale, r->key_scale, sizeof in->key_scale);
    in->prim_lod_frac = r->prim_lod_frac;
    in->k4 = r->convert[4];
    in->k5 = r->convert[5];
    in->one = 0x100;
}

static int32_t combine(const uint8_t pick[4], const inputs *in)
{
    return (((special9(in->at[pick[0]]) - special9(in->at[pick[1]])) * sext((uint32_t)in->at[pick[2]], 9) + 0x80) >> 8)
           + special9(in->at[pick[3]]);
}

/* -- noise and dither ------------------------------------------------------- */

/* The console's noise comes from a free-running generator no reference
 * reproduces; this one depends only on the pixel and the primitive. */
static uint32_t noise(uint32_t x, uint32_t y, uint32_t p)
{
    for (int i = 0; i < 3; ++i) {
        uint32_t a = (x >> 8 ^ y) * 1103515245u, b = (y >> 8 ^ p) * 1103515245u, c = (p >> 8 ^ x) * 1103515245u;
        x = a; y = b; p = c;
    }
    return x >> 16;
}

static const uint8_t dither_matrix[2][16] = {
    {0, 6, 1, 7, 4, 2, 5, 3, 3, 5, 2, 4, 7, 1, 6, 0},            /* the "magic square" */
    {0, 4, 1, 5, 4, 0, 5, 1, 3, 7, 2, 6, 7, 3, 6, 2},            /* Bayer */
};

/* -- depth ------------------------------------------------------------------- */

/* 18 bits of depth stored in 14: a 3-bit exponent, more precise near 1. */
static int32_t z_decompress(uint32_t v)
{
    int32_t e = (int32_t)(v >> 11);
    return ((int32_t)(v & 0x7ff) << max(6 - e, 0)) + 0x40000 - (0x40000 >> e);
}

static uint32_t z_compress(int32_t z)
{
    int32_t e = clamp(17 - msb((uint32_t)max(0x3ffff - z, 1)), 0, 7);
    return (uint32_t)(e << 11 | (z >> max(6 - e, 0) & 0x7ff));
}

typedef struct depth_result { bool pass, blend, wrap; } depth_result;

/* How far the blender shifts its two alphas, from the slopes of the pixel and of memory. */
static void depth_shifts(const prim *p, uint32_t mem, int32_t shift[2])
{
    int32_t mem_dz_log = (int32_t)(mem & 15);
    shift[0] = clamp(p->dz_log - mem_dz_log, 0, 4);
    shift[1] = clamp(mem_dz_log - p->dz_log, 0, 4);
}

static depth_result depth_test(const prim *p, const modes *m, int32_t z, uint32_t mem, int32_t *cvg, int32_t mem_cvg)
{
    depth_result d;
    d.wrap = *cvg + mem_cvg >= 8;
    if (!m->z_compare) {
        d.pass = true;
        d.blend = m->force_blend || (!d.wrap && m->aa);
        return d;
    }
    int32_t mem_z = z_decompress(mem >> 4), mem_dz_log = (int32_t)(mem & 15), mem_dz = 1 << mem_dz_log;
    int32_t precision = (int32_t)(mem >> 15);
    bool coplanar = false;
    if (precision < 3) {
        if (mem_dz != 0x8000) {
            mem_dz = max(mem_dz << 1, 16 >> precision);
        } else {
            coplanar = true;
            mem_dz = 0xffff;
        }
    }
    int32_t dz = 1 << max(msb((uint32_t)(p->dz | mem_dz)), 0);
    bool farther = coplanar || z + (dz << 3) >= mem_z, nearer = coplanar || z - (dz << 3) <= mem_z;
    bool front = z < mem_z, far_plane = mem_z == 0x3ffff;
    d.blend = m->force_blend || (!d.wrap && m->aa && farther);
    d.pass = far_plane || (d.wrap ? front : nearer);
    switch (m->z_mode) {
    case 1:                                                      /* interpenetrating: coverage from the distance */
        if (front && farther && d.wrap) {
            int log = max(msb((uint32_t)dz & 0xffff), 0);
            *cvg = min((((mem_z >> log) - (z >> log)) & 15) * *cvg >> 3, 8);
            d.pass = true;
        }
        break;
    case 2: d.pass = front || far_plane; break;                  /* transparent */
    case 3: d.pass = farther && nearer && !far_plane; break;     /* decal */
    }
    return d;
}

/* -- the blender ------------------------------------------------------------- */

/* What the pixels of a primitive share, and what one leaves for the next. */
typedef struct brush {
    inputs in, later;                           /* later: the next pixel's, as far as this one needs them */
    int32_t fog[4], blend[4];
    uint32_t color;                             /* the framebuffer's colour and depth shifts at the last pixel */
    int32_t shift[2];
    uint32_t seed;                              /* the noise's: the primitive's number */
    int32_t x, st[2], lod_frac;                 /* the texture unit's work already done for pixel x */
    uint32_t tile0, tile1;
    bool overflow, sampled0, sampled1;          /* and whether later's texels are that pixel's */
    int32_t group;                              /* the last 8 pixels written to, and how many such groups */
    uint16_t written;
} brush;

static void blender(const brush *b, const modes *m, int cycle, bool final, const depth_result *d, const int32_t shift[2],
                    int32_t pixel[4], const int32_t mem[4], int32_t shade_alpha)
{
    const uint8_t *sel = m->blend[cycle];
    const int32_t *source[4] = {pixel, mem, b->blend, b->fog};
    const int32_t *c0 = source[sel[0]], *c1 = source[sel[2]];
    if (final) {
        const int32_t *only = NULL;
        if (m->color_on_cvg && !d->wrap) only = c1;
        else if (!d->blend || (sel[1] == 0 && sel[3] == 0 && pixel[3] == 0xff)) only = c0;
        if (only) {
            for (int i = 0; i < 3; ++i) pixel[i] = only[i];
            return;
        }
    }
    int32_t a0 = sel[1] == 0 ? pixel[3] : sel[1] == 1 ? b->fog[3] : sel[1] == 2 ? shade_alpha : 0;
    int32_t a1 = sel[3] == 0 ? ~a0 & 0xff : sel[3] == 1 ? mem[3] : sel[3] == 2 ? 0xff : 0;
    a0 >>= 3;
    a1 >>= 3;
    if (sel[3] == 1) {
        a0 = a0 >> shift[0] & 0x3c;
        a1 = a1 >> shift[1] | 3;
    }
    int32_t divisor = (a0 >> 2) + (a1 >> 2) + 1;
    for (int i = 0; i < 3; ++i) {
        int32_t v = c0[i] * a0 + c1[i] * (a1 + 1);
        pixel[i] = !final || m->force_blend ? v >> 5 & 0xff : blend_divide[divisor << 11 | (v >> 2 & 0x7ff)];
    }
}

/* -- the framebuffer ---------------------------------------------------------- */

static uint32_t color_address(const rdp *r, int32_t x, int32_t y, unsigned log2)
{
    uint32_t i = (r->color_width << log2) * (uint32_t)y + (uint32_t)x, a = r->color_addr;
    return r->color_size == 3 ? ((a & ~3u) << 2 * log2) + i * 4 : r->color_size == 2 ? ((a & ~1u) << 2 * log2) + i * 2 : (a << 2 * log2) + i;
}

/* A pixel of the colour image: red the lowest byte, then green, blue and
 * alpha, whose top three bits are the coverage. */
static uint32_t load_color(const rdp_plane *o, const rdp *r, uint32_t a, bool image_read)
{
    uint32_t c = 0, alpha = 0xe0;
    if (r->color_size == 1) {
        c = get8(o, a) * 0x10101;
    } else if (r->color_size == 2) {
        uint32_t v = get16(o, a);
        if (r->color_fmt) {
            c = (v >> 8) * 0x10101;
            alpha = v & 0xe0;
        } else {
            c = (v >> 8 & 0xf8) | (v << 5 & 0xf800) | (v << 18 & 0xf80000);
            alpha = (v & 1) << 7 | hidden16(o, a) << 5;
        }
    } else if (r->color_size == 3) {
        c = get8(o, a) | get8(o, a + 1) << 8 | get8(o, a + 2) << 16;
        alpha = get8(o, a + 3) & 0xe0;
    }
    return c | (image_read ? alpha : 0xe0) << 24;
}

static void bytes(uint32_t v, int32_t out[4]) { for (int i = 0; i < 4; ++i) out[i] = (int32_t)(v >> (8 * i) & 0xff); }

static void store_color(const rdp_plane *o, const rdp *r, uint32_t a, const int32_t c[3], int32_t alpha)
{
    if (r->color_size < 2) {
        uint32_t v = r->color_size == 0 ? 0 : (uint32_t)c[0];    /* 4 bits: only zeros */
        a &= o->mask;
        if (a >= o->size) return;
        o->ram[a] = (uint8_t)v;
        if ((a & 1) && r->color_size) o->hidden[a >> 1] = (uint8_t)((v & 1) * 3);
    } else if (r->color_size == 2) {
        if (r->color_fmt) {
            put16(o, a, (uint32_t)(c[0] << 8 | alpha), (alpha & 1) * 3);
        } else {
            put16(o, a, (uint32_t)((c[0] & 0xf8) << 8 | (c[1] & 0xf8) << 3 | (c[2] & 0xf8) >> 2 | alpha >> 7), alpha >> 5 & 3);
        }
    } else {
        put16(o, a, (uint32_t)(c[0] << 8 | c[1]), (c[1] & 1) * 3);
        put16(o, a + 2, (uint32_t)(c[2] << 8 | alpha), (alpha & 1) * 3);
    }
}

/* -- a pixel ------------------------------------------------------------------- */

/* Pixel x, y of a picture 2^log2 times the console's, drawn at ax, ay of the
 * plane: the same, but for a rectangle in the scaled copy (draw_line_scaled). */

static void fill_pixel(const rdp_plane *o, const rdp *r, int32_t x, int32_t y)
{
    uint32_t a = color_address(r, x, y, o->log2), at = color_address(r, x >> o->log2, y >> o->log2, 0), v = r->fill;
    if (r->color_size == 3) {
        put16(o, a, v >> 16, (v >> 16 & 1) * 3);
        put16(o, a + 2, v & 0xffff, (v & 1) * 3);
    } else if (r->color_size == 2) {
        v = at & 2 ? v & 0xffff : v >> 16;
        put16(o, a, v, (v & 1) * 3);
    } else if (r->color_size == 1) {
        int32_t c = (int32_t)(v >> (8 * (~at & 3)) & 0xff);
        store_color(o, r, a, (int32_t[3]){c, c, c}, 0);
    }
}

static void copy_pixel(const rdp_plane *o, unsigned log2, const rdp *r, const prim *p, const modes *m, const span *s, int32_t x, int32_t ax, int32_t ay)
{
    static const uint8_t log[4] = {0, 3, 2, 1};                  /* pixels a cycle */
    int32_t dx = (p->flip ? x - s->start : s->end - x) >> log2, per = 1 << log[r->color_size];
    int32_t steps = (dx >> log[r->color_size]) * (p->flip ? 1 : -1), st[2];
    if (r->color_size == 0) steps = p->flip ? dx : -dx;
    bool overflow = false;
    divide_st(m, s->t[S] + (p->tdx[S] & ~0x1f) * steps, s->t[T] + (p->tdx[T] & ~0x1f) * steps,
              s->t[W] + (p->tdx[W] & ~0x1f) * steps, st, &overflow);
    uint32_t v = sample_copy(r, m, &r->tile[p->tile], st, dx & (per - 1)), a = color_address(r, ax, ay, o->log2);
    if (r->color_size == 2) {
        if (m->alpha_test && !(v & 1)) return;
        if (r->color_fmt == 0) put16(o, a, v, (v & 1) * 3);
    } else if (r->color_size < 2) {
        /* 8 bits: each of the later four of the eight tests a pair */
        if (m->alpha_test && (int32_t)sample_copy(r, m, &r->tile[p->tile], st, 4 + (dx >> 1 & 3)) < channel(r->blend, 3)) return;
        store_color(o, r, a, (int32_t[3]){(int32_t)v, (int32_t)v, (int32_t)v}, 0);
    }
}

/* The shade at a pixel's first covered sample. */
static int32_t shade_at(const prim *p, const span *s, int i, int32_t dx, unsigned mask, unsigned log2)
{
    int32_t first = mask ? __builtin_ctz(mask) : 0, sy = first >> 1, sx = (first & 1) * 2 + (sy & 1);
    int32_t c = (s->c[i] + ((p->cdx[i] & ~0x1f) >> log2) * dx) >> 14;
    return clamp9((c * (4 << log2) + sx * (p->cdx[i] >> 14) + sy * (p->cdy[i] >> 14)) >> (4 + log2));
}

static inline __attribute__((always_inline)) void draw_pixel(const rdp_plane *o, unsigned log2, const rdp *r, brush *b, const prim *p, const modes *m, const span *s, const span *next,
                       int32_t x, int32_t y, int32_t ax, int32_t ay)
{
    unsigned mask = coverage_mask(s, x);
    uint32_t at = color_address(r, ax, ay, o->log2), zat = ((r->z_addr & ~1u) << 2 * o->log2) + ((r->color_width << o->log2) * (uint32_t)ay + (uint32_t)ax) * 2;
    uint32_t color = load_color(o, r, at, m->image_read), last_color = b->color;
    b->color = color;
    int32_t shift[2] = {0, min(15 - p->dz_log, 4)}, last_shift[2] = {shift[0], shift[1]};
    uint32_t mem_z = 0;
    if (m->z_compare) {
        mem_z = get16(o, zat) << 2 | hidden16(o, zat);
        depth_shifts(p, mem_z, shift);
        for (int i = 0; i < 2; ++i) {
            last_shift[i] = b->shift[i];
            b->shift[i] = shift[i];
        }
    }
    if (!mask || (!m->aa && !(mask & 1))) return;
    int32_t cvg = __builtin_popcount(mask), dx = x - s->base_x, dir = p->flip ? 1 : -1;
    int32_t first = __builtin_ctz(mask), sy = first >> 1, sx = (first & 1) * 2 + (sy & 1);

    int32_t z = 0, mem_cvg = (int32_t)(color >> 29), tested_cvg = cvg;
    if (m->z_compare || m->z_update) {
        z = (s->t[Z] + steps(p->tdx[Z], dx, log2)) >> 10;
        z = (z * (4 << log2) + sx * (p->tdx[Z] >> 10) + sy * (p->tdy[Z] >> 10)) >> (5 + log2);
        z = clamp(sext((uint32_t)(z - (1 << 17)), 19) + (1 << 17), 0, 0x3ffff);
    }
    depth_result d;
    if (!m->cvg_alpha) {                                         /* no need to know the colour */
        d = depth_test(p, m, z, mem_z, &tested_cvg, mem_cvg);
        if (!d.pass || (m->aa && !tested_cvg)) return;
    }

    /* In two cycles parts of the pipeline are already at the next pixel. */
    inputs *in = &b->in, *later = &b->later;
    unsigned later_mask = m->cycle == CYCLE_2 ? coverage_mask(s, x + dir) : 0;
    if (m->shade) {
        for (int i = 0; i < 4; ++i) in->shade[i] = shade_at(p, s, i, dx, mask, log2);
        later->shade[3] = m->cycle == CYCLE_2 ? shade_at(p, s, 3, dx + dir, later_mask, log2) : in->shade[3];
    }

    if (m->texel0 || m->texel1 || m->later0 || m->later1 || m->lod) {
        int32_t a[4], st[2], st1[2];
        bool overflow = false, known = b->x == x, sampled0 = known && b->sampled0, sampled1 = known && b->sampled1;
        for (int i = 0; i < 4; ++i) a[i] = s->t[i] + ((p->tdx[i] & ~0x1f) >> log2) * dx;
        if (known) {
            memcpy(st, b->st, sizeof st);
            overflow = b->overflow;
        } else {
            divide_st(m, a[S], a[T], a[W], st, &overflow);
        }
        b->x = INT32_MIN;
        uint32_t tile0 = p->tile, tile1 = (p->tile + 1) & 7;
        /* In one cycle the pipeline is a pixel ahead: texel 1 is the next
         * pixel's texel 0, and the LOD comes from the two pixels after this
         * one. There, at a long span's end the next pixel is the next line's first,
         * and just before it (or at the end of one of 7) the last stands in->
         * Scaled, the next pixel is the console's, 2^log2 on; the line's end is not looked for. */
        int32_t step[4], ahead[4], left = dir * ((p->flip ? s->end : s->start) - x);
        bool next_line = !log2 && m->cycle == CYCLE_1 && left == 0 && s->lod_length >= 8 && next->valid;
        for (int i = 0; i < 4; ++i) {
            step[i] = dir * (((p->tdx[i] & ~0x1f) >> log2) << log2);
            ahead[i] = next_line ? next->t[i] : a[i] + step[i];
        }
        if (m->lod) {
            if (m->cycle == CYCLE_2 && known) {
                in->lod_frac = b->lod_frac;
                tile0 = b->tile0;
                tile1 = b->tile1;
            } else if (m->cycle == CYCLE_2) {
                in->lod_frac = lod_two_cycles(r, p, m, a, step, st, overflow, &tile0, &tile1);
            } else {
                int32_t at[2], sdx[2], far[4];
                bool back = !log2 && next->valid && ((left == 1 && s->lod_length >= 8) || (left == 0 && s->lod_length == 7));
                for (int i = 0; i < 4; ++i) far[i] = back ? a[i] - step[i] : ahead[i] + step[i];
                overflow = false;
                divide_st(m, ahead[S], ahead[T], ahead[W], at, &overflow);
                divide_st(m, far[S], far[T], far[W], sdx, &overflow);
                in->lod_frac = select_lod(r, p, m, at, sdx, sdx, overflow, &tile0, &tile1);
            }
        }
        if (sampled0) memcpy(in->texel0, later->texel0, sizeof in->texel0);
        else if (m->texel0) sample(r, m, &r->tile[tile0], st, m->bilerp[0], false, NULL, in->texel0);
        if (sampled1) {
            memcpy(in->texel1, later->texel1, sizeof in->texel1);
        } else if (m->texel1) {
            if (m->convert_one && !m->bilerp[1]) convert(r, in->texel0, in->texel1);
            else sample(r, m, &r->tile[tile1], st, m->bilerp[1], m->convert_one, in->texel0, in->texel1);
        }
        if (m->later0 || m->later1) {
            /* shortcut: in one cycle with mipmaps it takes this pixel's level, not its own */
            overflow = false;
            divide_st(m, ahead[S], ahead[T], ahead[W], st1, &overflow);
            if (m->cycle == CYCLE_2) {
                tile0 = p->tile;
                tile1 = (p->tile + 1) & 7;
                if (m->lod) later->lod_frac = lod_two_cycles(r, p, m, ahead, step, st1, overflow, &tile0, &tile1);
                b->lod_frac = later->lod_frac;
                b->tile0 = tile0;
                b->tile1 = tile1;
            }
            if (!log2 && (m->cycle == CYCLE_2 || (!m->lod && !next_line))) {
                b->x = x + dir;
                memcpy(b->st, st1, sizeof st1);
                b->overflow = overflow;
                b->sampled0 = true;
                b->sampled1 = m->later1;
            }
            sample(r, m, &r->tile[tile0], st1, m->bilerp[0], false, NULL, later->texel0);
            if (m->cycle == CYCLE_1) memcpy(in->texel1, later->texel0, sizeof in->texel1);
            if (m->later1) {
                if (m->convert_one && !m->bilerp[1]) convert(r, later->texel0, later->texel1);
                else sample(r, m, &r->tile[tile1], st1, m->bilerp[1], m->convert_one, later->texel0, later->texel1);
            }
        }
    }

    uint32_t rnd = m->noise ? noise((uint32_t)x, (uint32_t)y, b->seed) : 0;
    in->noise = (int32_t)((rnd >> 12 & 7) << 6 | 0x20);
    int cell = (y >> r->interlace & 3) * 4 + (x & 3);
    int32_t dith[3] = {0}, adith = 0;
    if (m->rgb_dither < 2) dith[0] = dith[1] = dith[2] = dither_matrix[m->rgb_dither][cell];
    else if (m->rgb_dither == 2) for (int i = 0; i < 3; ++i) dith[i] = (int32_t)(rnd >> (3 * i) & 7);
    if (m->a_dither == 2) adith = (int32_t)(rnd >> 9 & 7);        /* other bits than the colours' */
    else if (m->a_dither < 2) adith = dither_matrix[m->rgb_dither & 1][cell] ^ (m->a_dither == 1 ? 7 : 0);

    int32_t c[4], reference = 0;
    if (m->cycle == CYCLE_2) {
        memset(in->combined, 0, sizeof in->combined);
        for (int i = 0; i < 4; ++i) c[i] = combine(m->pick[0][i], in);
        if (m->alpha_test) {
            int32_t count = __builtin_popcount(later_mask);
            /* shortcut: texel 1's alpha here is a guess at a line's last pixel, where angrylion's differs in some modes */
            int32_t a = clamp9(combine(m->pick[0][3], later));
            a += (a + 1) >> 8;
            if (m->alpha_cvg) a = m->cvg_alpha ? (a * count + 4) >> 3 : count << 5;
            else a += adith;
            reference = clamp(a, 0, 0xff);
        }
        memcpy(in->texel0, in->texel1, sizeof in->texel0);          /* the pipeline has moved on a texel */
        memcpy(in->texel1, later->texel0, sizeof in->texel1);
        memcpy(in->combined, c, sizeof c);
    }
    for (int i = 0; i < 4; ++i) c[i] = clamp9(combine(m->pick[1][i], in));
    int32_t alpha = c[3] + ((c[3] + 1) >> 8), scaled = cvg << 5;
    if (m->cvg_alpha) {
        scaled = (alpha * cvg + 4) >> 3;
        cvg = scaled >> 5;
    }
    c[3] = clamp(m->alpha_cvg ? scaled : alpha + adith, 0, 0xff);
    if (m->cycle == CYCLE_1) reference = c[3];
    if (m->aa && !cvg) return;
    if (m->alpha_test && reference < (m->alpha_dither ? (int32_t)(noise((uint32_t)y, (uint32_t)x, b->seed) & 0xff) : channel(r->blend, 3))) return;

    if (m->cvg_alpha) {
        d = depth_test(p, m, z, mem_z, &cvg, mem_cvg);
        if (!d.pass || (m->aa && !cvg)) return;
    } else {
        cvg = tested_cvg;
    }

    int32_t shade_alpha = min(in->shade[3] + adith, 0xff);
    /* the first blend still sees the last pixel's memory */
    int32_t mem[4];
    if (m->cycle == CYCLE_2) {
        bytes(last_color, mem);
        blender(b, m, 0, false, &d, last_shift, c, mem, shade_alpha);
    }
    bytes(color, mem);
    blender(b, m, m->cycle == CYCLE_2, true, &d, shift, c, mem, min(later->shade[3] + adith, 0xff));
    if (m->rgb_dither != 3) {
        for (int i = 0; i < 3; ++i) {                            /* no branch: it would be a coin toss */
            int32_t up = min((c[i] & 0xf8) + 8, 255);
            c[i] ^= (c[i] ^ up) & -(dith[i] < (c[i] & 7));
        }
    }

    int32_t out = m->cvg_dest == 0 ? (d.blend ? min(7, mem_cvg + cvg) : (cvg - 1) & 7)
                : m->cvg_dest == 1 ? (cvg + mem_cvg) & 7 : m->cvg_dest == 2 ? 7 : mem_cvg;
    if (b->group != x >> 3) {
        b->group = x >> 3;
        ++b->written;
    }
    store_color(o, r, at, c, out << 5);
    if (m->z_update) {
        uint32_t v = z_compress(z) << 4 | (uint32_t)p->dz_log;
        put16(o, zat, v >> 2, v & 3);
    }
}

/* -- a primitive ---------------------------------------------------------------- */

static modes decode_modes(const rdp *r)
{
    uint32_t h = r->mode[0], l = r->mode[1], c0 = r->combine[0], c1 = r->combine[1];
    modes m = {
        .cycle = h >> 20 & 3, .perspective = h >> 19 & 1, .detail = h >> 18 & 1, .sharpen = h >> 17 & 1,
        .tex_lod = h >> 16 & 1, .tlut = h >> 15 & 1, .tlut_ia = h >> 14 & 1, .quad = h >> 13 & 1, .mid = h >> 12 & 1,
        .bilerp = {h >> 11 & 1, h >> 10 & 1}, .convert_one = h >> 9 & 1, .rgb_dither = h >> 6 & 3, .a_dither = h >> 4 & 3,
        .force_blend = l >> 14 & 1, .alpha_cvg = l >> 13 & 1, .cvg_alpha = l >> 12 & 1, .z_mode = l >> 10 & 3,
        .cvg_dest = l >> 8 & 3, .color_on_cvg = l >> 7 & 1, .image_read = l >> 6 & 1, .z_update = l >> 5 & 1,
        .z_compare = l >> 4 & 1, .aa = l >> 3 & 1, .alpha_dither = l >> 1 & 1, .alpha_test = l & 1,
        .blend = {{l >> 30 & 3, l >> 26 & 3, l >> 22 & 3, l >> 18 & 3}, {l >> 28 & 3, l >> 24 & 3, l >> 20 & 3, l >> 16 & 3}},
        .rgb = {{c0 >> 20 & 15, c1 >> 28 & 15, c0 >> 15 & 31, c1 >> 15 & 7}, {c0 >> 5 & 15, c1 >> 24 & 15, c0 & 31, c1 >> 6 & 7}},
        .alpha = {{c0 >> 12 & 7, c1 >> 12 & 7, c0 >> 9 & 7, c1 >> 9 & 7}, {c1 >> 21 & 7, c1 >> 3 & 7, c1 >> 18 & 7, c1 & 7}},
    };
    if (m.cycle >= CYCLE_COPY) return m;
    /* which texels, and whether the LOD, the equations read */
    bool t[2][2] = {{false}}, lod = m.tex_lod;
    for (int c = m.cycle == CYCLE_2 ? 0 : 1; c < 2; ++c) {
        for (int k = 0; k < 4; ++k) {
            for (int i = 0; i < 2; ++i) t[c][i] |= m.rgb[c][k] == 1 + i || m.alpha[c][k] == 1 + i || (k == 2 && m.rgb[c][k] == 8 + i);
        }
        lod |= m.rgb[c][2] == 13 || m.alpha[c][2] == 0;
        m.noise |= m.rgb[c][0] == 7;
    }
    m.noise |= m.rgb_dither == 2 || m.a_dither == 2 || (m.alpha_test && m.alpha_dither);
    m.lod = lod;
    for (int c = m.cycle == CYCLE_2 ? 0 : 1; c < 2; ++c) {
        for (int i = 0; i < 4; ++i) {
            for (int k = 0; k < 4; ++k) {
                m.pick[c][i][k] = picked(i < 3 ? m.rgb[c][k] : m.alpha[c][k], k, i);
                m.shade |= m.pick[c][i][k] >= AT(shade) && m.pick[c][i][k] < AT(shade) + 4;
            }
        }
    }
    m.shade |= m.blend[0][1] == 2 || m.blend[1][1] == 2;
    m.later0 = t[1][1];                                          /* the last cycle's texel 1 is the next pixel's texel 0 */
    if (m.cycle == CYCLE_2) {
        m.texel1 = t[0][1] || t[1][0];
        for (int k = 0; m.alpha_test && k < 4; ++k) {            /* the compare is wholly the next pixel's */
            m.later0 |= m.alpha[0][k] == 1;
            m.later1 |= m.alpha[0][k] == 2;
            m.later0 |= m.lod && m.alpha[0][k] == 0 && k == 2;
        }
        m.texel0 = t[0][0] || (m.texel1 && m.convert_one);
    } else {
        m.texel0 = t[1][0];
    }
    return m;
}

/* How long a primitive takes, in RCP cycles. In one and two cycles a line's
 * pixels take 1 or 2 each and memory often more: that depends on what is
 * read and written, on the pixels that pass, and on whether both images lie
 * in one bank of RDRAM, where each closes the other's row. `lines` are a
 * console's times for a line of 320 pixels at 16 bits, the VI off, as
 * Thar0's RDP-Timing-Tests measured them (docs/sources.md); they are taken
 * to grow with the groups of 8 pixels touched.
 * shortcut: not measured, so assumed: short spans, triangles, 32-bit images
 * (their transfers counted), fill and copy beside other users of the memory,
 * and the VI's share in other modes than 320 pixels at 16 bits. */
typedef struct pace {
    uint32_t pixel, start, failed, passed;      /* a pixel, a line; a group of 8 with nothing or something written, in 1/40 */
    uint32_t shared[2];                         /* what the VI adds to those, in 1/1000 */
} pace;

static pace pace_of(const N64 *n, const rdp *r, const modes *m)
{
    static const uint16_t lines[2][2][3][4] = {  /* [two cycles][one bank][nothing, colour, both written][z read + 2 * colour read] */
        {{{324, 442, 442, 693}, {335, 730, 682, 970}, {580, 941, 925, 1171}},
         {{324, 442, 442, 795}, {335, 831, 682, 1098}, {782, 1145, 1134, 1500}}},
        {{{646, 735, 659, 764}, {656, 763, 675, 899}, {675, 894, 894, 1158}},
         {{646, 735, 659, 831}, {656, 786, 675, 1022}, {800, 1162, 1155, 1524}}},
    };
    static const uint8_t vi[3][5] = {{0, 5, 40, 100, 95}, {0, 10, 80, 160, 200}, {0, 20, 50, 120, 110}};  /* [with an image in its bank, with both][transfers] */
    const bool two = m->cycle == CYCLE_2, depth = m->z_compare || m->z_update, one_bank = depth && r->color_addr >> 20 == r->z_addr >> 20;
    const unsigned reads = m->z_compare + 2 * m->image_read, writes = 1 + m->z_update;
    const uint32_t base = two ? 646 : 324;
    uint32_t t[2];
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned w = i ? writes : 0;
        t[i] = lines[two][one_bank][w][reads];
        if (r->color_size == 3) {                                /* the colour's transfers twice: 8.65 cycles a read, 6.5 a write */
            const uint32_t memory = 346 * (m->z_compare + 2 * m->image_read) + 260 * (i ? 2 + m->z_update : 0) + t[i] - lines[two][0][w][reads];
            if (t[i] < memory) t[i] = memory;
        }
    }
    pace p = {.pixel = two ? 2 : 1, .start = base - (two ? 640 : 320), .failed = t[0] - base, .passed = t[1] - base - 8};
    if (n->vi[0] & 3) {
        const uint32_t bank = (n->vi[1] & 0xffffff) >> 20;
        const bool color = bank == r->color_addr >> 20, z = depth && bank == r->z_addr >> 20;
        for (unsigned i = 0; i < 2; ++i) p.shared[i] = vi[color && z ? 2 : color || z][m->z_compare + m->image_read + i * writes];
    }
    return p;
}

/* Primitives wait in a queue until something could see their pixels: the
 * list's SYNC_FULL, the VI, the end of the field, a texture loaded from what
 * they draw, or another image to draw into. Then several threads draw them,
 * each its own lines. Between two lines nothing depends on their order, one
 * case aside (`chained`), so the pixels are the same with any number. */
typedef struct line {
    span s;
    uint32_t color;                             /* the brush after the line, if it drew */
    int32_t shift[2];
    bool drew;
    uint16_t written;                           /* groups of 8 pixels with one that was written */
} line;

typedef struct job {
    prim p;
    modes m;
    brush b;
    const rdp *r;
    line *lines;                                /* from first to last, and one more */
    int32_t first, last;
    pace t;
    uint64_t ahead, from;                       /* it starts so long after the one before, and not before `from` */
} job;

enum { JOBS = 1024, STATES = 256, LINES = 16384 };

static struct {
    N64 *n;
    unsigned jobs, states, lines, pixels, lanes;
    bool stale;                                 /* the last of `state` is not the registers any more */
    bool chained;                               /* the primitive being drawn needs the last pixel's memory: in order, one thread */
    uint32_t color[2], z[2];                    /* what it writes in RDRAM, from and to */
    uint64_t ahead, from;                       /* as a job's, for what comes after the last one */
    job job[JOBS];
    rdp state[STATES];
    line line[LINES];
} queue;

/* Line y of a picture 2^log2 times the console's; if the plane is larger yet, of each of its pixels the part u, v. */
static inline __attribute__((always_inline)) void draw_line_in(const rdp_plane *o, unsigned log2, int32_t u, int32_t v, bool chained, const job *j,
                                                               brush *b, line *l, int32_t y)
{
    const rdp *r = j->r;
    const prim *p = &j->p;
    const modes *m = &j->m;
    const span *s = &l->s;
    if (!s->valid || s->start > s->end) return;
    int32_t end = min(s->end, ((int32_t)r->color_width << log2) - 1), dir = p->flip ? 1 : -1;
    const unsigned more = o->log2 - log2;
    const int32_t ay = (y << more) + v;
    b->x = b->group = INT32_MIN;
    b->written = 0;
    for (int32_t x = p->flip ? s->start : s->end; x >= s->start && x <= s->end; x += dir) {
        const int32_t ax = x * (1 << more) + u;
        if (x > end) {
            if (m->cycle == CYCLE_2 && chained) b->color = load_color(o, r, color_address(r, ax, ay, o->log2), m->image_read);
        } else if (m->cycle == CYCLE_FILL) fill_pixel(o, r, ax, ay);
        else if (m->cycle == CYCLE_COPY) copy_pixel(o, log2, r, p, m, s, x, ax, ay);
        else draw_pixel(o, log2, r, b, p, m, s, &l[1].s, x, y, ax, ay);
    }
    l->drew = end >= s->start && m->cycle < CYCLE_COPY;
    l->color = b->color;
    l->written = b->written;
    memcpy(l->shift, b->shift, sizeof l->shift);
}

/* RDRAM, its numbers known to the compiler; and the scaled copy */
static rdp_plane native(N64 *n) { return (rdp_plane){n->rdram, n->hidden, 0xffffff, N64_RDRAM, 0}; }
static void draw_line(N64 *n, const job *j, brush *b, line *l, int32_t y)
{
    const rdp_plane o = native(n);
    draw_line_in(&o, 0, 0, 0, queue.chained, j, b, l, y);
}

/* Rectangles are drawn as the console does, each pixel repeated: they are
 * pictures of its own size, and between its pixels there is nothing meant to
 * be seen (the next letter, a skipped row, an edge two tiles share). */
static void draw_line_scaled(const rdp_plane *o, bool chained, const job *j, brush *b, int32_t y)
{
    line l[2];
    const unsigned log2 = j->p.rectangle ? 0 : o->log2, more = o->log2 - log2;
    const int32_t part = 1 << more, at = y >> more;
    span_setup(j->r, &j->p, &j->m, at, log2, &l[0].s);
    span_setup(j->r, &j->p, &j->m, at + 1, log2, &l[1].s);
    if (log2) draw_line_in(o, log2, 0, 0, chained, j, b, l, y);
    else for (int32_t u = 0; u < part; ++u) draw_line_in(o, 0, u, y & (part - 1), chained, j, b, l, at);
}

static uint64_t job_time(const job *j)
{
    const pace *t = &j->t;
    uint64_t cycles = 0, groups = 0, written = 0;
    for (int32_t y = j->first; y <= j->last; ++y) {
        const line *l = &j->lines[y - j->first];
        int32_t end = min(l->s.end, (int32_t)j->r->color_width - 1);
        if (!l->s.valid || end < l->s.start) continue;
        if (j->m.cycle >= CYCLE_COPY) {                          /* 64 bits a cycle */
            const unsigned size = j->r->color_size;
            cycles += 12 + (uint32_t)((end << size >> 4) - (l->s.start << size >> 4) + 1);
            continue;
        }
        cycles += t->start + (l->written ? 8 : 0) + t->pixel * (uint32_t)(end - l->s.start + 1);
        groups += (uint32_t)((end >> 3) - (l->s.start >> 3) + 1);
        written += l->written;
    }
    if (!groups) return cycles;
    cycles += ((groups - written) * t->failed + written * t->passed) / 40;
    return cycles + cycles * ((groups - written) * t->shared[0] + written * t->shared[1]) / (groups * 1000);
}

/* The time that passes, and the work that cannot start earlier. Kept apart
 * until the primitives before are drawn: only then is their time known. */
static void elapse(uint32_t cycles)
{
    queue.ahead += cycles * 3;
    queue.from += cycles * 3;
}

static uint64_t later(uint64_t a, uint64_t b) { return a > b ? a : b; }

static void draw_lane(void *context, unsigned lane)
{
    N64 *n = context;
    int32_t lanes = (int32_t)queue.lanes;
    for (unsigned i = 0; i < queue.jobs; ++i) {
        const job *j = &queue.job[i];
        int32_t y = j->first + ((int32_t)lane - j->first % lanes + lanes) % lanes;
        if (y > j->last) continue;
        brush b = j->b;
        for (; y <= j->last; y += lanes) draw_line(n, j, &b, &j->lines[y - j->first], y);
    }
}

/* The queue as a message (scaled.h): the jobs and the registers they point to follow. */
typedef struct drawing { unsigned jobs, lanes; bool chained; _Alignas(64) job job[]; } drawing;
typedef struct drawing_on { const n64_scaled *s; const drawing *d; } drawing_on;

static void draw_lane_scaled(void *context, unsigned lane)
{
    const drawing_on *on = context;
    const drawing *d = on->d;
    const unsigned log2 = on->s->plane.log2;
    const int32_t lanes = (int32_t)d->lanes;
    for (unsigned i = 0; i < d->jobs; ++i) {
        const job *j = &d->job[i];
        const int32_t first = j->first << log2, last = ((j->last + 1) << log2) - 1;
        brush b = j->b;
        for (int32_t y = first + ((int32_t)lane - first % lanes + lanes) % lanes; y <= last; y += lanes)
            draw_line_scaled(&on->s->plane, d->chained, j, &b, y);
    }
}

static void draw_scaled(n64_scaled *s, const void *message)
{
    drawing_on on = {s, message};
    pool_run(&scaled_pool, draw_lane_scaled, &on, on.d->lanes);
}

/* Is the queue's image one to scale (scaled.h)? */
static bool scales(const N64 *n)
{
    const rdp *r = queue.job[0].r;
    return n->scaled.on && r->color_size >= 2 && r->color_width >= n->scaled.least && queue.color[1] <= N64_RDRAM && queue.z[1] <= N64_RDRAM;
}

/* Before the queue's primitives are drawn into RDRAM, if its image scales: the same for the scaled copy */
static void send_scaled(N64 *n)
{
    const rdp *r = queue.job[0].r;
    const unsigned size = r->color_size == 3 ? 4 : 2;
    scaled_sync(n, queue.z[0], queue.z[1], r->z_addr & ~1u, r->color_width * 2, 2);
    scaled_sync(n, queue.color[0], queue.color[1], r->color_addr & ~(size - 1), r->color_width * size, size);

    const size_t jobs = sizeof(drawing) + queue.jobs * sizeof(job), bytes = jobs + queue.states * sizeof(rdp);
    drawing *d = scaled_room(&n->scaled, bytes);
    rdp *state = (rdp *)((uint8_t *)d + jobs);
    d->jobs = queue.jobs;
    d->chained = queue.chained;
    d->lanes = queue.chained || pool_size(&scaled_pool) == 1 ? 1 : pool_size(&scaled_pool) * 4;
    memcpy(d->job, queue.job, queue.jobs * sizeof(job));
    memcpy(state, queue.state, queue.states * sizeof(rdp));
    for (unsigned i = 0; i < queue.jobs; ++i) d->job[i].r = state + (queue.job[i].r - queue.state);
    scaled_send(&n->scaled, bytes, draw_scaled);
}

static void sent_scaled(N64 *n)
{
    scaled_drawn(n, queue.color[0], queue.color[1]);
    scaled_drawn(n, queue.z[0], queue.z[1]);
}

static void wrote(N64 *n, const uint32_t range[2])
{
    const uint32_t end = range[1] < N64_RDRAM ? range[1] : N64_RDRAM;
    if (range[0] < end) vr4300_ram_written(&n->cpu, range[0], end - range[0]);
}

/* The memory and depth shifts the last pixel saw, for a primitive that needs them. */
static void keep_last(N64 *n)
{
    const rdp_plane o = native(n);
    bool color = false, shift = false;
    for (unsigned i = queue.jobs; i-- && !(color && shift);) {
        const job *j = &queue.job[i];
        if (j->m.cycle >= CYCLE_COPY) continue;
        for (int32_t y = j->last; y >= j->first && !(color && shift); --y) {
            const line *l = &j->lines[y - j->first];
            const span *s = &l->s;
            if (!s->valid || s->start > s->end) continue;
            int32_t x = j->p.flip ? s->end : s->start;
            bool outside = j->m.cycle == CYCLE_2 && x >= (int32_t)j->r->color_width;
            if (!color && (outside || l->drew)) {
                bytes(outside ? load_color(&o, j->r, color_address(j->r, x, y, 0), j->m.image_read) : l->color, n->rdp.last_mem);
                color = true;
            }
            if (!shift && l->drew && j->m.z_compare) {
                memcpy(n->rdp.last_shift, l->shift, sizeof l->shift);
                shift = true;
            }
        }
    }
}

static void flush(void)
{
    N64 *n = queue.n;
    if (queue.jobs) {
        const bool scaled = scales(n);
        if (scaled) send_scaled(n);
        /* fewer pixels than that are drawn before the others are awake */
        queue.lanes = queue.pixels < 2000 || pool_size(&machine_pool) == 1 ? 1 : pool_size(&machine_pool) * 4;
        pool_run(&machine_pool, draw_lane, n, queue.lanes);
        if (scaled) sent_scaled(n);
        keep_last(n);
        wrote(n, queue.color);
        wrote(n, queue.z);
    }
    for (unsigned i = 0; i < queue.jobs; ++i) {
        const job *j = &queue.job[i];
        n->rdp.busy = later(n->rdp.busy + j->ahead, j->from) + job_time(j) * 3;
    }
    if (queue.ahead || queue.from) n->rdp.busy = later(n->rdp.busy + queue.ahead, queue.from);
    queue.ahead = queue.from = 0;
    queue.jobs = queue.states = queue.lines = queue.pixels = 0;
    queue.color[0] = queue.z[0] = UINT32_MAX;
    queue.color[1] = queue.z[1] = 0;
    queue.stale = true;
    queue.chained = false;
}

void rdp_flush(N64 *n)
{
    if (queue.n != n || queue.jobs || queue.ahead || queue.from) flush();
    queue.n = n;
}

static bool overlap(const uint32_t a[2], const uint32_t b[2]) { return a[0] < b[1] && b[0] < a[1]; }
static void join(uint32_t range[2], const uint32_t more[2])
{
    if (more[0] >= more[1]) return;                              /* nothing: not from address 0 */
    range[0] = range[0] < more[0] ? range[0] : more[0];
    range[1] = range[1] > more[1] ? range[1] : more[1];
}

/* Returns the RCP cycles it takes before its first line. */
static uint32_t draw(N64 *n, prim *p)
{
    rdp *r = &n->rdp;
    modes m = decode_modes(r);
    ++r->primitives;
    if (p->ym < (p->yh & ~3)) p->ym = INT16_MAX;                 /* never reached */
    if (r->mode[1] & 4) {                                        /* the primitive's own depth */
        p->t[Z] = r->prim_z;
        p->tdx[Z] = p->tde[Z] = p->tdy[Z] = 0;
        p->dz = r->prim_dz;
    } else {
        int32_t dx = p->tdx[Z] >> 16, dy = p->tdy[Z] >> 16;
        int32_t dz = (dx < 0 ? ~dx & 0x7fff : dx) + (dy < 0 ? ~dy & 0x7fff : dy);
        p->dz = dz >= 0x8000 ? 0x8000 : dz ? 1 << (msb((uint32_t)dz) + 1) : 1;
    }
    p->dz_log = 0;                                               /* the OR of its bits' numbers */
    for (int i = 0; i < 16; ++i) if (p->dz >> i & 1) p->dz_log |= i;

    int32_t first = max(p->yh, r->sylo) >> 2, last = (min(p->yl, r->syhi) - 1) >> 2;
    const uint32_t above = (uint32_t)max((r->sylo >> 2) - (p->yh >> 2), 0);  /* it steps through the lines over the scissor */
    if (first > last) return above;

    /* what it writes, and whether its lines can be drawn apart */
    uint32_t color[2] = {color_address(r, 0, first, 0), color_address(r, 0, last + 1, 0)}, z[2] = {0, 0};
    if (m.cycle < CYCLE_COPY && (m.z_compare || m.z_update)) {
        z[0] = (r->z_addr & ~1u) + r->color_width * (uint32_t)first * 2;
        z[1] = z[0] + r->color_width * (uint32_t)(last - first + 1) * 2;
    }
    bool chained = m.cycle == CYCLE_2 && (m.blend[0][0] == 1 || m.blend[0][2] == 1 || m.blend[0][3] == 1);
    chained |= overlap(color, z) || color[1] > 0x1000000 || z[1] > 0x1000000;
    /* another image: its lines are other addresses */
    const rdp *old = queue.states ? &queue.state[queue.states - 1] : r;
    if (queue.n != n || chained || queue.jobs == JOBS || queue.states == STATES || queue.lines + (unsigned)(last - first + 2) > LINES
        || old->color_addr != r->color_addr || old->color_width != r->color_width || old->color_size != r->color_size
        || old->z_addr != r->z_addr) rdp_flush(n);

    if (queue.stale) {
        queue.state[queue.states++] = *r;
        queue.stale = false;
    }
    job *j = &queue.job[queue.jobs++];
    j->p = *p;
    j->m = m;
    j->r = &queue.state[queue.states - 1];
    j->first = first;
    j->last = last;
    j->t = pace_of(n, r, &m);
    j->ahead = queue.ahead;
    j->from = queue.from;
    queue.ahead = queue.from = 0;
    j->lines = &queue.line[queue.lines];
    queue.lines += (unsigned)(last - first + 2);
    queue.chained = chained;
    join(queue.color, color);
    join(queue.z, z);
    brush *b = &j->b;
    constants(r, &b->in);
    b->later = b->in;
    for (int i = 0; i < 4; ++i) {
        b->fog[i] = channel(r->fog, i);
        b->blend[i] = channel(r->blend, i);
    }
    b->seed = r->primitives;
    b->color = 0;
    memset(b->shift, 0, sizeof b->shift);

    uint32_t pixels = 0;
    for (int32_t y = first; y <= last + 1; ++y) {
        line *l = &j->lines[y - first];
        const span *s = &l->s;
        span_setup(r, p, &m, y, 0, &l->s);
        l->drew = false;
        l->written = 0;
        if (y > last || !s->valid || s->start > s->end) continue;
        int32_t end = min(s->end, (int32_t)r->color_width - 1);
        if (end >= s->start) pixels += (uint32_t)(end - s->start + 1);
    }
    queue.pixels += pixels;
    if (chained) {                                               /* drawn now, going on from the last pixel */
        for (int i = 0; i < 4; ++i) b->color |= (uint32_t)(r->last_mem[i] & 0xff) << (8 * i);
        memcpy(b->shift, r->last_shift, sizeof b->shift);
        brush b1 = *b;
        const bool scaled = scales(n);
        if (scaled) send_scaled(n);
        for (int32_t y = first; y <= last; ++y) draw_line(n, j, &b1, &j->lines[y - first], y);
        if (scaled) sent_scaled(n);
        bytes(b1.color, r->last_mem);
        memcpy(r->last_shift, b1.shift, sizeof b1.shift);
        r->busy = later(r->busy + j->ahead, j->from) + job_time(j) * 3;
        --queue.jobs;
        wrote(n, color);
        wrote(n, z);
        flush();
    }
    return above;
}

/* -- the commands ------------------------------------------------------------------ */

static int32_t high_low(uint32_t high, uint32_t low) { return (int32_t)((high & 0xffff0000u) | low >> 16); }
static int32_t low_low(uint32_t high, uint32_t low) { return (int32_t)(high << 16 | (low & 0xffff)); }

/* Four attributes, each a 16-bit whole and its fraction 4 words on. */
static void attributes(const uint32_t *w, int32_t out[4])
{
    out[0] = high_low(w[0], w[4]);
    out[1] = low_low(w[0], w[4]);
    out[2] = high_low(w[1], w[5]);
    out[3] = low_low(w[1], w[5]);
}

enum { PRIMITIVE = 12 };                         /* and its words: 14 for a rectangle, measured for cen64 */

static uint32_t triangle(N64 *n, const uint32_t *w)
{
    prim p;
    memset(&p, 0, sizeof p);
    unsigned kind = w[0] >> 24 & 7;
    p.flip = w[0] >> 23 & 1;
    p.offset = p.flip == (w[5] >> 31);
    p.max_level = w[0] >> 19 & 7;
    p.tile = w[0] >> 16 & 7;
    p.yl = sext(w[0], 14);
    p.ym = sext(w[1] >> 16, 14);
    p.yh = sext(w[1], 14);
    p.xl = sext(w[2], 28) >> 1;
    p.xh = sext(w[4], 28) >> 1;
    p.xm = sext(w[6], 28) >> 1;
    p.dxldy = sext(w[3] >> 2, 28) >> 1;
    p.dxhdy = sext(w[5] >> 2, 28) >> 1;
    p.dxmdy = sext(w[7] >> 2, 28) >> 1;
    w += 8;
    if (kind & 4) {
        attributes(w, p.c);
        attributes(w + 2, p.cdx);
        attributes(w + 8, p.cde);
        attributes(w + 10, p.cdy);
        w += 16;
    }
    if (kind & 2) {                                              /* S, T, W */
        int32_t *to[4] = {p.t, p.tdx, p.tde, p.tdy};
        static const uint8_t at[4] = {0, 2, 8, 10};
        for (int i = 0; i < 4; ++i) {
            attributes(w + at[i], to[i]);
            to[i][W] = to[i][Z];
            to[i][Z] = 0;
        }
        w += 16;
    }
    if (kind & 1) {
        p.t[Z] = (int32_t)w[0];
        p.tdx[Z] = (int32_t)w[1];
        p.tde[Z] = (int32_t)w[2];
        p.tdy[Z] = (int32_t)w[3];
    }
    return PRIMITIVE + draw(n, &p);
}

static uint32_t rectangle(N64 *n, const uint32_t *w)
{
    prim p;
    memset(&p, 0, sizeof p);
    unsigned command = w[0] >> 24 & 63;
    p.xl = p.xm = (int32_t)(w[0] >> 12 & 0xfff) << 13;
    p.xh = (int32_t)(w[1] >> 12 & 0xfff) << 13;
    p.yl = (int32_t)(w[0] & 0xfff);
    p.yh = (int32_t)(w[1] & 0xfff);
    p.flip = p.rectangle = true;
    if (n->rdp.mode[0] >> 21 & 1) p.yl |= 3;                     /* copy and fill: whole lines */
    p.ym = p.yl;
    if (command != 0x36) {
        int32_t ds = (int32_t)(w[3] & 0xffff0000u) >> 5, dt = (int32_t)(w[3] << 16) >> 5;
        p.tile = w[1] >> 24 & 7;
        p.t[S] = (int32_t)(w[2] & 0xffff0000u);
        p.t[T] = (int32_t)(w[2] << 16);
        if (command == 0x24) {
            p.tdx[S] = ds;
            p.tde[T] = p.tdy[T] = dt;
        } else {                                                 /* flipped: s down, t across */
            p.tdx[T] = dt;
            p.tde[S] = p.tdy[S] = ds;
        }
    }
    return PRIMITIVE + draw(n, &p);
}

/* Eight bytes from RDRAM into TMEM at pos (in 8-byte units from the tile's
 * start). RGBA32 and YUV split them between TMEM's halves. */
static void load_qword(N64 *n, const rdp_tile *t, uint32_t from, uint32_t base, uint32_t pos, bool swap)
{
    rdp *r = &n->rdp;
    uint8_t q[8];
    for (uint32_t i = 0; i < 8; ++i) q[i] = (uint8_t)ram8(n, from + i);
    if (t->size == 3 || t->fmt == FMT_YUV) {
        static const uint8_t rgba[8] = {0, 1, 4, 5, 2, 3, 6, 7}, yuv[8] = {0, 2, 4, 6, 1, 3, 5, 7};
        const uint8_t *order = t->fmt == FMT_YUV ? yuv : rgba;
        for (uint32_t i = 0; i < 4; ++i) {
            uint32_t a = ((base + pos * 4 + i) & 0x7ff) ^ (swap ? 4 : 0);
            r->tmem[a] = q[order[i]];
            r->tmem[a | 0x800] = q[order[i + 4]];
        }
    } else {
        for (uint32_t i = 0; i < 8; ++i) r->tmem[((base + pos * 8 + i) & 0xfff) ^ (swap ? 4 : 0)] = q[i];
    }
}

/* A texture from what is still to be drawn: draw it. */
static void before_load(uint32_t from, uint32_t size)
{
    const uint32_t range[2] = {from, from + size};
    if (queue.jobs && (range[1] > 0x1000000 || overlap(range, queue.color) || overlap(range, queue.z))) flush();
}

/* Its cycles: 8 bytes in each, an entry for LOAD_TLUT, and each row's request (taken to be as a line's that is drawn) */
enum { ROW = 12 };
static uint32_t load(N64 *n, const uint32_t *w)
{
    rdp *r = &n->rdp;
    unsigned command = w[0] >> 24 & 63;
    rdp_tile *t = &r->tile[w[1] >> 24 & 7];
    t->slo = w[0] >> 12 & 0xfff;
    t->tlo = w[0] & 0xfff;
    t->shi = w[1] >> 12 & 0xfff;
    t->thi = w[1] & 0xfff;
    if (r->tex_size == 0) return 0;                              /* hangs the console */
    uint32_t bytes = 1u << (r->tex_size - 1), step = 8 / bytes;
    bool split = t->size == 3 || t->fmt == FMT_YUV;
    if (command == 0x33) {                                       /* LOAD_BLOCK: thi counts lines, 1.11 */
        uint32_t width = (uint32_t)(t->shi - t->slo + 1) & 0xfff;
        if (!width || width > 2048) return 0;
        uint32_t from = r->tex_addr + (r->tex_width * (uint32_t)t->tlo + (uint32_t)t->slo) * bytes;
        before_load(from, width * bytes + 8);
        for (uint32_t x = 0, k = 0; x < width; x += step, ++k) {
            uint32_t line = k * (uint32_t)t->thi >> 11;
            load_qword(n, t, from + x * bytes, t->addr + t->line * line, split ? x / step : x << t->size >> 4, line & 1);
        }
        return ROW + (width + step - 1) / step;
    }
    uint32_t width = (uint32_t)((t->shi >> 2) - (t->slo >> 2) + 1) & 0xfff, cost = 0;
    uint32_t from = r->tex_addr + (r->tex_width * (uint32_t)(t->tlo >> 2) + (uint32_t)(t->slo >> 2)) * bytes;
    before_load(from, (r->tex_width * (uint32_t)max((t->thi >> 2) - (t->tlo >> 2), 0) + width + 4) * bytes + 8);
    if (command == 0x30) {                                       /* LOAD_TLUT: each entry in all four banks */
        for (uint32_t x = 0; x < width; ++x) {
            uint32_t a = from + x * bytes;
            for (uint32_t b = 0; b < 4; ++b) {
                uint32_t v = ram16(n, a + (a & 1) * 2 * b), to = (t->addr + ((x << (t->size < 3 ? t->size : 0)) * 4 + b) * 2) & 0xffe;
                r->tmem[to] = (uint8_t)(v >> 8);
                r->tmem[to + 1] = (uint8_t)v;
            }
        }
        return ROW + width;
    }
    for (int32_t y = 0; y <= (t->thi >> 2) - (t->tlo >> 2); ++y) {
        for (uint32_t x = 0; x < width; x += step)
            load_qword(n, t, from + (r->tex_width * (uint32_t)y + x) * bytes, t->addr + t->line * (uint32_t)y,
                       split ? x / step : x << t->size >> 4, y & 1);
        cost += ROW + (width + step - 1) / step;
    }
    return cost;
}

static void set_tile(rdp *r, const uint32_t *w)
{
    rdp_tile *t = &r->tile[w[1] >> 24 & 7];
    t->fmt = w[0] >> 21 & 7;
    t->size = w[0] >> 19 & 3;
    t->line = (w[0] >> 9 & 511) << 3;
    t->addr = (w[0] & 511) << 3;
    t->palette = w[1] >> 20 & 15;
    t->mask_t = min((int32_t)(w[1] >> 14 & 15), 10);
    t->mask_s = min((int32_t)(w[1] >> 4 & 15), 10);
    t->clamp_t = (w[1] >> 19 & 1) || !t->mask_t;
    t->clamp_s = (w[1] >> 9 & 1) || !t->mask_s;
    t->mirror_t = w[1] >> 18 & 1;
    t->mirror_s = w[1] >> 8 & 1;
    t->shift_t = w[1] >> 10 & 15;
    t->shift_s = w[1] & 15;
}

/* Its RCP cycles, a primitive's lines aside */
static uint32_t command(N64 *n, const uint32_t *w)
{
    rdp *r = &n->rdp;
    unsigned c = w[0] >> 24 & 63;
    if (c >= 0x2a || c == 0x30) queue.stale = true;
    switch (c) {
    case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f: return triangle(n, w);
    case 0x24: case 0x25: case 0x36: return rectangle(n, w);
    case 0x30: case 0x33: case 0x34: return load(n, w);
    case 0x26: return 25;                                        /* SYNC_LOAD, _PIPE and _TILE: as n64brew has them */
    case 0x27: return 50;
    case 0x28: return 33;
    case 0x29:                                                   /* SYNC_FULL */
        elapse(50);                                              /* the pipeline empties: cen64's guess */
        rdp_flush(n);
        n64_rdp_sync(n);
        break;
    case 0x2a:                                                   /* SET_KEY_GB */
        r->key_center[1] = w[1] >> 24 & 0xff;
        r->key_scale[1] = w[1] >> 16 & 0xff;
        r->key_center[2] = w[1] >> 8 & 0xff;
        r->key_scale[2] = w[1] & 0xff;
        break;
    case 0x2b:                                                   /* SET_KEY_R */
        r->key_center[0] = w[1] >> 8 & 0xff;
        r->key_scale[0] = w[1] & 0xff;
        break;
    case 0x2c: {                                                 /* SET_CONVERT: K0-K5, 9 bits each */
        uint64_t v = (uint64_t)w[0] << 32 | w[1];
        for (int i = 0; i < 6; ++i) {
            uint32_t k = (uint32_t)(v >> (45 - 9 * i)) & 0x1ff;
            r->convert[i] = i < 4 ? 2 * sext(k, 9) + 1 : (int32_t)k;
        }
        break;
    }
    case 0x2d:                                                   /* SET_SCISSOR */
        r->sxlo = w[0] >> 12 & 0xfff;
        r->sylo = w[0] & 0xfff;
        r->sxhi = w[1] >> 12 & 0xfff;
        r->syhi = w[1] & 0xfff;
        r->interlace = w[1] >> 25 & 1;
        r->keep_odd = w[1] >> 24 & 1;
        break;
    case 0x2e:                                                   /* SET_PRIM_DEPTH */
        r->prim_z = (int32_t)(w[1] & 0x7fff0000u);
        r->prim_dz = w[1] & 0xffff;
        break;
    case 0x2f: r->mode[0] = w[0]; r->mode[1] = w[1]; break;
    case 0x32: {                                                 /* SET_TILE_SIZE */
        rdp_tile *t = &r->tile[w[1] >> 24 & 7];
        t->slo = w[0] >> 12 & 0xfff;
        t->tlo = w[0] & 0xfff;
        t->shi = w[1] >> 12 & 0xfff;
        t->thi = w[1] & 0xfff;
        break;
    }
    case 0x35: set_tile(r, w); break;
    case 0x37: r->fill = w[1]; break;
    case 0x38: r->fog = w[1]; break;
    case 0x39: r->blend = w[1]; break;
    case 0x3a:
        r->prim_min_lod = w[0] >> 8 & 31;
        r->prim_lod_frac = w[0] & 0xff;
        r->prim = w[1];
        break;
    case 0x3b: r->env = w[1]; break;
    case 0x3c: r->combine[0] = w[0]; r->combine[1] = w[1]; break;
    case 0x3d:                                                   /* SET_TEXTURE_IMAGE */
        r->tex_size = w[0] >> 19 & 3;
        r->tex_width = (w[0] & 0x3ff) + 1;
        r->tex_addr = w[1] & 0xffffff;
        break;
    case 0x3e: r->z_addr = w[1] & 0xffffff; break;
    case 0x3f:                                                   /* SET_COLOR_IMAGE */
        r->color_fmt = w[0] >> 21 & 7;
        r->color_size = w[0] >> 19 & 3;
        r->color_width = (w[0] & 0x3ff) + 1;
        r->color_addr = w[1] & 0xffffff;
        break;
    default: break;                                              /* no such command */
    }
    return 0;
}

/* Now: the RSP's clock while it runs, some way behind the CPU's */
static uint64_t half_cycles(const N64 *n) { return n->rsp_running ? n->rsp.clock : n->cpu.cycles * 2; }

static unsigned command_words(uint32_t w)
{
    unsigned c = w >> 24 & 63;
    if (c >= 8 && c < 16) return 8 + (c & 4 ? 16 : 0) + (c & 2 ? 16 : 0) + (c & 1 ? 4 : 0);
    return c == 0x24 || c == 0x25 ? 4 : 2;
}

/* Run the list up to its end. shortcut: the RDP takes all of it at once, so DPC_CURRENT
 * is at the end while the console's follows; only SYNC_FULL waits for the work. */
static void run(N64 *n)
{
    rdp *r = &n->rdp;
    if (r->status & DPC_FREEZE) return;
    if (queue.n != n) rdp_flush(n);
    queue.from = later(queue.from, half_cycles(n));
    r->status |= DPC_PIPE | DPC_GCLK;                            /* until SYNC_FULL, even with nothing to run */
    while (r->current < r->end) {
        for (int i = 0; i < 2; ++i) {
            uint32_t v = 0;
            for (uint32_t b = 0; b < 4; ++b)
                v = v << 8 | (r->status & DPC_XBUS ? n->sp_mem[(r->current + b) & 0xfff] : ram8(n, r->current + b));
            r->words[r->count++] = v;
            r->current += 4;
        }
        if (r->count < command_words(r->words[0])) continue;
        elapse(r->count / 2);
        elapse(command(n, r->words));
        r->count = 0;
    }
}

uint32_t dpc_read(N64 *n, unsigned r)
{
    rdp *d = &n->rdp;
    switch (r) {
    case 0: return d->start;
    case 1: return d->end;
    case 2: return d->current;
    case 3: return d->status | DPC_READY;
    case 4: return (uint32_t)(half_cycles(n) / 3) & 0xffffff;
    default: return 0;
    }
}

void dpc_write(N64 *n, unsigned r, uint32_t v)
{
    rdp *d = &n->rdp;
    switch (r) {
    case 0:
        if (!(d->status & DPC_START_VALID)) d->start = v & 0xfffff8;
        d->status |= DPC_START_VALID;
        break;
    case 1:
        d->end = v & 0xfffff8;
        if (d->status & DPC_START_VALID) {
            d->current = d->start;
            d->status &= ~(uint32_t)DPC_START_VALID;
        }
        run(n);
        break;
    case 3:
        if (v & 1) d->status &= ~(uint32_t)DPC_XBUS;
        if (v & 2) d->status |= DPC_XBUS;
        if (v & 8) d->status |= DPC_FREEZE;
        if (v & 16) d->status &= ~(uint32_t)DPC_FLUSH;
        if (v & 32) d->status |= DPC_FLUSH;
        if (v & 4) {
            d->status &= ~(uint32_t)DPC_FREEZE;
            run(n);
        }
        break;
    }
}
