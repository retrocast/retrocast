/* The scaled pass on the GPU (rdp_gpu.h): packs a drawing into the words the
 * shader reads (layout.h), sorts its primitives into tiles and starts it. */
#include "rdp_gpu.h"

#include <string.h>

#include "layout.h"
#include "n64.h"

enum { BINS = 1280 * 1024 / (TILE * TILE), ENTRIES = 1 << 20, RANGES = 1 << 17 };  /* a drawing past these is drawn in parts */

extern const unsigned char rdp_spans_spv[], rdp_spans_dxil[], rdp_spans_msl[], rdp_draw_spv[], rdp_draw_dxil[], rdp_draw_msl[];
extern const unsigned rdp_spans_spv_size, rdp_spans_dxil_size, rdp_spans_msl_size, rdp_draw_spv_size, rdp_draw_dxil_size, rdp_draw_msl_size;

typedef struct context {                                         /* the shader's cbuffer */
    uint32_t color_at, depth_at, width, log2, size, format, origin[2], tiles[2], lines, unused;
} context;

typedef struct range { uint32_t job, first, last; } range;       /* a primitive in one row of tiles */

struct rdp_gpu {
    SDL_GPUDevice *device;
    SDL_GPUComputePipeline *make_spans, *draw;
    SDL_GPUBuffer *ram, *spans, *jobs, *lines, *bins, *tmem, *tables;
    SDL_GPUTransferBuffer *upload;
    unsigned log2;
    uint32_t at[BINS + 1];
    range range[RANGES];
};

enum { JOBS_BYTES = JOBS * JOB_WORDS * 4, TMEM_BYTES = STATES * 4096, BINS_BYTES = (BINS + 1 + ENTRIES) * 4 };
static uint32_t lines_bytes(const rdp_gpu *g) { return (uint32_t)LINES * 4 << g->log2; }

static SDL_GPUBuffer *buffer(SDL_GPUDevice *device, uint32_t size, SDL_GPUBufferUsageFlags usage)
{
    return SDL_CreateGPUBuffer(device, &(SDL_GPUBufferCreateInfo){.usage = usage, .size = size});
}

static SDL_GPUTransferBuffer *transfer(SDL_GPUDevice *device, uint32_t size, bool down)
{
    return SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){
        .usage = down ? SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD : SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size});
}

#define PIPELINE(device, name, entry, reads, x, y) pipeline(device, entry, name##_spv, name##_spv_size, name##_dxil, name##_dxil_size, name##_msl, name##_msl_size, reads, x, y)
static SDL_GPUComputePipeline *pipeline(SDL_GPUDevice *device, const char *entry, const unsigned char *spv, unsigned spv_size, const unsigned char *dxil, unsigned dxil_size,
                                        const unsigned char *msl, unsigned msl_size, unsigned reads, unsigned x, unsigned y)
{
    SDL_GPUComputePipelineCreateInfo info = {.entrypoint = entry, .num_readonly_storage_buffers = reads, .num_readwrite_storage_buffers = 1,
                                             .num_uniform_buffers = 1, .threadcount_x = x, .threadcount_y = y, .threadcount_z = 1};
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) info.format = SDL_GPU_SHADERFORMAT_SPIRV, info.code = spv, info.code_size = spv_size;
    else if (formats & SDL_GPU_SHADERFORMAT_DXIL) info.format = SDL_GPU_SHADERFORMAT_DXIL, info.code = dxil, info.code_size = dxil_size;
    else info.format = SDL_GPU_SHADERFORMAT_MSL, info.code = msl, info.code_size = msl_size;
    return SDL_CreateGPUComputePipeline(device, &info);
}

static void copy_up(SDL_GPUCopyPass *pass, SDL_GPUTransferBuffer *from, uint32_t offset, SDL_GPUBuffer *to, uint32_t at, uint32_t size, bool cycle)
{
    if (size) SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){from, offset}, &(SDL_GPUBufferRegion){to, at, size}, cycle);
}

