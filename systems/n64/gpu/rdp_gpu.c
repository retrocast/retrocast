/* The scaled pass on a graphics card (rdp_gpu.h): starts the shaders with what rdp_pack.c packs. */
#include "rdp_gpu.h"

#include "n64.h"
#include "n64_gpu.h"
#include "rdp_pack.h"

#define ENTRIES(X) X(spans, 2, 64, 1) X(draw, 5, TILE, TILE) X(cells, 1, 32, 1) X(filters, 2, 64, 1) X(scan, 3, 8, 8)  /* name, buffers read, a group's size */
#define EMBEDDED(name, reads, x, y) \
    extern const unsigned char rdp_##name##_spv[], rdp_##name##_dxil[], rdp_##name##_msl[]; \
    extern const unsigned rdp_##name##_spv_size, rdp_##name##_dxil_size, rdp_##name##_msl_size;
ENTRIES(EMBEDDED)
#define NUMBER(name, reads, x, y) RUN_##name,
enum { ENTRIES(NUMBER) RUNS };

typedef struct rdp_gpu {
    scaled_gpu is;
    SDL_GPUDevice *device;
    bool owned;
    unsigned log2;
    SDL_GPUComputePipeline *run[RUNS];
    SDL_GPUBuffer *ram, *spans, *jobs, *lines, *bins, *states, *tables, *cells, *list, *filtered, *picture;
    SDL_GPUTransferBuffer *upload, *cells_up, *list_up, *picture_down;
    rdp_packer packer;
    vi_uniforms previous;
} rdp_gpu;

enum { CELLS_BYTES = CELLS * CELL_WORDS * 4 };
static uint32_t picture_bytes(const rdp_gpu *g) { return 640 * 288 * 4 << 2 * g->log2; }

static SDL_GPUBuffer *buffer(SDL_GPUDevice *device, uint32_t size, SDL_GPUBufferUsageFlags usage)
{
    return SDL_CreateGPUBuffer(device, &(SDL_GPUBufferCreateInfo){.usage = usage, .size = size});
}

static SDL_GPUTransferBuffer *transfer(SDL_GPUDevice *device, uint32_t size, bool down)
{
    return SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){
        .usage = down ? SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD : SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size});
}

static void copy_up(SDL_GPUCopyPass *pass, SDL_GPUTransferBuffer *from, uint32_t offset, SDL_GPUBuffer *to, uint32_t at, uint32_t size, bool cycle)
{
    if (size) SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation){from, offset}, &(SDL_GPUBufferRegion){to, at, size}, cycle);
}

/* One shader over `out`, in a pass of its own: the next sees what it wrote */
static void run(rdp_gpu *g, SDL_GPUCommandBuffer *c, unsigned which, SDL_GPUBuffer *out, bool cycle, SDL_GPUBuffer *const reads[], unsigned count, uint32_t x, uint32_t y)
{
    SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(c, NULL, 0, &(SDL_GPUStorageBufferReadWriteBinding){.buffer = out, .cycle = cycle}, 1);
    SDL_BindGPUComputePipeline(pass, g->run[which]);
    SDL_BindGPUComputeStorageBuffers(pass, 0, reads, count);
    SDL_DispatchGPUCompute(pass, x, y, 1);
    SDL_EndGPUComputePass(pass);
}
#define READS(...) (SDL_GPUBuffer *const[]){__VA_ARGS__}, sizeof(SDL_GPUBuffer *[]){__VA_ARGS__} / sizeof(SDL_GPUBuffer *)

/* Send it and wait until it is done */
static bool finish(rdp_gpu *g, SDL_GPUCommandBuffer *c)
{
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
    const bool ok = fence && SDL_WaitForGPUFences(g->device, true, &fence, 1);
    if (fence) SDL_ReleaseGPUFence(g->device, fence);
    return ok;
}

/* -- the messages ------------------------------------------------------------ */

static bool put_cells(scaled_gpu *is, const cells *m)
{
    ((rdp_gpu *)is)->previous.lines = 0;
    rdp_gpu *g = (rdp_gpu *)is;
    uint8_t *up = SDL_MapGPUTransferBuffer(g->device, g->cells_up, true);
    if (!up) return false;
    SDL_COMPILE_TIME_ASSERT(cell, sizeof(cell) == CELL_WORDS * 4);
    memcpy(up, m->cell, m->count * sizeof(cell));
    SDL_UnmapGPUTransferBuffer(g->device, g->cells_up);
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(g->device);
    if (!c) return false;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(c);
    copy_up(copy, g->cells_up, 0, g->cells, 0, m->count * sizeof(cell), true);
    SDL_EndGPUCopyPass(copy);
    const cells_uniforms u = {.phase = m->phase, .row = m->row, .size = m->size, .count = m->count, .log2 = g->log2};
    SDL_PushGPUComputeUniformData(c, 0, &u, sizeof u);
    run(g, c, RUN_cells, g->ram, false, READS(g->cells), m->count, 1);
    return SDL_SubmitGPUCommandBuffer(c);
}

