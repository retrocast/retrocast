/* The scaled pass on a graphics card in the browser page: rdp_gpu.c's part, with WebGPU (rdp_web.js). */
#include <emscripten.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "n64_gpu.h"
#include "rdp_pack.h"

typedef struct rdp_web {
    scaled_gpu is;
    unsigned log2;
    uint8_t *up;
    rdp_packer packer;
    vi_uniforms previous;
} rdp_web;

EM_JS(int, card_open, (unsigned log2, const uint32_t *sizes, const uint32_t *tables), { return Module.card.open(log2, sizes, tables); })
EM_JS(int, card_cells, (const void *uniforms, const void *cells, uint32_t size, uint32_t count), { return Module.card.cells(uniforms, cells, size, count); })
EM_JS(int, card_draw, (const void *uniforms, const void *up, uint32_t bins, uint32_t jobs, uint32_t lines, uint32_t states, uint32_t spans, uint32_t x, uint32_t y),
      { return Module.card.draw(uniforms, up, [bins, jobs, lines, states], spans, x, y); })
EM_JS(int, card_show, (const void *uniforms, const void *list, uint32_t size, uint32_t filters, uint32_t slots, uint32_t width, uint32_t height),
      { return Module.card.show(uniforms, list, size, filters, slots, width, height); })
EM_JS(void, card_close, (void), { Module.card.close(); })

static bool put_cells(scaled_gpu *is, const cells *m)
{
    ((rdp_web *)is)->previous.lines = 0;
    const cells_uniforms u = {.phase = m->phase, .row = m->row, .size = m->size, .count = m->count, .log2 = ((rdp_web *)is)->log2};
    return card_cells(&u, m->cell, m->count * (uint32_t)sizeof(cell), m->count);
}

static rdp_pack_result draw_part(rdp_web *g, const drawing *d, unsigned from, unsigned to, bool *ok)
{
    rdp_packed p;
    const rdp_pack_result result = rdp_pack(&g->packer, d, from, to, g->log2, g->up, &p);
    if (result == PACK_DONE) *ok = card_draw(&p.u, g->up, p.bins, p.jobs, p.lines, p.states, (p.u.lines + 63) / 64, p.u.tiles[0], p.u.tiles[1]);
    return result;
}

static bool draw(scaled_gpu *is, const drawing *d)
{
    ((rdp_web *)is)->previous.lines = 0;
    bool ok = true;
    for (unsigned from = 0, to; from < d->jobs && ok; from = to)
        for (to = d->jobs; draw_part((rdp_web *)is, d, from, to, &ok) == PACK_TOO_MUCH && to > from + 1; to = from + (to - from) / 2) {}
    return ok;
}

static bool show(scaled_gpu *is, const showing *m, uint32_t *to)
{
    (void)to;                                                    /* the page has the picture: `shows` */
    const unsigned log2 = ((rdp_web *)is)->log2;
    static uint32_t list[VI_WORDS];
    vi_uniforms u;
    uint32_t slots;
    if (!m->c.lines) return card_show(NULL, NULL, 0, 0, 0, WIDTH << log2, (uint32_t)m->height << log2);
    const uint32_t listed = vi_pack(&((rdp_web *)is)->previous, m, log2, list, &u, &slots) * 4;
    return card_show(&u, list, listed, ((uint32_t)u.count + 63) / 64, slots, u.width, u.height);
}

static void close_card(scaled_gpu *is)
{
    card_close();
    free(((rdp_web *)is)->up);
    free(is);
}

scaled_gpu *n64_gpu(unsigned times, const char *driver)
{
    (void)driver;
    const unsigned log2 = times / 2;
    const uint32_t sizes[] = {RAM_HALVES * 4 << 2 * log2, pack_lines(log2) * SPAN_WORDS * 4, PACK_BINS_BYTES, PACK_JOBS_BYTES, pack_lines(log2) * 4, PACK_STATES_BYTES,
                              TABLE_WORDS * 4, CELLS * CELL_WORDS * 4, VI_WORDS * 4, VI_ROWS * 2 * VI_COUNT * 4, 640 * 288 * 4 << 2 * log2};
    rdp_web *g = calloc(1, sizeof *g);
    uint32_t *tables = malloc(TABLE_WORDS * 4);
    if (g) *g = (rdp_web){.is = {put_cells, draw, show, close_card, true}, .log2 = log2, .up = malloc(pack_bytes(log2))};
    if (tables) rdp_pack_tables(tables);
    const bool ok = g && g->up && tables && card_open(log2, sizes, tables);
    free(tables);
    if (ok) return &g->is;
    if (g) free(g->up);
    free(g);
    return NULL;
}
