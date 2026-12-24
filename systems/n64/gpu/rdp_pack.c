/* A drawing as the words the GPU's shader reads (layout.h), its primitives sorted into tiles (rdp_pack.h). */
#include "rdp_pack.h"

#include <string.h>

#include "layout.h"
#include "n64.h"

static int32_t min(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t max(int32_t a, int32_t b) { return a > b ? a : b; }

/* What an operand of the combiner takes, for the colours or the alpha; FROM_CONST: a number of the primitive's */
static uint32_t from_of(unsigned at, bool alpha)
{
    if (at < AT(lod_frac)) return FROM_COMBINED + at / 4 + (!alpha && at % 4 == 3 ? FROM_ALPHA : 0);
    return at == AT(lod_frac) ? FROM_LOD : at == AT(noise) ? FROM_NOISE : FROM_CONST;
}

static void pack_job(uint32_t w[JOB_WORDS], const job *j, uint32_t state, unsigned scale, uint32_t span)
{
    const prim *p = &j->p;
    const modes *m = &j->m;
    const rdp *r = j->r;
    const unsigned log2 = p->rectangle ? 0 : scale;
    const int32_t head[12] = {p->xh, p->xm, p->xl, p->yh, p->dxhdy, p->dxmdy, p->dxldy, p->ym, r->sxlo, r->sylo, r->sxhi, r->syhi};
    memset(w, 0, JOB_WORDS * 4);
    memcpy(w, head, sizeof head);
    memcpy(w + JOB_C, p->c, 16 * 4);                             /* c, cdx, cde, cdy; t, tdx, tde, tdy */
    memcpy(w + JOB_T, p->t, 16 * 4);
    w[JOB_DZ] = (uint32_t)p->dz;
    w[JOB_DZ + 1] = (uint32_t)p->dz_log;
    w[JOB_DZ + 3] = j->b.seed;
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned c = 0; c < 2; ++c) w[JOB_DZ + 2] |= (uint32_t)m->blend[c][i] << (8 * c + 2 * i);
        w[JOB_FOG] |= (uint32_t)j->b.fog[i] << 8 * i;
        w[JOB_BLEND] |= (uint32_t)j->b.blend[i] << 8 * i;
    }
    for (unsigned c = m->cycle == CYCLE_2 ? 0 : 1; c < 2 && m->cycle < CYCLE_COPY; ++c) {
        for (unsigned k = 0; k < 4; ++k) {
            w[JOB_PICK + c] |= (from_of(m->pick[c][0][k], false) | from_of(m->pick[c][3][k], true) << 4) << 8 * k;
            for (unsigned i = 0; i < 4; ++i)
                if (m->pick[c][i][k] > AT(noise)) w[JOB_CONST + 16 * c + 4 * k + i] = (uint32_t)j->b.in.at[m->pick[c][i][k]];
        }
    }
    w[JOB_YL] = (uint32_t)p->yl;
    w[JOB_STATE] = state * STATE_BYTES;
    memcpy(w + JOB_CONVERT, r->convert, 4 * 4);
    const struct { bool on; uint32_t flag; } flags[] = {
        {p->flip, FLAG_FLIP}, {p->offset, FLAG_OFFSET}, {r->interlace, FLAG_INTERLACE}, {r->keep_odd, FLAG_KEEP_ODD},
        {m->perspective, FLAG_PERSPECTIVE}, {m->tlut, FLAG_TLUT}, {m->tlut_ia, FLAG_TLUT_IA}, {m->quad, FLAG_QUAD}, {m->mid, FLAG_MID},
        {m->force_blend, FLAG_FORCE_BLEND}, {m->alpha_cvg, FLAG_ALPHA_CVG}, {m->cvg_alpha, FLAG_CVG_ALPHA}, {m->color_on_cvg, FLAG_COLOR_ON_CVG},
        {m->image_read, FLAG_IMAGE_READ}, {m->z_update, FLAG_Z_UPDATE}, {m->z_compare, FLAG_Z_COMPARE}, {m->aa, FLAG_AA},
        {m->alpha_test, FLAG_ALPHA_TEST}, {m->texel0, FLAG_TEXEL0}, {m->shade, FLAG_SHADE},
    }, more[] = {
        {m->cycle == CYCLE_2, MORE_TWO}, {m->cycle == CYCLE_COPY, MORE_COPY}, {m->cycle == CYCLE_FILL, MORE_FILL},
        {m->texel1, MORE_TEXEL1}, {m->later0, MORE_LATER0}, {m->later1, MORE_LATER1}, {m->lod, MORE_LOD}, {m->noise, MORE_NOISE},
        {m->bilerp[0], MORE_BILERP0}, {m->bilerp[1], MORE_BILERP1}, {m->convert_one, MORE_CONVERT_ONE}, {m->sharpen, MORE_SHARPEN},
        {m->detail, MORE_DETAIL}, {m->tex_lod, MORE_TEX_LOD}, {m->alpha_dither, MORE_ALPHA_DITHER},
    };
    for (unsigned i = 0; i < sizeof flags / sizeof *flags; ++i) if (flags[i].on) w[JOB_FLAGS] |= flags[i].flag;
    for (unsigned i = 0; i < sizeof more / sizeof *more; ++i) if (more[i].on) w[JOB_MORE] |= more[i].flag;
    w[JOB_FLAGS] |= (uint32_t)m->z_mode << SHIFT_Z_MODE | (uint32_t)m->cvg_dest << SHIFT_CVG_DEST
                    | (uint32_t)m->rgb_dither << SHIFT_RGB_DITHER | (uint32_t)m->a_dither << SHIFT_A_DITHER;
    w[JOB_LOG2] = log2;
    w[JOB_FIRST] = (uint32_t)j->first << log2;
    w[JOB_LINES] = (uint32_t)(j->last - j->first + 1) << log2;
    w[JOB_SPAN] = span;
    w[JOB_LOD] = p->tile | p->max_level << 4 | (uint32_t)r->prim_min_lod << 8;
    w[JOB_FILL] = r->fill;
}