/* Jobs from..to; *ok: false if the card failed */
static rdp_pack_result draw_part(rdp_gpu *g, const drawing *d, unsigned from, unsigned to, bool *ok)
{
    *ok = false;
    uint8_t *up = SDL_MapGPUTransferBuffer(g->device, g->upload, true);
    if (!up) return PACK_DONE;
    rdp_packed p;
    const rdp_pack_result result = rdp_pack(&g->packer, d, from, to, g->log2, up, &p);
    SDL_UnmapGPUTransferBuffer(g->device, g->upload);
    *ok = true;
    if (result != PACK_DONE) return result;

    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(g->device);
    if (!c) return *ok = false, result;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(c);
    copy_up(copy, g->upload, 0, g->bins, 0, p.bins, true);
    copy_up(copy, g->upload, p.bins, g->jobs, 0, p.jobs, true);
    copy_up(copy, g->upload, p.bins + p.jobs, g->lines, 0, p.lines, true);
    copy_up(copy, g->upload, p.bins + p.jobs + p.lines, g->states, 0, p.states, true);
    SDL_EndGPUCopyPass(copy);
    SDL_PushGPUComputeUniformData(c, 0, &p.u, sizeof p.u);
    run(g, c, RUN_spans, g->spans, true, READS(g->jobs, g->lines), (p.u.lines + 63) / 64, 1);
    run(g, c, RUN_draw, g->ram, false, READS(g->jobs, g->spans, g->bins, g->states, g->tables), p.u.tiles[0], p.u.tiles[1]);
    *ok = SDL_SubmitGPUCommandBuffer(c);
    return result;
}

static bool draw(scaled_gpu *is, const drawing *d)
{
    ((rdp_gpu *)is)->previous.lines = 0;
    bool ok = true;
    for (unsigned from = 0, to; from < d->jobs && ok; from = to)
        for (to = d->jobs; draw_part((rdp_gpu *)is, d, from, to, &ok) == PACK_TOO_MUCH && ok && to > from + 1; to = from + (to - from) / 2) {}
    return ok;
}

/* shortcut: the picture comes back to the processor, for the window to send again (about 10 MB at 4x); give the window
 * the card's buffer if that ever costs too much */
static bool show(scaled_gpu *is, const showing *m, uint32_t *to)
{
    rdp_gpu *g = (rdp_gpu *)is;
    const uint32_t size = (640 * (uint32_t)m->height * 4) << 2 * g->log2;
    if (!m->c.lines) return memset(to, 0, size), true;
    uint32_t slots;
    static uint32_t words[VI_WORDS];                             /* read back while it is made: not in the upload's memory */
    vi_uniforms u;
    const uint32_t listed = vi_pack(&g->previous, m, g->log2, words, &u, &slots) * 4;
    if (listed) {
        uint32_t *list = SDL_MapGPUTransferBuffer(g->device, g->list_up, true);
        if (!list) return false;
        memcpy(list, words, listed);
        SDL_UnmapGPUTransferBuffer(g->device, g->list_up);
    }
    SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(g->device);
    if (!c) return false;
    SDL_GPUCopyPass *copy;
    if (listed) {
        copy = SDL_BeginGPUCopyPass(c);
        copy_up(copy, g->list_up, 0, g->list, 0, listed, true);
        SDL_EndGPUCopyPass(copy);
    }
    SDL_PushGPUComputeUniformData(c, 0, &u, sizeof u);
    if (slots) run(g, c, RUN_filters, g->filtered, true, READS(g->list, g->ram), ((uint32_t)u.count + 63) / 64, slots);
    run(g, c, RUN_scan, g->picture, true, READS(g->list, g->filtered, g->tables), (u.width + 7) / 8, (u.height + 7) / 8);
    copy = SDL_BeginGPUCopyPass(c);
    SDL_DownloadFromGPUBuffer(copy, &(SDL_GPUBufferRegion){g->picture, 0, size}, &(SDL_GPUTransferBufferLocation){g->picture_down, 0});
    SDL_EndGPUCopyPass(copy);
    const void *down = finish(g, c) ? SDL_MapGPUTransferBuffer(g->device, g->picture_down, false) : NULL;
    if (!down) return false;
    memcpy(to, down, size);
    SDL_UnmapGPUTransferBuffer(g->device, g->picture_down);
    return true;
}

/* -- opening ------------------------------------------------------------------ */

static void close_gpu(scaled_gpu *is)
{
    rdp_gpu *g = (rdp_gpu *)is;
    SDL_GPUBuffer *const all[] = {g->ram, g->spans, g->jobs, g->lines, g->bins, g->states, g->tables, g->cells, g->list, g->filtered, g->picture};
    SDL_GPUTransferBuffer *const transfers[] = {g->upload, g->cells_up, g->list_up, g->picture_down};
    for (unsigned i = 0; i < SDL_arraysize(all); ++i) if (all[i]) SDL_ReleaseGPUBuffer(g->device, all[i]);
    for (unsigned i = 0; i < SDL_arraysize(transfers); ++i) if (transfers[i]) SDL_ReleaseGPUTransferBuffer(g->device, transfers[i]);
    for (unsigned i = 0; i < RUNS; ++i) if (g->run[i]) SDL_ReleaseGPUComputePipeline(g->device, g->run[i]);
    if (g->owned) SDL_DestroyGPUDevice(g->device), SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_free(g);
}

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