/* RDRAM's words as the shader has them: 16 bits and their ninth bits above */
static bool words(rdp_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to, bool down)
{
    const uint32_t size = (to - from) * 2;
    SDL_GPUTransferBuffer *t = transfer(g->device, size, down);
    if (!t) return false;
    uint32_t *w = down ? NULL : SDL_MapGPUTransferBuffer(g->device, t, false);
    if (w) {
        for (uint32_t a = from; a < to; a += 2) *w++ = (uint32_t)p->ram[a] << 8 | p->ram[a + 1] | (uint32_t)p->hidden[a / 2] << 16;
        SDL_UnmapGPUTransferBuffer(g->device, t);
    }
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(g->device);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    if (down) SDL_DownloadFromGPUBuffer(pass, &(SDL_GPUBufferRegion){g->ram, from * 2, size}, &(SDL_GPUTransferBufferLocation){t, 0});
    else copy_up(pass, t, 0, g->ram, from * 2, size, false);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
    bool ok = fence && (w || down) && SDL_WaitForGPUFences(g->device, true, &fence, 1);
    if (fence) SDL_ReleaseGPUFence(g->device, fence);
    const uint32_t *r = ok && down ? SDL_MapGPUTransferBuffer(g->device, t, false) : NULL;
    if (r) {
        for (uint32_t a = from; a < to; a += 2, ++r) {
            p->ram[a] = (uint8_t)(*r >> 8);
            p->ram[a + 1] = (uint8_t)*r;
            p->hidden[a / 2] = (uint8_t)(*r >> 16);
        }
        SDL_UnmapGPUTransferBuffer(g->device, t);
    }
    SDL_ReleaseGPUTransferBuffer(g->device, t);
    return ok && (r || !down);
}
bool rdp_gpu_put(rdp_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to) { return words(g, p, from, to, false); }
bool rdp_gpu_get(rdp_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to) { return words(g, p, from, to, true); }

rdp_gpu *rdp_gpu_open(SDL_GPUDevice *device, unsigned log2)
{
    rdp_gpu *g = SDL_calloc(1, sizeof *g);
    if (!g) return NULL;
    g->device = device;
    g->log2 = log2;
    const SDL_GPUBufferUsageFlags in = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, out = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    /* shortcut: a whole word for 16 bits, 64 MB at 2x and 256 at 4x; pack two into 9 bytes if a GPU has too little memory */
    g->ram = buffer(device, (uint32_t)RAM_HALVES * 4 << 2 * log2, in | out);
    g->spans = buffer(device, ((uint32_t)LINES * SPAN_WORDS * 4) << log2, in | out);
    g->jobs = buffer(device, JOBS_BYTES, in);
    g->lines = buffer(device, lines_bytes(g), in);
    g->bins = buffer(device, BINS_BYTES, in);
    g->tmem = buffer(device, TMEM_BYTES, in);
    g->tables = buffer(device, TABLE_WORDS * 4, in);
    g->upload = transfer(device, JOBS_BYTES + lines_bytes(g) + BINS_BYTES + TMEM_BYTES, false);
    g->make_spans = PIPELINE(device, rdp_spans, "spans", 2, 64, 1);
    g->draw = PIPELINE(device, rdp_draw, "draw", 5, TILE, TILE);
    SDL_GPUTransferBuffer *t = transfer(device, TABLE_WORDS * 4, false);
    uint32_t *w = t ? SDL_MapGPUTransferBuffer(device, t, false) : NULL;
    if (w) {
        rdp_tables((int32_t *)w, (uint8_t *)(w + TABLE_DIVIDE));
        SDL_UnmapGPUTransferBuffer(device, t);
    }
    if (!g->ram || !g->spans || !g->jobs || !g->lines || !g->bins || !g->tmem || !g->tables || !g->upload || !g->make_spans || !g->draw || !w) {
        if (t) SDL_ReleaseGPUTransferBuffer(device, t);
        rdp_gpu_close(g);
        return NULL;
    }
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    copy_up(pass, t, 0, g->tables, 0, TABLE_WORDS * 4, false);
    SDL_EndGPUCopyPass(pass);
    SDL_SubmitGPUCommandBuffer(c);
    SDL_ReleaseGPUTransferBuffer(device, t);
    return g;
}

