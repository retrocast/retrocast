/* The VI's picture: a field read from the framebuffer through the filters
 * games turn on (edges smoothed by coverage, the divot and dither filters,
 * scaling, gamma), adapted from ParaLLEl-RDP's shaders:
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
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */
#include <string.h>

#include "n64.h"
#include "pool.h"

enum { WIDTH = 640, LINE = 3200 };  /* LINE: the farthest pixel X_SCALE can reach, and its neighbours; scaled, twice what games ask for */

typedef struct pixel { uint8_t c[3], cvg; } pixel;

static int min(int a, int b) { return a < b ? a : b; }
static int max(int a, int b) { return a > b ? a : b; }

/* The image the VI reads, in RDRAM or its scaled copy (scaled.h) */
typedef struct source {
    rdp_plane from;
    uint32_t control;
    int64_t line;                                                /* the address of its first line's pixel 0, in RDRAM */
    int32_t row, step, left;                                     /* bytes from a line to the next in the image and as the VI steps; the picture's first pixel */
    unsigned size;
} source;

/* Framebuffer pixels -3 .. count+2 of a line; out points at pixel 0. */
static void fetch(const source *s, int y, int count, bool aa, pixel *out)
{
    const unsigned size = s->size, log2 = s->from.log2;
    const int64_t line = s->line + (int64_t)(y >> log2) * s->step;
    uint32_t a = (uint32_t)((line << 2 * log2) + ((int64_t)(y & ((1 << log2) - 1)) * s->row << log2) + (((int64_t)s->left << log2) - 3) * size);
    for (int x = -3; x < count + 3; ++x, a += size) {
        a &= s->from.mask;
        pixel p = {{0}, 7};
        if (a < s->from.size) {
            const uint8_t *m = s->from.ram + a;
            if (size == 4) {
                p = (pixel){{m[0], m[1], m[2]}, m[3] >> 5};
            } else {
                unsigned v = (unsigned)m[0] << 8 | m[1];
                p = (pixel){{v >> 8 & 0xf8, v >> 3 & 0xf8, v << 2 & 0xf8}, (uint8_t)((v & 1) << 2 | s->from.hidden[a >> 1])};
            }
        }
        if (!aa) p.cvg = 7;
        out[x] = p;
    }
}

/* One channel of a partly covered pixel: moved towards the second darkest
 * and second brightest of itself and its fully covered neighbours. */
static uint8_t smooth(const pixel *p, const pixel *const near[], int count, int i, bool bug)
{
    int mid = p->c[i], lo = mid, hi = mid, second_lo = mid, second_hi = mid;
    for (int k = 0; k < count; ++k) {
        if (near[k]->cvg != 7) continue;
        int c = near[k]->c[i];
        second_lo = min(second_lo, max(c, lo));
        second_hi = max(second_hi, min(c, hi));
        lo = min(c, lo);
        hi = max(c, hi);
    }
    if (bug) {
        if (mid == lo) second_lo = lo;
        if (mid == hi) second_hi = hi;
    }
    return (uint8_t)(mid + (((second_lo + second_hi - 2 * mid) * (7 - p->cvg) + 4) >> 3));
}

/* A line through the filters, pixels 0 .. count-1. broken: as the VI reads
 * it when it shows one line twice, the line itself in place of the one below.
 * repeats: whether this field has such lines. */
static void filter(const source *s, int y, int count, bool broken, bool repeats, pixel *out)
{
    uint32_t control = s->control;
    bool aa = (control >> 8 & 3) < 2, divot = control >> 4 & 1, dither = control >> 16 & 1;
    static _Thread_local pixel line[4][LINE + 6];
    pixel *up = line[0] + 3, *mid = line[1] + 3, *down = line[2] + 3, *done = line[3] + 3;
    fetch(s, y, count, aa, mid);
    if (aa || dither) {
        fetch(s, y - 1, count, aa, up);
        fetch(s, y + 1, count, aa, down);
    }
    for (int x = -1; x <= count; ++x) {
        const pixel *p = &mid[x];
        done[x] = *p;
        if (p->cvg != 7) {
            const pixel *near[6] = {&up[x - 1], &up[x + 1], &mid[x - 2], &mid[x + 2],
                                    broken ? &mid[x - 2] : &down[x - 1], broken ? &mid[x + 2] : &down[x + 1]};
            for (int i = 0; i < 3; ++i) done[x].c[i] = smooth(p, near, 6, i, repeats);
        } else if (dither) {
            const pixel *near[7] = {&up[x - 1], &up[x], &up[x + 1], &mid[x - 1], &mid[x + 1],
                                    broken ? &mid[x - 1] : &down[x - 1], broken ? &mid[x + 1] : &down[x + 1]};
            for (int i = 0; i < 3; ++i) {
                int c = p->c[i] >> 3, sum = 0;
                for (int k = 0; k < 7; ++k) sum += max(-1, min(1, (near[k]->c[i] >> 3) - c));
                if (!broken) sum += max(-1, min(1, (down[x].c[i] >> 3) - c));
                done[x].c[i] = (uint8_t)((p->c[i] & 0xf8) + sum);
            }
        }
    }
    for (int x = 0; x < count; ++x) {
        const pixel *l = &done[x - 1], *m = &done[x], *r = &done[x + 1];
        out[x] = *m;                                             /* the divot filter: the median of three where an edge passes */
        if (!divot || (l->cvg & m->cvg & r->cvg) == 7) continue;
        for (int i = 0; i < 3; ++i)
            out[x].c[i] = (uint8_t)max(min(l->c[i], m->c[i]), min(max(l->c[i], m->c[i]), r->c[i]));
    }
}