scaled_gpu *rdp_gpu_open(SDL_GPUDevice *device, unsigned log2, bool owned)
{
    rdp_gpu *g = SDL_calloc(1, sizeof *g);
    if (!g) {
        if (owned) SDL_DestroyGPUDevice(device), SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }
    g->is = (scaled_gpu){put_cells, draw, show, close_gpu, false};
    g->device = device;
    g->owned = owned;
    g->log2 = log2;
    const SDL_GPUBufferUsageFlags in = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, out = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    /* shortcut: a whole word for 16 bits, 64 MB at 2x and 256 at 4x; pack two into 9 bytes if a card has too little memory */
    bool ok = (g->ram = buffer(device, RAM_HALVES * 4 << 2 * log2, in | out)) != NULL;
    ok = ok && (g->spans = buffer(device, pack_lines(log2) * SPAN_WORDS * 4, in | out));
    ok = ok && (g->bins = buffer(device, PACK_BINS_BYTES, in));
    ok = ok && (g->jobs = buffer(device, PACK_JOBS_BYTES, in));
    ok = ok && (g->lines = buffer(device, pack_lines(log2) * 4, in));
    ok = ok && (g->states = buffer(device, PACK_STATES_BYTES, in));
    ok = ok && (g->tables = buffer(device, TABLE_WORDS * 4, in));
    ok = ok && (g->cells = buffer(device, CELLS_BYTES, in));
    ok = ok && (g->list = buffer(device, VI_WORDS * 4, in));
    ok = ok && (g->filtered = buffer(device, VI_ROWS * 2 * VI_COUNT * 4, in | out));
    ok = ok && (g->picture = buffer(device, picture_bytes(g), in | out));
    ok = ok && (g->upload = transfer(device, pack_bytes(log2), false));
    ok = ok && (g->cells_up = transfer(device, CELLS_BYTES, false));
    ok = ok && (g->list_up = transfer(device, VI_WORDS * 4, false));
    ok = ok && (g->picture_down = transfer(device, picture_bytes(g), true));
#define OPEN(name, reads, x, y) \
    ok = ok && (g->run[RUN_##name] = pipeline(device, #name, rdp_##name##_spv, rdp_##name##_spv_size, rdp_##name##_dxil, rdp_##name##_dxil_size, \
                                              rdp_##name##_msl, rdp_##name##_msl_size, reads, x, y));
    ENTRIES(OPEN)
    /* the tables, and an empty plane: some APIs leave in a new buffer what was there */
    const uint32_t whole = RAM_HALVES * 4 << 2 * log2, piece = pack_bytes(log2) & ~3u;
    uint32_t *w = ok ? SDL_MapGPUTransferBuffer(device, g->cells_up, false) : NULL, *zero = w ? SDL_MapGPUTransferBuffer(device, g->upload, false) : NULL;
    SDL_COMPILE_TIME_ASSERT(tables, TABLE_WORDS * 4 <= CELLS_BYTES);
    if (w) rdp_pack_tables(w), SDL_UnmapGPUTransferBuffer(device, g->cells_up);
    if (zero) memset(zero, 0, piece), SDL_UnmapGPUTransferBuffer(device, g->upload);
    SDL_GPUCommandBuffer *c = zero ? SDL_AcquireGPUCommandBuffer(device) : NULL;
    if (!c) return close_gpu(&g->is), NULL;
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(c);
    copy_up(pass, g->cells_up, 0, g->tables, 0, TABLE_WORDS * 4, false);
    for (uint32_t at = 0; at < whole; at += piece) copy_up(pass, g->upload, 0, g->ram, at, SDL_min(piece, whole - at), false);
    SDL_EndGPUCopyPass(pass);
    if (!SDL_SubmitGPUCommandBuffer(c)) return close_gpu(&g->is), NULL;
    return &g->is;
}

scaled_gpu *n64_gpu(unsigned times, const char *driver)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return NULL;         /* the first game opens before the window */
    const SDL_GPUShaderFormat formats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL;
    SDL_GPUDevice *device = SDL_CreateGPUDevice(formats, false, driver);
    if (!device && driver) device = SDL_CreateGPUDevice(formats, false, NULL);  /* that API isn't here: SDL's choice, as the window's */
    if (!device) return SDL_QuitSubSystem(SDL_INIT_VIDEO), NULL;
    return rdp_gpu_open(device, times / 2, true);
}

/* -- the tests' ------------------------------------------------------------- */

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
    else {
        g->previous.lines = 0;
        copy_up(pass, t, 0, g->ram, from * 2, size, false);
    }
    SDL_EndGPUCopyPass(pass);
    const bool ok = finish(g, c) && (w || down);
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
bool rdp_gpu_put(scaled_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to) { return words((rdp_gpu *)g, p, from, to, false); }
bool rdp_gpu_get(scaled_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to) { return words((rdp_gpu *)g, p, from, to, true); }