void rdp_gpu_close(rdp_gpu *g)
{
    if (!g) return;
    SDL_GPUBuffer *const all[] = {g->ram, g->spans, g->jobs, g->lines, g->bins, g->tmem, g->tables};
    for (unsigned i = 0; i < SDL_arraysize(all); ++i) if (all[i]) SDL_ReleaseGPUBuffer(g->device, all[i]);
    if (g->upload) SDL_ReleaseGPUTransferBuffer(g->device, g->upload);
    if (g->make_spans) SDL_ReleaseGPUComputePipeline(g->device, g->make_spans);
    if (g->draw) SDL_ReleaseGPUComputePipeline(g->device, g->draw);
    SDL_free(g);
}

/* One cycle, one texture without mipmaps, no noise */
bool rdp_gpu_takes(const job *j)
{
    const modes *m = &j->m;
    return m->cycle == CYCLE_1 && j->r->color_size >= 2 && !m->lod && !m->texel1 && !m->later0 && !m->later1 && !m->noise
           && (!m->texel0 || (m->bilerp[0] && (j->r->tile[j->p.tile].fmt != FMT_YUV || m->tlut)));
}

/* -- packing ------------------------------------------------------------------ */

static int32_t sext9(int32_t v) { return (int32_t)((uint32_t)v << 23) >> 23; }