static void pack_state(uint8_t *to, const rdp *r)
{
    uint32_t w[8 * 8] = {0};
    for (unsigned i = 0; i < 8; ++i) {
        const rdp_tile *t = &r->tile[i];
        w[8 * i] = t->fmt | t->size << 3 | t->palette << 5;
        w[8 * i + 1] = t->addr | t->line << 16;
        w[8 * i + 2] = (uint32_t)t->clamp_s | (uint32_t)t->clamp_t << 1 | (uint32_t)t->mirror_s << 2 | (uint32_t)t->mirror_t << 3
                       | t->shift_s << 4 | t->shift_t << 8 | t->mask_s << 12 | t->mask_t << 16;
        const int32_t box[4] = {t->slo, t->shi, t->tlo, t->thi};
        memcpy(w + 8 * i + 4, box, sizeof box);
    }
    memcpy(to, r->tmem, sizeof r->tmem);
    memcpy(to + STATE_TILES, w, sizeof w);
}

/* -- which primitives a tile may hold ----------------------------------------- */

/* An edge between two heights (12.2), in pixels, a little more on both sides;
 * where the shader's 27 bits would wrap, everywhere */
static void edge(int32_t x, int32_t slope, int32_t from, int32_t top, int32_t bottom, int32_t reach[2])
{
    const int64_t a = x + (int64_t)(top - from) * slope, b = x + (int64_t)(bottom - from) * slope, lo = a < b ? a : b, hi = a < b ? b : a;
    if (lo <= -(1 << 26) || hi >= 1 << 26) {
        reach[0] = INT32_MIN;
        reach[1] = INT32_MAX;
        return;
    }
    if (lo >> 15 < reach[0]) reach[0] = (int32_t)(lo >> 15);
    if ((hi >> 15) + 1 > reach[1]) reach[1] = (int32_t)(hi >> 15) + 1;
}