static int lerp(int a, int b, int f) { return (a + (((b - a) * f + 16) >> 5)) & 0xff; }

static unsigned root(unsigned v)
{
    unsigned r = 0;
    for (unsigned bit = 128; bit; bit >>= 1) if ((r | bit) * (r | bit) <= v) r |= bit;
    return r;
}

typedef struct scan {
    source from;
    uint32_t field;                                              /* its number: the noise */
    int width, count, lines, xs, xadd, ys, yadd, hstart, first, last;
    uint32_t *out;
} scan;
enum { BAND = 16 };                                              /* lines a thread takes at a time */

static uint8_t gamma[256 << 6];                                  /* by a channel and 6 bits of noise */

static void scan_band(void *context, unsigned band)
{
    const scan *s = context;
    const uint32_t control = s->from.control;
    const int count = s->count, yadd = s->yadd;
    const bool scale = (control >> 8 & 3) < 3, repeats = yadd < 1024;
    static _Thread_local pixel kept[3][LINE];                    /* lines filtered, by number * 2 + broken */
    int key[3] = {-1, -1, -1}, slot = 0;
    for (int y = (int)band * BAND; y < min(s->lines, ((int)band + 1) * BAND); ++y) {
        int at = y * yadd + s->ys, line = at >> 10, fy = at >> 5 & 31;
        bool broken = repeats && y && line == (at - yadd) >> 10 && line != (at + yadd) >> 10;
        int want[2] = {line * 2, line * 2 + 2 + broken};
        const pixel *row[2] = {NULL, NULL};
        for (int k = 0; k < (scale ? 2 : 1); ++k) {
            for (int i = 0; i < 3; ++i) if (key[i] == want[k]) row[k] = kept[i];
            if (row[k]) continue;
            if (row[0] == kept[slot] || (k == 0 && key[slot] == want[1])) slot = (slot + 1) % 3;
            filter(&s->from, want[k] >> 1, count, want[k] & 1, repeats, kept[slot]);
            key[slot] = want[k];
            row[k] = kept[slot];
            slot = (slot + 1) % 3;
        }
        uint32_t *out = s->out + y * s->width, noise = ((s->field + 1) * 2654435761u ^ (uint32_t)y * 2246822519u) | 1;
        for (int x = s->first; x < s->last; ++x) {
            int ax = (x - s->hstart) * s->xadd + s->xs, px = min(ax >> 10, count - 2), fx = ax >> 5 & 31;
            uint32_t rgb = 0;
            for (int i = 0; i < 3; ++i) {
                int c = row[0][px].c[i];
                if (scale) c = lerp(lerp(c, row[1][px].c[i], fy), lerp(row[0][px + 1].c[i], row[1][px + 1].c[i], fy), fx);
                int random = 0;
                if (control & 4) {                               /* gamma dither: the console's noise; ours repeats with the field */
                    noise ^= noise << 13;
                    noise ^= noise >> 17;
                    noise ^= noise << 5;
                    random = (int)(noise >> 26);
                }
                if (control & 8) c = gamma[c << 6 | random];
                else c = min(c + (random & 1), 255);
                rgb = rgb << 8 | (uint32_t)c;
            }
            out[x] = rgb;
        }
    }
}

static void show(pool *p, scan *c)
{
    c->count = min(((c->xs + (c->last - c->hstart) * c->xadd) >> 10) + 2, LINE);
    pool_run(p, scan_band, c, (unsigned)(c->lines + BAND - 1) / BAND);
}

/* A picture as a message (scaled.h) */
typedef struct showing { scan c; int start, height; } showing;       /* the scan with no lines: a blank one */