static void pack(uint32_t *w, const job *j, uint32_t state, unsigned scale, uint32_t span)
{
    const prim *p = &j->p;
    const modes *m = &j->m;
    const rdp *r = j->r;
    const rdp_tile *t = &r->tile[p->tile];
    const unsigned log2 = p->rectangle ? 0 : scale;
    const int32_t head[12] = {p->xh, p->xm, p->xl, p->yh, p->dxhdy, p->dxmdy, p->dxldy, p->ym, r->sxlo, r->sylo, r->sxhi, r->syhi};
    memset(w, 0, JOB_WORDS * 4);
    memcpy(w, head, sizeof head);
    memcpy(w + JOB_C, p->c, 16 * 4);                             /* c, cdx, cde, cdy; t, tdx, tde, tdy */
    memcpy(w + JOB_T, p->t, 16 * 4);
    w[JOB_DZ] = (uint32_t)p->dz;
    w[JOB_DZ + 1] = (uint32_t)p->dz_log;
    for (unsigned i = 0; i < 4; ++i) {
        w[JOB_DZ + 2] |= (uint32_t)m->blend[0][i] << 8 * i;
        w[JOB_FOG] |= (uint32_t)j->b.fog[i] << 8 * i;
        w[JOB_BLEND] |= (uint32_t)j->b.blend[i] << 8 * i;
    }
    w[JOB_DZ + 3] = (uint32_t)j->b.blend[3];
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned k = 0; k < 4; ++k) {
            const unsigned at = m->pick[1][i][k];
            const uint32_t from = at >= AT(texel0) && at < AT(texel0) + 4 ? at - AT(texel0) : at >= AT(shade) && at < AT(shade) + 4 ? at - AT(shade) + 4 : 255;
            w[JOB_PICK + i] |= from << 8 * k;
            if (from == 255) w[JOB_CONST + 4 * k + i] = (uint32_t)(k == 2 ? sext9(j->b.in.at[at]) : sext9(j->b.in.at[at] - 0x80) + 0x80);
        }
    }
    w[JOB_TILE] = t->fmt | t->size << 3 | t->palette << 5;
    w[JOB_TILE + 1] = t->addr | t->line << 16;
    w[JOB_TILE + 2] = (uint32_t)t->clamp_s | (uint32_t)t->clamp_t << 1 | (uint32_t)t->mirror_s << 2 | (uint32_t)t->mirror_t << 3
                      | t->shift_s << 4 | t->shift_t << 8 | t->mask_s << 12 | t->mask_t << 16;
    w[JOB_TILE + 3] = state * sizeof r->tmem;
    memcpy(w + JOB_TILE + 4, &t->slo, 4 * 4);                    /* shi, tlo, thi */
    w[JOB_YL] = (uint32_t)p->yl;
    const struct { bool on; uint32_t flag; } flags[] = {
        {p->flip, FLAG_FLIP}, {p->offset, FLAG_OFFSET}, {r->interlace, FLAG_INTERLACE}, {r->keep_odd, FLAG_KEEP_ODD},
        {m->perspective, FLAG_PERSPECTIVE}, {m->tlut, FLAG_TLUT}, {m->tlut_ia, FLAG_TLUT_IA}, {m->quad, FLAG_QUAD}, {m->mid, FLAG_MID},
        {m->force_blend, FLAG_FORCE_BLEND}, {m->alpha_cvg, FLAG_ALPHA_CVG}, {m->cvg_alpha, FLAG_CVG_ALPHA}, {m->color_on_cvg, FLAG_COLOR_ON_CVG},
        {m->image_read, FLAG_IMAGE_READ}, {m->z_update, FLAG_Z_UPDATE}, {m->z_compare, FLAG_Z_COMPARE}, {m->aa, FLAG_AA},
        {m->alpha_test, FLAG_ALPHA_TEST}, {m->texel0, FLAG_TEXEL}, {m->shade, FLAG_SHADE},
    };
    for (unsigned i = 0; i < SDL_arraysize(flags); ++i) if (flags[i].on) w[JOB_FLAGS] |= flags[i].flag;
    w[JOB_FLAGS] |= (uint32_t)m->z_mode << SHIFT_Z_MODE | (uint32_t)m->cvg_dest << SHIFT_CVG_DEST
                    | (uint32_t)m->rgb_dither << SHIFT_RGB_DITHER | (uint32_t)m->a_dither << SHIFT_A_DITHER;
    w[JOB_LOG2] = log2;
    w[JOB_FIRST] = (uint32_t)j->first << log2;
    w[JOB_LINES] = (uint32_t)(j->last - j->first + 1) << log2;
    w[JOB_SPAN] = span;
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
static uint32_t reaches(rdp_gpu *g, const drawing *d, unsigned from, unsigned to, uint32_t *entries)
{
    const int32_t side = TILE >> g->log2;                        /* a tile's, in the console's pixels */
    uint32_t count = 0;
    *entries = 0;
    for (unsigned i = from; i < to; ++i) {
        const job *j = &d->job[i];
        const prim *p = &j->p;
        const int32_t start = p->yh & ~3, left = j->r->sxlo >> 2, right = SDL_min(j->r->sxhi >> 2, (int32_t)j->r->color_width - 1);
        for (int32_t row = j->first / side; row <= j->last / side; ++row) {
            const int32_t top = SDL_max(row * side, j->first) * 4, bottom = SDL_min((row + 1) * side, j->last + 1) * 4;
            int32_t x[2] = {INT32_MAX, INT32_MIN};
            edge(p->xh, p->dxhdy, start, top, bottom, x);
            if (top < p->ym) edge(p->xm, p->dxmdy, start, top, SDL_min(bottom, p->ym), x);
            if (bottom > p->ym) edge(p->xl, p->dxldy, p->ym, SDL_max(top, p->ym), bottom, x);
            x[0] = SDL_max(x[0], left);
            x[1] = SDL_min(x[1], right);
            if (x[0] > x[1]) continue;
            if (count == RANGES) return UINT32_MAX;
            g->range[count++] = (range){(i - from) << 16 | (uint32_t)row, (uint32_t)(x[0] / side), (uint32_t)(x[1] / side)};
            *entries += (uint32_t)(x[1] / side - x[0] / side + 1);
        }
    }
    return count;
}