/* The primitives' tiles, row by row. Returns how many ranges, or UINT32_MAX if there are too many. */
static uint32_t reaches(rdp_packer *g, const drawing *d, unsigned from, unsigned to, unsigned log2, uint32_t *entries)
{
    const int32_t side = TILE >> log2;                        /* a tile's, in the console's pixels */
    uint32_t count = 0;
    *entries = 0;
    for (unsigned i = from; i < to; ++i) {
        const job *j = &d->job[i];
        const prim *p = &j->p;
        const int32_t start = p->yh & ~3, left = j->r->sxlo >> 2, right = min(j->r->sxhi >> 2, (int32_t)j->r->color_width - 1);
        for (int32_t row = j->first / side; row <= j->last / side; ++row) {
            const int32_t top = max(row * side, j->first) * 4, bottom = min((row + 1) * side, j->last + 1) * 4;
            int32_t x[2] = {INT32_MAX, INT32_MIN};
            edge(p->xh, p->dxhdy, start, top, bottom, x);
            if (top < p->ym) edge(p->xm, p->dxmdy, start, top, min(bottom, p->ym), x);
            if (bottom > p->ym) edge(p->xl, p->dxldy, p->ym, max(top, p->ym), bottom, x);
            x[0] = max(x[0], left);
            x[1] = min(x[1], right);
            if (x[0] > x[1]) continue;
            if (count == PACK_RANGES) return UINT32_MAX;
            g->range[count++] = (rdp_range){(i - from) << 16 | (uint32_t)row, (uint32_t)(x[0] / side), (uint32_t)(x[1] / side)};
            *entries += (uint32_t)(x[1] / side - x[0] / side + 1);
        }
    }
    return count;
}

rdp_pack_result rdp_pack(rdp_packer *g, const drawing *d, unsigned from, unsigned to, unsigned log2, uint8_t *up, rdp_packed *out)
{
    const rdp *r = d->job[from].r;
    uint32_t entries, count = reaches(g, d, from, to, log2, &entries);
    if (count == UINT32_MAX || entries > PACK_ENTRIES) return PACK_TOO_MUCH;
    if (!count) return PACK_NOTHING;
    uint32_t box[4] = {UINT32_MAX, UINT32_MAX, 0, 0};            /* the tiles drawn into */
    for (uint32_t i = 0; i < count; ++i) {
        const rdp_range *k = &g->range[i];
        const uint32_t row = k->job & 0xffff;
        if (k->first < box[0]) box[0] = k->first;
        if (row < box[1]) box[1] = row;
        if (k->last + 1 > box[2]) box[2] = k->last + 1;
        if (row + 1 > box[3]) box[3] = row + 1;
    }
    const uint32_t across = box[2] - box[0], tiles = across * (box[3] - box[1]);
    if (tiles > PACK_BINS) return PACK_TOO_MUCH;

    /* the lists: counted, then filled in the jobs' order. `up` may be slow to read back. */
    uint32_t *bins = (uint32_t *)up, *at = g->at;
    memset(at, 0, (tiles + 1) * sizeof *at);
    for (uint32_t i = 0; i < count; ++i) {
        const rdp_range *k = &g->range[i];
        const uint32_t base = ((k->job & 0xffff) - box[1]) * across - box[0];
        for (uint32_t x = k->first; x <= k->last; ++x) ++at[base + x];
    }
    uint32_t next = tiles + 1;
    for (uint32_t i = 0; i <= tiles; ++i) {
        const uint32_t many = at[i];
        bins[i] = at[i] = next;
        next += many;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const rdp_range *k = &g->range[i];
        const uint32_t base = ((k->job & 0xffff) - box[1]) * across - box[0];
        for (uint32_t x = k->first; x <= k->last; ++x) bins[at[base + x]++] = k->job >> 16;
    }
    out->bins = next * 4;
    out->jobs = (to - from) * JOB_WORDS * 4;
    uint32_t *lines = (uint32_t *)(up + out->bins + out->jobs), spans = 0;
    for (unsigned i = from; i < to; ++i) {
        const job *j = &d->job[i];
        uint32_t w[JOB_WORDS];
        pack_job(w, j, (uint32_t)(j->r - r), log2, spans);
        for (uint32_t k = 0; k <= w[JOB_LINES]; ++k) lines[spans++] = (i - from) << 16 | (w[JOB_FIRST] + k);  /* one more: the last pixels may take the next line's */
        memcpy(up + out->bins + (i - from) * sizeof w, w, sizeof w);
    }
    out->lines = spans * 4;
    const uint32_t states = (uint32_t)(d->job[to - 1].r - r) + 1;
    out->states = states * STATE_BYTES;
    for (uint32_t i = 0; i < states; ++i) pack_state(up + out->bins + out->jobs + out->lines + i * STATE_BYTES, &r[i]);

    const uint32_t color = r->color_addr & (r->color_size == 3 ? ~3u : ~1u);
    out->u = (rdp_uniforms){
        .color_at = (color << 2 * log2) / 2, .depth_at = ((r->z_addr & ~1u) << 2 * log2) / 2, .width = r->color_width, .log2 = log2,
        .size = r->color_size, .format = r->color_fmt, .origin = {box[0], box[1]}, .tiles = {across, box[3] - box[1]}, .lines = spans, .color_first = color / 2,
    };
    return PACK_DONE;
}