static void show_scaled(n64_scaled *s, const void *message)
{
    showing m = *(const showing *)message;
    const unsigned log2 = s->plane.log2, width = WIDTH << log2, height = (unsigned)m.height << log2;
    memset(scaled_canvas(s), 0, (size_t)width * height * sizeof(uint32_t));
    m.c.out = scaled_canvas(s) + (size_t)(m.start << log2) * width;
    if (m.c.lines) show(&scaled_pool, &m.c);
    scaled_shown(s, width, height);
}

static void send_picture(N64 *n, const scan *c, int start, int height)
{
    scaled_showing(&n->scaled);
    showing *m = scaled_room(&n->scaled, sizeof *m);
    *m = (showing){*c, start, height};
    scaled_send(&n->scaled, sizeof *m, show_scaled);
}

void vi_scanout(N64 *n)
{
    if (!gamma[sizeof gamma - 1]) for (unsigned i = 0; i < sizeof gamma; ++i) gamma[i] = (uint8_t)(root(i) << 1);
    uint32_t control = n->vi[VI_CONTROL];
    bool pal = (n->vi[VI_V_SYNC] & 0x3ff) > 550;
    int height = pal ? 288 : 240, left = pal ? 128 : 108, top = pal ? 44 : 34;
    n->width = WIDTH;
    n->height = (unsigned)height;
    memset(n->picture, 0, (size_t)(WIDTH * height) * sizeof *n->picture);

    int xs = (int)(n->vi[VI_X_SCALE] >> 16 & 0xfff), xadd = (int)(n->vi[VI_X_SCALE] & 0xfff);
    int ys = (int)(n->vi[VI_Y_SCALE] >> 16 & 0xfff), yadd = (int)(n->vi[VI_Y_SCALE] & 0xfff);
    int hstart = (int)(n->vi[VI_H_START] >> 16 & 0x3ff) - left, hend = (int)(n->vi[VI_H_START] & 0x3ff) - left;
    int vstart = (int)(n->vi[VI_V_START] >> 16 & 0x3ff), vend = min((int)(n->vi[VI_V_START] & 0x3ff), (top + 2 * height) | 1);
    int lines = (vend - vstart) >> 1;
    vstart = (vstart - top) / 2;
    if (vstart < 0) {
        ys -= yadd * vstart;
        vstart = 0;
    }
    lines = min(lines, height - vstart);
    int first = hstart + 8, last = hend - 7;                     /* a window inside the screen loses its edges */
    if (hstart < 0) {
        xs -= xadd * hstart;
        first = hstart = 0;
    }
    if (hend > WIDTH) last = hend = WIDTH;
    if (!(control & 2) || !(n->vi[VI_ORIGIN] & 0xffffff) || first >= last || lines <= 0) {
        if (n->scaled.on) send_picture(n, &(scan){0}, 0, height);
        return;
    }

    const unsigned size = (control & 3) == 3 ? 4 : 2;
    const int32_t step = (int32_t)(n->vi[VI_WIDTH] & 0xfff) * (int32_t)size;
    const uint32_t origin = n->vi[VI_ORIGIN] & 0xffffff & ~(size - 1);
    scan c = {{{n->rdram, n->hidden, 0xffffff, N64_RDRAM, 0}, control, origin, step, step, 0, size}, (uint32_t)n->frames, WIDTH, 0, lines, xs, xadd, ys, yadd,
              hstart, first, last, n->picture + vstart * WIDTH};
    show(&machine_pool, &c);
    if (!n->scaled.on) return;

    /* the same from the scaled copy: 2^log2 times the dots and lines, at the same steps */
    const unsigned log2 = n->scaled.plane.log2;
    const uint32_t end = origin + (uint32_t)(((ys + lines * yadd) >> 10) + 2) * (uint32_t)step;
    uint32_t base, row;
    if (!scaled_rows(n, origin + (end - origin) / 2, size, &base, &row) || !step || (uint32_t)step % row) {  /* not drawn by the RDP, or for other rows */
        base = origin;
        row = step ? (uint32_t)step : 1024 * size;
    }
    scaled_sync(n, origin, end, base, row, size);
    c.from.from = n->scaled.plane;
    c.from.row = (int32_t)row;
    c.from.left = (int32_t)((origin + row - base % row) % row / size);
    c.from.line = (int64_t)origin - c.from.left * (int32_t)size;
    c.width <<= log2, c.lines <<= log2, c.hstart <<= log2, c.first <<= log2, c.last <<= log2;
    c.xs <<= log2, c.ys <<= log2;
    send_picture(n, &c, vstart, height);
}