/* Jobs from..to; false if they are too many for one */
static bool draw_part(rdp_gpu *g, const drawing *d, unsigned from, unsigned to, bool *ok)
{
    const rdp *r = d->job[from].r;
    uint32_t entries, count = reaches(g, d, from, to, &entries);
    if (count == UINT32_MAX || entries > ENTRIES) return false;
    if (!count) return true;
    uint32_t box[4] = {UINT32_MAX, UINT32_MAX, 0, 0};            /* the tiles drawn into */
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t row = g->range[i].job & 0xffff;
        box[0] = SDL_min(box[0], g->range[i].first);
        box[1] = SDL_min(box[1], row);
        box[2] = SDL_max(box[2], g->range[i].last + 1);
        box[3] = SDL_max(box[3], row + 1);
    }
    const uint32_t across = box[2] - box[0], tiles = across * (box[3] - box[1]);
    if (tiles > BINS) return false;

    uint8_t *up = SDL_MapGPUTransferBuffer(g->device, g->upload, true);
    if (!up) return *ok = false, true;
    uint32_t *bins = (uint32_t *)up, *at = g->at;                /* the lists: counted, then filled in the jobs' order */
    memset(at, 0, (tiles + 1) * sizeof *at);
    for (uint32_t i = 0; i < count; ++i) {
        const range *k = &g->range[i];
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
        const range *k = &g->range[i];
        const uint32_t base = ((k->job & 0xffff) - box[1]) * across - box[0];
        for (uint32_t x = k->first; x <= k->last; ++x) bins[at[base + x]++] = k->job >> 16;
    }
    const uint32_t jobs_at = next * 4, lines_at = jobs_at + (to - from) * JOB_WORDS * 4;
    uint32_t *lines = (uint32_t *)(up + lines_at), spans = 0;
    for (unsigned i = from; i < to; ++i) {
        const job *j = &d->job[i];
        uint32_t w[JOB_WORDS];                                   /* the upload's memory is slow to read back */
        pack(w, j, (uint32_t)(j->r - r), g->log2, spans);
        for (uint32_t k = 0; k < w[JOB_LINES]; ++k) lines[spans++] = (i - from) << 16 | (w[JOB_FIRST] + k);
        memcpy(up + jobs_at + (i - from) * sizeof w, w, sizeof w);
    }
    const uint32_t tmem_at = lines_at + spans * 4, states = (uint32_t)(d->job[to - 1].r - r) + 1;
    for (uint32_t i = 0; i < states; ++i) memcpy(up + tmem_at + i * sizeof r->tmem, r[i].tmem, sizeof r->tmem);
    SDL_UnmapGPUTransferBuffer(g->device, g->upload);

    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(g->device);
    if (!c) return *ok = false, true;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(c);
    copy_up(copy, g->upload, 0, g->bins, 0, next * 4, true);
    copy_up(copy, g->upload, jobs_at, g->jobs, 0, lines_at - jobs_at, true);
    copy_up(copy, g->upload, lines_at, g->lines, 0, spans * 4, true);
    copy_up(copy, g->upload, tmem_at, g->tmem, 0, states * (uint32_t)sizeof r->tmem, true);
    SDL_EndGPUCopyPass(copy);
    const bool wide = r->color_size == 3;
    const context u = {
        .color_at = ((r->color_addr & (wide ? ~3u : ~1u)) << 2 * g->log2) / 2, .depth_at = ((r->z_addr & ~1u) << 2 * g->log2) / 2,
        .width = r->color_width, .log2 = g->log2, .size = r->color_size, .format = r->color_fmt,
        .origin = {box[0], box[1]}, .tiles = {across, box[3] - box[1]}, .lines = spans,
    };
    SDL_PushGPUComputeUniformData(c, 0, &u, sizeof u);
    SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(c, NULL, 0, &(SDL_GPUStorageBufferReadWriteBinding){.buffer = g->spans, .cycle = true}, 1);
    SDL_BindGPUComputePipeline(pass, g->make_spans);
    SDL_BindGPUComputeStorageBuffers(pass, 0, (SDL_GPUBuffer *[]){g->jobs, g->lines}, 2);
    SDL_DispatchGPUCompute(pass, (spans + 63) / 64, 1, 1);
    SDL_EndGPUComputePass(pass);
    pass = SDL_BeginGPUComputePass(c, NULL, 0, &(SDL_GPUStorageBufferReadWriteBinding){.buffer = g->ram}, 1);
    SDL_BindGPUComputePipeline(pass, g->draw);
    SDL_BindGPUComputeStorageBuffers(pass, 0, (SDL_GPUBuffer *[]){g->jobs, g->spans, g->bins, g->tmem, g->tables}, 5);
    SDL_DispatchGPUCompute(pass, across, box[3] - box[1], 1);
    SDL_EndGPUComputePass(pass);
    *ok &= SDL_SubmitGPUCommandBuffer(c);
    return true;
}

bool rdp_gpu_draw(rdp_gpu *g, const drawing *d)
{
    bool ok = true;
    for (unsigned from = 0, to; from < d->jobs && ok; from = to)
        for (to = d->jobs; !draw_part(g, d, from, to, &ok) && to > from + 1; to = from + (to - from) / 2) {}
    return ok;
}