/* As vi.c's scan_band finds the lines it needs; the same line again keeps its slot */
uint32_t vi_pack(vi_uniforms *previous, const showing *m, unsigned log2, uint32_t list[VI_WORDS], vi_uniforms *u, uint32_t *slots)
{
    const scan *c = &m->c;
    const source *from = &c->from;
    const bool repeats = c->yadd < 1024;
    *u = (vi_uniforms){
        .control = from->control, .size = from->size, .row = from->row, .step = from->step, .left = from->left, .line = (int32_t)from->line,
        .log2 = log2, .xs = c->xs, .xadd = c->xadd, .ys = c->ys, .yadd = c->yadd, .hstart = c->hstart, .first = c->first, .last = c->last,
        .count = c->count, .lines = min(c->lines, VI_ROWS), .start = m->start << log2, .width = WIDTH << log2, .height = (uint32_t)m->height << log2, .repeats = repeats,
    };
    /* Only the final scan uses the field number for noise. Until a RAM
     * write, the same parameters select the same list and filtered pixels. */
    const bool reuse = !memcmp(previous, u, sizeof *u);
    *previous = *u;
    u->field = c->field;
    if (reuse) return *slots = 0;
    uint32_t many = 0, *key = list + VI_ROWS;
    for (int y = 0; y < u->lines; ++y) {
        const int at = y * c->yadd + c->ys, line = at >> 10;
        const bool broken = repeats && y && line == (at - c->yadd) >> 10 && line != (at + c->yadd) >> 10;
        const uint32_t want[2] = {(uint32_t)line * 2, (uint32_t)line * 2 + 2 + broken};
        uint32_t slot[2];
        const bool vertical = (u->control >> 8 & 3) < 3 && (at >> 5 & 31);
        for (unsigned k = 0; k < (vertical ? 2u : 1u); ++k) {
            uint32_t i = many;
            while (i && many - i < 4 && key[i - 1] != want[k]) --i;
            if (i && many - i < 4) slot[k] = i - 1;
            else key[slot[k] = many++] = want[k];
        }
        list[y] = slot[0] << 16 | (vertical ? slot[1] : slot[0]);
    }
    *slots = many;
    return VI_ROWS + many;
}

void rdp_pack_tables(uint32_t *w)
{
    rdp_tables((int32_t *)w, (uint8_t *)(w + TABLE_DIVIDE));
    vi_gamma((uint8_t *)(w + TABLE_GAMMA));
}
