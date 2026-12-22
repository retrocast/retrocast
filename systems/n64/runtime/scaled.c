/* The scaled copy of RDRAM (scaled.h). Whatever writes to RDRAM, the RDP
 * aside, is found by comparison: no one has to say so, and a loaded state
 * needs nothing. Such pixels appear at the console's resolution. */
#include "scaled.h"

#include <stdlib.h>
#include <string.h>

#include "n64.h"

enum { CELL = 64 };                                              /* bytes with one layout: images start at such an address */

static uint32_t layout_of(uint32_t base, uint32_t row, unsigned size) { return row << 16 | (base % row) << 2 | size >> 1; }

bool n64_scale(N64 *n, unsigned times)
{
    n64_scaled *s = &n->scaled;
    free(s->plane.ram);
    free(s->plane.hidden);
    free(s->copy);
    free(s->layout);
    free(s->picture);
    memset(s, 0, sizeof *s);
    if (!times) return true;
    const unsigned log2 = times / 2;
    const uint32_t size = (uint32_t)N64_RDRAM << 2 * log2;
    s->plane = (rdp_plane){calloc(1, size), calloc(1, size / 2), UINT32_MAX, size, log2};
    s->copy = calloc(1, N64_RDRAM);
    s->layout = calloc(N64_RDRAM / CELL, sizeof *s->layout);
    s->picture = calloc((size_t)(640 * 288) << 2 * log2, sizeof *s->picture);
    s->least = 256;
    s->on = s->plane.ram && s->plane.hidden && s->copy && s->layout && s->picture;
    return s->on || (n64_scale(n, 0), false);
}

/* A pixel of RDRAM over its square of the plane */
static void put(N64 *n, uint32_t a, uint32_t phase, uint32_t row, unsigned size)
{
    const rdp_plane *p = &n->scaled.plane;
    const uint32_t x = (a + row - phase) % row;                  /* in bytes */
    if (x > a) return;                                           /* a line that starts before RDRAM */
    for (uint32_t v = 0; v < 1u << p->log2; ++v) {
        uint32_t to = ((a - x) << 2 * p->log2) + (v * row << p->log2) + (x << p->log2);
        for (uint32_t u = 0; u < 1u << p->log2; ++u, to += size) {
            if (to + size > p->size) return;                     /* a line that ends after it */
            memcpy(p->ram + to, n->rdram + a, size);
            memcpy(p->hidden + to / 2, n->hidden + a / 2, size / 2);
        }
    }
}

void scaled_sync(N64 *n, uint32_t from, uint32_t to, uint32_t base, uint32_t row, unsigned size)
{
    n64_scaled *s = &n->scaled;
    if (to > N64_RDRAM) to = N64_RDRAM;
    if (from >= to || !row) return;
    const uint32_t layout = layout_of(base, row, size), phase = base % row;
    for (uint32_t cell = from / CELL; cell <= (to - 1) / CELL; ++cell) {
        const uint32_t at = cell * CELL;
        const bool other = s->layout[cell] != layout;
        if (!other && !memcmp(s->copy + at, n->rdram + at, CELL)) continue;
        for (uint32_t a = at; a < at + CELL; a += size)
            if (other || memcmp(s->copy + a, n->rdram + a, size)) put(n, a, phase, row, size);
        memcpy(s->copy + at, n->rdram + at, CELL);
        s->layout[cell] = layout;
    }
}

void scaled_drawn(N64 *n, uint32_t from, uint32_t to)
{
    if (from < to) memcpy(n->scaled.copy + from, n->rdram + from, to - from);
}

bool scaled_rows(const N64 *n, uint32_t address, unsigned size, uint32_t *base, uint32_t *row)
{
    const uint32_t layout = address < N64_RDRAM ? n->scaled.layout[address / CELL] : 0;
    *row = layout >> 16;
    *base = layout >> 2 & 0x3fff;
    return layout && (layout & 3) == size >> 1;
}
