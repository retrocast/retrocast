/* Fast graphics (hle.h) with SDL's GPU API: what web/hle_web.js does with WebGL 2, for the window. hle.hlsl has its shaders.
 * An image's first row is its texture's. */
#include "hle_gpu.h"

#include <stddef.h>
#include <SDL3/SDL.h>

#define ENTRIES(X) X(corner) X(place) X(pixel) X(paint) X(plain) X(shown) X(deep)
#define EMBEDDED(name) \
    extern const unsigned char hle_##name##_spv[], hle_##name##_dxil[], hle_##name##_msl[]; \
    extern const unsigned hle_##name##_spv_size, hle_##name##_dxil_size, hle_##name##_msl_size;
ENTRIES(EMBEDDED)
#define NUMBER(name) SHADER_##name,
enum { ENTRIES(NUMBER) SHADERS };

/* Pipelines: PIXELS + HLE_Z_...'s bits + BLENDS; DECALS the same, after MARK */
enum { BLENDS = 16, PIXELS = 0, DECALS = 32, MARK = 64, PAINT, FILL_COLOR, FILL_DEPTH, SHOW, DEEP, PIPELINES };
/* hle.hlsl's `w`: a combiner's step has 27 vectors, three for each of its inputs' colour and alpha, and three for a colour made of an alpha */
enum { STEP = 27, BLEND = 2 * STEP, FLAGS = BLEND + 6, WEIGHTS = FLAGS + 4 };
enum { STAGING = 16 << 20, VERTEX_BYTES = (3 << 13) * sizeof(hle_vertex), DEPTHS = 2 * HLE_IMAGES };
enum { BLOCK_BYTES = 1 << 18, EMPTY_BLOCKS = 64 };

typedef struct depths { SDL_GPUTexture *texture; unsigned width, height, last; } depths;  /* last: the number of the last decal, in its stencil */
typedef struct image { SDL_GPUTexture *texture; unsigned width, height, version; depths *depth; } image;
/* Textures of one size, up to 64: with Direct3D 12 it takes 0.3 ms to make one, and a scene may bring a hundred */
typedef struct block { SDL_GPUTexture *texture; unsigned width, height, levels, layers; uint64_t used; } block;
typedef struct texture { block *in; unsigned layer; } texture;
typedef struct pipe { float w[WEIGHTS][4]; bool blends, second, lod; } pipe;

typedef struct hle_gpu_card {
    hle_card is;
    SDL_GPUDevice *device;
    bool failed;
    unsigned times, lines, padding;
    SDL_GPUTextureFormat depth_format;
    SDL_GPUGraphicsPipeline *pipeline[PIPELINES];
    SDL_GPUSampler *sampler[32];                                 /* by hle.h's numbers for sampling */
    SDL_GPUBuffer *vertices;
    SDL_GPUTransferBuffer *staging, *picture_down;
    uint32_t staged;                                             /* so much of `staging` is in use */
    SDL_GPUTexture *screen;
    struct { SDL_GPUTexture *texture; unsigned width, height; } small;  /* an image in the console's pixels, on its way back */
    image image[HLE_IMAGES];
    depths depth[DEPTHS];
    texture texture[HLE_TEXTURES + 2];                           /* and an empty one */
    block block[HLE_TEXTURES + 2];
    pipe pipe[HLE_PIPELINES];

    /* what is being recorded, and set there */
    SDL_GPUCommandBuffer *commands;
    SDL_GPUCopyPass *copy;
    SDL_GPURenderPass *render;
    const image *target;
    unsigned bound;                                              /* pipeline + 1 */
    const pipe *pushed;
    float corner[4];

    SDL_GPUFence *drawn;                                         /* the picture on its way */
    enum { BLACK, CARDS, MACHINES } shows;                       /* whose the picture is */
    struct { unsigned image, version; hle_view view; } last;
} hle_gpu_card;

static bool ok(hle_gpu_card *g, bool did)
{
    if (!did && !g->failed) SDL_Log("fast graphics: %s", SDL_GetError());
    g->failed |= !did;
    return !g->failed;
}

/* -- recording ---------------------------------------------------------------- */

static void end_pass(hle_gpu_card *g)
{
    if (g->copy) SDL_EndGPUCopyPass(g->copy);
    if (g->render) SDL_EndGPURenderPass(g->render);
    g->copy = NULL, g->render = NULL, g->target = NULL, g->bound = 0;
}

static bool recording(hle_gpu_card *g)
{
    if (g->failed || g->commands) return !g->failed;
    g->pushed = NULL;
    SDL_zeroa(g->corner);
    return ok(g, (g->commands = SDL_AcquireGPUCommandBuffer(g->device)) != NULL);
}

static bool copying(hle_gpu_card *g)
{
    if (!recording(g)) return false;
    if (!g->copy) end_pass(g), g->copy = SDL_BeginGPUCopyPass(g->commands);
    return true;
}

/* What was recorded goes to the card; fence: for who waits for it */
static void submit(hle_gpu_card *g, SDL_GPUFence **fence)
{
    if (!g->commands) return;
    end_pass(g);
    if (fence) ok(g, (*fence = SDL_SubmitGPUCommandBufferAndAcquireFence(g->commands)) != NULL);
    else ok(g, SDL_SubmitGPUCommandBuffer(g->commands));
    g->commands = NULL;
}

static bool wait(hle_gpu_card *g, SDL_GPUFence **fence)
{
    if (*fence) ok(g, SDL_WaitForGPUFences(g->device, true, fence, 1)), SDL_ReleaseGPUFence(g->device, *fence);
    *fence = NULL;
    return !g->failed;
}

/* Draw to an image from now on. clear: 1 its colours, 2 its depths, 4 its decals' marks */
static bool drawing(hle_gpu_card *g, const image *i, unsigned clear)
{
    if (!recording(g) || !i->texture) return false;
    if (g->target == i && !clear) return true;
    end_pass(g);
    const SDL_GPUColorTargetInfo color = {.texture = i->texture, .clear_color = {0, 0, 0, 1}, .load_op = clear & 1 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
                                          .store_op = SDL_GPU_STOREOP_STORE};
    const SDL_GPUDepthStencilTargetInfo depth = {.texture = i->depth->texture, .clear_depth = 1, .load_op = clear & 2 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
        .store_op = SDL_GPU_STOREOP_STORE, .stencil_load_op = clear & 4 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD, .stencil_store_op = SDL_GPU_STOREOP_STORE};
    if (!ok(g, (g->render = SDL_BeginGPURenderPass(g->commands, &color, 1, &depth)) != NULL)) return false;
    g->target = i;
    return true;
}

static void use(hle_gpu_card *g, unsigned pipeline)
{
    if (g->bound == pipeline + 1) return;
    g->bound = pipeline + 1;
    SDL_BindGPUGraphicsPipeline(g->render, g->pipeline[pipeline]);
    /* with each: with Direct3D 12 SDL takes the vertices' size from the pipeline of the first draw after this */
    if (pipeline <= MARK) SDL_BindGPUVertexBuffers(g->render, 0, &(SDL_GPUBufferBinding){g->vertices, 0}, 1);
}

/* All of what the scissor leaves, or a part, by a pipeline of `place` */
static void cover(hle_gpu_card *g, unsigned pipeline, const float from[4], const float to[4], float depth, const void *uniform, uint32_t size)
{
    const float place[12] = {from[0], from[1], from[2], from[3], to[0], to[1], to[2], to[3], depth};
    use(g, pipeline);
    SDL_PushGPUVertexUniformData(g->commands, 0, place, sizeof place);
    SDL_PushGPUFragmentUniformData(g->commands, 0, uniform, size);
    g->pushed = NULL;
    SDL_zeroa(g->corner);
    SDL_DrawGPUPrimitives(g->render, 4, 1, 0, 0);
}
static const float WHOLE[4] = {0, 0, 1, 1};

/* -- what hle.c asks for -------------------------------------------------------- */

/* hle_pipeline as `w` */
static void set_pipeline(hle_card *is, unsigned id, const hle_pipeline *p)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    pipe *to = &g->pipe[id];
    float (*w)[4] = to->w;
    *to = (pipe){.blends = p->blends, .second = p->second, .lod = p->lod};
    bool noise = p->test == 2;
    for (unsigned s = 0; s < 2; ++s) {                           /* the inputs a to d: a step's colour, its alpha */
        for (unsigned i = 0; i < 8; ++i) {
            const uint8_t x = i < 4 ? p->color[s][i] : p->alpha[s][i - 4];
            float *from = w[s * STEP + (i & 3) * 6 + (i >> 2) * 3];
            if (x < 12) from[x] = 1, noise |= x == HLE_NOISE;
            else if (x < 14) from[8] = (float)(x == HLE_K4 ? p->k4 : p->k5) / 256;
            else if (x < 32) w[s * STEP + 24][x - 16] = 1;
        }
        const uint8_t *b = p->blend[s];
        float *from = w[BLEND + s * 3];
        from[SDL_min(b[0], 2)] = from[4 + SDL_min(b[2], 2)] = 1;
        if (b[1] != 3) from[8 + SDL_min(b[1], 3)] = 1;
        if (b[3] != 3) from[b[3] ? 7 : 3] = 1;
    }
    const float flags[4][4] = {{p->two, p->second, p->bits == 1 ? 255 / 248.0f : 1, noise}, {p->test == 1, p->cut / 8.0f, p->test == 2, p->alpha_dither ? 1 : 31 / 32.0f},
                               {(p->lod & HLE_LEVELS) != 0, (p->lod & HLE_DETAIL) != 0, (p->lod & HLE_SHARPEN) != 0, p->bits == 2 ? 0.04f : 0}, {p->lod != 0, p->test || p->cut}};
    memcpy(w[FLAGS], flags, sizeof flags);
}

static SDL_GPUTexture *make(hle_gpu_card *g, unsigned width, unsigned height, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, unsigned layers, unsigned levels)
{
    SDL_GPUTexture *t = SDL_CreateGPUTexture(g->device, &(SDL_GPUTextureCreateInfo){.type = layers ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D, .format = format,
        .usage = usage, .width = width, .height = height, .layer_count_or_depth = layers ? layers : 1, .num_levels = levels});
    ok(g, t != NULL);
    return t;
}

static void drop(hle_gpu_card *g, SDL_GPUTexture **t)
{
    if (*t) SDL_ReleaseGPUTexture(g->device, *t);                /* once the card no longer uses it */
    *t = NULL;
}

/* Room for so many bytes on their way to the card, from g->staged on; NULL: failed. The caller unmaps it, and counts them */
static uint8_t *stage(hle_gpu_card *g, uint32_t size)
{
    if (!ok(g, size <= STAGING || SDL_SetError("%u bytes at once", (unsigned)size)) || !copying(g)) return NULL;
    if (g->staged + size > STAGING) g->staged = 0;
    uint8_t *up = SDL_MapGPUTransferBuffer(g->device, g->staging, !g->staged);
    return ok(g, up != NULL) ? up + g->staged : NULL;
}

/* What was drawn before with what is written over has been: the card does all in its order */
static void upload(hle_gpu_card *g, const texture *to, unsigned level, const uint8_t *rgba, unsigned width, unsigned height)
{
    const uint32_t row = (width + g->padding) & ~g->padding, size = (row * height * 4 + 511) & ~511u;
    uint8_t *up = to->in ? stage(g, size) : NULL;
    if (!up) return;
    for (unsigned y = 0; y < height; ++y) memcpy(up + (size_t)y * row * 4, rgba + (size_t)y * width * 4, (size_t)width * 4);
    SDL_UnmapGPUTransferBuffer(g->device, g->staging);
    SDL_UploadToGPUTexture(g->copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = g->staging, .offset = g->staged, .pixels_per_row = row, .rows_per_layer = height},
                           &(SDL_GPUTextureRegion){.texture = to->in->texture, .mip_level = level, .layer = to->layer, .w = width, .h = height, .d = 1}, false);
    g->staged += size;
}

static void place_texture(hle_gpu_card *g, texture *t, unsigned width, unsigned height, unsigned levels)
{
    if (t->in) t->in->used &= ~(1ull << t->layer);
    t->in = NULL;
    block *to = NULL, *none = NULL, *empty = NULL;
    unsigned empties = 0;
    for (unsigned i = 0; i < SDL_arraysize(g->block) && !to; ++i) {
        block *b = &g->block[i];
        if (!b->texture) none = none ? none : b;
        else if (b->width == width && b->height == height && b->levels == levels && b->used != ~0ull >> (64 - b->layers)) to = b;
        else if (!b->used) empty = b, ++empties;
    }
    if (!to) {                                                   /* there are as many blocks as textures: one is free */
        to = none && empties < EMPTY_BLOCKS ? none : empty;
        drop(g, &to->texture);
        const unsigned layers = SDL_clamp(BLOCK_BYTES / (width * height * 4), 1, 64);
        *to = (block){make(g, width, height, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, layers, levels), width, height, levels, layers, 0};
        if (!to->texture) return;
    }
    unsigned layer = 0;
    while (to->used >> layer & 1) ++layer;
    to->used |= 1ull << layer;
    *t = (texture){to, layer};
}

static void set_texture(hle_card *is, unsigned id, unsigned level, unsigned levels, const uint8_t *rgba, unsigned width, unsigned height)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    texture *t = &g->texture[id];
    if (!level && !(t->in && t->in->width == width && t->in->height == height && t->in->levels == levels)) place_texture(g, t, width, height, levels);
    upload(g, t, level, rgba, width, height);
}

static void set_image(hle_card *is, unsigned id, unsigned width, unsigned height)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    image *i = &g->image[id];
    if (g->target == i) end_pass(g);
    drop(g, &i->texture);
    *i = (image){.width = width, .height = height, .version = i->version + 1};
    depths *d = NULL;
    for (unsigned k = 0; k < DEPTHS; ++k) if (g->depth[k].texture && g->depth[k].width == width && g->depth[k].height == height) d = &g->depth[k];
    const bool fresh = !d;
    for (unsigned k = 0; k < DEPTHS && !d; ++k) {                /* one that no image has: there are more than images */
        d = &g->depth[k];
        for (unsigned n = 0; n < HLE_IMAGES && d; ++n) if (g->image[n].texture && g->image[n].depth == d) d = NULL;
    }
    if (fresh) {
        drop(g, &d->texture);
        *d = (depths){make(g, width * g->times, height * g->times, g->depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | (g->is.depth ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0), 0, 1), width, height, 0};
    }
    i->depth = d;
    if (d->texture) i->texture = make(g, width * g->times, height * g->times, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 0, 1);
    drawing(g, i, fresh ? 7 : 1);
}

/* `small`, as large as an image */
static bool shrink(hle_gpu_card *g, const image *i)
{
    end_pass(g);
    if (g->small.width != i->width || g->small.height != i->height) {
        drop(g, &g->small.texture);
        g->small.texture = make(g, i->width, i->height, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 0, 1);
        g->small.width = i->width, g->small.height = i->height;
    }
    return g->small.texture != NULL;
}

/* What waits for the card: a texture of an image's size in the console's pixels */
static void bring(hle_gpu_card *g, const image *i, SDL_GPUTexture *from, uint8_t *rgba)
{
    const uint32_t size = i->width * i->height * 4;
    SDL_GPUTransferBuffer *down = SDL_CreateGPUTransferBuffer(g->device, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = size});
    if (!ok(g, down != NULL) || !copying(g)) return;
    SDL_DownloadFromGPUTexture(g->copy, &(SDL_GPUTextureRegion){.texture = from, .w = i->width, .h = i->height, .d = 1}, &(SDL_GPUTextureTransferInfo){.transfer_buffer = down});
    SDL_GPUFence *fence = NULL;
    submit(g, &fence);
    const void *pixels = wait(g, &fence) ? SDL_MapGPUTransferBuffer(g->device, down, false) : NULL;
    if (ok(g, pixels != NULL)) memcpy(rgba, pixels, size), SDL_UnmapGPUTransferBuffer(g->device, down);
    SDL_ReleaseGPUTransferBuffer(g->device, down);
}

static void read_image(hle_card *is, unsigned id, uint8_t *rgba)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    const image *i = &g->image[id];
    memset(rgba, 0, i->width * i->height * 4);
    if (!i->texture || !recording(g)) return;
    SDL_GPUTexture *from = i->texture;
    if (g->times > 1) {
        if (!shrink(g, i)) return;
        SDL_BlitGPUTexture(g->commands, &(SDL_GPUBlitInfo){.source = {.texture = from, .w = i->width * g->times, .h = i->height * g->times},
            .destination = {.texture = g->small.texture, .w = i->width, .h = i->height}, .load_op = SDL_GPU_LOADOP_DONT_CARE, .filter = SDL_GPU_FILTER_LINEAR});
        from = g->small.texture;
    }
    bring(g, i, from, rgba);
}

static void read_depth(hle_card *is, unsigned id, uint8_t *rgba)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    const image *i = &g->image[id];
    memset(rgba, 0, i->width * i->height * 4);
    if (!i->texture || !recording(g) || !shrink(g, i)) return;
    if (!ok(g, (g->render = SDL_BeginGPURenderPass(g->commands, &(SDL_GPUColorTargetInfo){.texture = g->small.texture, .load_op = SDL_GPU_LOADOP_DONT_CARE,
                                                                                   .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL)) != NULL)) return;
    use(g, DEEP);
    SDL_BindGPUFragmentSamplers(g->render, 0, &(SDL_GPUTextureSamplerBinding){i->depth->texture, g->sampler[HLE_CLAMP | HLE_CLAMP << 2]}, 1);
    cover(g, DEEP, WHOLE, WHOLE, 0, (float[4]){0}, 16);
    bring(g, i, g->small.texture, rgba);
}

static void triangles(hle_gpu_card *g, const hle_draw *d, image *to)
{
    const pipe *p = &g->pipe[d->pipeline];
    if (g->pushed != p) SDL_PushGPUFragmentUniformData(g->commands, 0, p->w, sizeof p->w);
    g->pushed = p;
    const texture *const blank = &g->texture[HLE_TEXTURES + 1], *first = &g->texture[d->texture], *second = p->second ? &g->texture[d->texture1] : blank;
    if (!first->in) first = blank;
    if (!second->in) second = blank;
    const float times = (float)g->times;                         /* the console's pixels are what is measured */
    const float u[12] = {d->st1[0], d->st1[1], d->st1[2], d->st1[3], d->lod[0] * times, d->lod[1] * times, d->lod[2], d->lod[3], (float)first->layer, (float)second->layer, (float)(to->version & 0xffff)};
    SDL_PushGPUFragmentUniformData(g->commands, 1, u, sizeof u);
    const SDL_GPUTextureSamplerBinding textures[2] = {{first->in->texture, g->sampler[d->sampling & 31]}, {second->in->texture, g->sampler[p->second ? d->sampling1 & 31 : 0]}};
    const unsigned blends = p->blends ? BLENDS : 0;
    for (int pass = d->depth & HLE_Z_DECAL ? 0 : 2; pass < 3; pass += 1 + (pass == 1)) {
        /* A decal lies on what is there: on nothing nearer and nothing farther. So first a mark where it is not nearer than that: a
         * new number for each draw, as its triangles may lie on each other. As for the RDP, up to 2^-15 of the depth, 16 times
         * that near the eye, and more where it is steep, is no difference. */
        use(g, pass == 0 ? MARK : (pass == 1 ? DECALS : PIXELS) + (d->depth & 15) + blends);
        const float corner[4] = {2 / (float)to->width, 2 / (float)to->height, pass == 0 ? 1 / 32768.0f : pass == 1 ? -1 / 32768.0f : 0};
        if (memcmp(corner, g->corner, sizeof corner)) SDL_PushGPUVertexUniformData(g->commands, 0, corner, sizeof corner);
        memcpy(g->corner, corner, sizeof corner);
        SDL_BindGPUFragmentSamplers(g->render, 0, textures, 2);
        if (pass < 2) SDL_SetGPUStencilReference(g->render, (Uint8)to->depth->last);
        SDL_DrawGPUPrimitives(g->render, d->count, 1, d->first, 0);
    }
}

static void draw(hle_card *is, const hle_draw *d, unsigned draws, const hle_vertex *v, unsigned vertices)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    const uint32_t size = vertices * sizeof *v;
    if (size) {
        uint8_t *up = stage(g, size);
        if (!up) return;
        memcpy(up, v, size);
        SDL_UnmapGPUTransferBuffer(g->device, g->staging);
        SDL_UploadToGPUBuffer(g->copy, &(SDL_GPUTransferBufferLocation){g->staging, g->staged}, &(SDL_GPUBufferRegion){g->vertices, 0, size}, false);
        g->staged += (size + 511) & ~511u;                       /* a texture's place */
    }
    const bool many = draws >= 64;
    for (; draws; --draws, ++d) {
        image *to = &g->image[d->image];
        ++to->version;
        const uint32_t x = SDL_min(d->x, to->width), y = SDL_min(d->y, to->height), width = SDL_min(d->width, to->width - x), height = SDL_min(d->height, to->height - y);
        if (!width || !height || !to->texture) continue;
        unsigned clear = 0;
        if (d->kind == HLE_TRIANGLES && d->depth & HLE_Z_DECAL && ++to->depth->last > 255) to->depth->last = 1, clear = 4;
        if (!drawing(g, to, clear)) return;
        SDL_SetGPUScissor(g->render, &(SDL_Rect){(int)(x * g->times), (int)(y * g->times), (int)(width * g->times), (int)(height * g->times)});
        if (d->kind == HLE_FILL_COLOR) {
            const float color[4] = {(float)(d->first & 255) / 255, (float)(d->first >> 8 & 255) / 255, (float)(d->first >> 16 & 255) / 255, (float)(d->first >> 31)};
            cover(g, FILL_COLOR, WHOLE, WHOLE, 0, color, sizeof color);
        } else if (d->kind == HLE_FILL_DEPTH) {
            cover(g, FILL_DEPTH, WHOLE, WHOLE, (float)d->first / 0x3ffff, (float[4]){0}, 16);
        } else if (d->kind == HLE_PAINT) {
            const texture *from = &g->texture[HLE_TEXTURES];
            if (!from->in) continue;
            use(g, PAINT);
            SDL_BindGPUFragmentSamplers(g->render, 0, &(SDL_GPUTextureSamplerBinding){from->in->texture, g->sampler[HLE_CLAMP | HLE_CLAMP << 2]}, 1);
            cover(g, PAINT, WHOLE, WHOLE, 0, (float[4]){(float)from->layer}, 16);
        } else if (d->count) {
            triangles(g, d, to);
        }
    }
    if (many) submit(g, NULL);                                   /* it draws while the machine goes on; a few wait for `show`: some games send hundreds */
}

/* shortcut: the picture comes back to the processor, for the window to send again, as rdp_gpu.c's does; give the window the
 * card's texture if that ever costs too much */
static void show(hle_card *is, unsigned id, const hle_view *v)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    const image *i = &g->image[id];
    const bool same = v && g->shows == CARDS && g->last.image == id && g->last.version == i->version && !memcmp(&g->last.view, v, sizeof *v);
    if (same) return submit(g, NULL);                            /* the last field's again */
    g->shows = v ? CARDS : BLACK;
    if (!v || !i->texture || !recording(g)) return submit(g, NULL);
    g->last.image = id, g->last.version = i->version, g->last.view = *v;
    end_pass(g);
    if (!ok(g, (g->render = SDL_BeginGPURenderPass(g->commands, &(SDL_GPUColorTargetInfo){.texture = g->screen, .load_op = SDL_GPU_LOADOP_CLEAR,
                                                                                   .store_op = SDL_GPU_STOREOP_STORE, .cycle = true}, 1, NULL)) != NULL)) return;
    use(g, SHOW);
    /* As sharp as it is where each of its pixels is so many whole dots; 320 across, two */
    const float dots = (v->to[2] - v->to[0]) * 640 / ((v->from[2] - v->from[0]) * (float)i->width), rows = (v->to[3] - v->to[1]) * (float)g->lines / ((v->from[3] - v->from[1]) * (float)i->height);
    const bool even = SDL_fabsf(dots - SDL_roundf(dots)) < 0.004f && SDL_fabsf(rows - SDL_roundf(rows)) < 0.004f && dots > 0.5f && rows > 0.5f;
    SDL_BindGPUFragmentSamplers(g->render, 0, &(SDL_GPUTextureSamplerBinding){i->texture, g->sampler[HLE_CLAMP | HLE_CLAMP << 2 | (even ? 0 : HLE_SMOOTH)]}, 1);
    const struct { float white, row; uint32_t gamma, unused; } u = {v->white, 1 / (float)i->height, v->gamma, 0};
    cover(g, SHOW, v->from, v->to, 0, &u, sizeof u);
    if (!copying(g)) return;
    SDL_DownloadFromGPUTexture(g->copy, &(SDL_GPUTextureRegion){.texture = g->screen, .w = 640 * g->times, .h = g->lines * g->times, .d = 1},
                               &(SDL_GPUTextureTransferInfo){.transfer_buffer = g->picture_down});
    if (g->drawn) SDL_ReleaseGPUFence(g->device, g->drawn), g->drawn = NULL;  /* nobody took that one */
    submit(g, &g->drawn);
}

static void picture(hle_card *is, const uint32_t *rgb, unsigned width, unsigned height)
{
    (void)rgb, (void)width, (void)height;                        /* hle_gpu_picture's caller has it */
    ((hle_gpu_card *)is)->shows = MACHINES;
    submit((hle_gpu_card *)is, NULL);
}

bool hle_gpu_failed(const hle_card *c) { return ((const hle_gpu_card *)c)->failed; }

bool hle_gpu_picture(hle_card *is, uint32_t *rgb)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    const size_t size = (size_t)640 * g->lines * g->times * g->times * 4;
    if (g->shows == MACHINES) return false;
    const void *pixels = g->shows == CARDS && wait(g, &g->drawn) ? SDL_MapGPUTransferBuffer(g->device, g->picture_down, false) : NULL;
    if (pixels) memcpy(rgb, pixels, size), SDL_UnmapGPUTransferBuffer(g->device, g->picture_down);
    else memset(rgb, 0, size);
    return true;
}

/* -- opening -------------------------------------------------------------------- */

static void close_card(hle_card *is)
{
    hle_gpu_card *g = (hle_gpu_card *)is;
    submit(g, NULL);
    if (g->drawn) SDL_ReleaseGPUFence(g->device, g->drawn);
    for (unsigned i = 0; i < PIPELINES; ++i) if (g->pipeline[i]) SDL_ReleaseGPUGraphicsPipeline(g->device, g->pipeline[i]);
    for (unsigned i = 0; i < SDL_arraysize(g->sampler); ++i) if (g->sampler[i]) SDL_ReleaseGPUSampler(g->device, g->sampler[i]);
    for (unsigned i = 0; i < HLE_IMAGES; ++i) drop(g, &g->image[i].texture);
    for (unsigned i = 0; i < DEPTHS; ++i) drop(g, &g->depth[i].texture);
    for (unsigned i = 0; i < SDL_arraysize(g->block); ++i) drop(g, &g->block[i].texture);
    drop(g, &g->screen), drop(g, &g->small.texture);
    if (g->vertices) SDL_ReleaseGPUBuffer(g->device, g->vertices);
    SDL_GPUTransferBuffer *const transfers[] = {g->staging, g->picture_down};
    for (unsigned i = 0; i < SDL_arraysize(transfers); ++i) if (transfers[i]) SDL_ReleaseGPUTransferBuffer(g->device, transfers[i]);
    SDL_DestroyGPUDevice(g->device);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_free(g);
}

static SDL_GPUShader *shader(hle_gpu_card *g, const char *entry, const unsigned char *spv, unsigned spv_size, const unsigned char *dxil, unsigned dxil_size,
                             const unsigned char *msl, unsigned msl_size, bool vertex, unsigned samplers, unsigned uniforms)
{
    SDL_GPUShaderCreateInfo info = {.entrypoint = entry, .stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = samplers, .num_uniform_buffers = uniforms};
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(g->device);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) info.format = SDL_GPU_SHADERFORMAT_SPIRV, info.code = spv, info.code_size = spv_size;
    else if (formats & SDL_GPU_SHADERFORMAT_DXIL) info.format = SDL_GPU_SHADERFORMAT_DXIL, info.code = dxil, info.code_size = dxil_size;
    else info.format = SDL_GPU_SHADERFORMAT_MSL, info.code = msl, info.code_size = msl_size;
    return SDL_CreateGPUShader(g->device, &info);
}

/* All of them now: one that is made when it is first needed stops the game */
static bool make_pipelines(hle_gpu_card *g)
{
    SDL_GPUShader *s[SHADERS];
#define SHADER(name, vertex, samplers, uniforms) \
    s[SHADER_##name] = shader(g, #name, hle_##name##_spv, hle_##name##_spv_size, hle_##name##_dxil, hle_##name##_dxil_size, hle_##name##_msl, hle_##name##_msl_size, vertex, samplers, uniforms);
    SHADER(corner, true, 0, 1) SHADER(place, true, 0, 1) SHADER(pixel, false, 2, 2) SHADER(paint, false, 1, 1) SHADER(plain, false, 0, 1) SHADER(shown, false, 1, 1) SHADER(deep, false, 1, 0)
    bool made = true;
    for (unsigned i = 0; i < SHADERS; ++i) made &= s[i] != NULL;
#define PART(at, name, type) {.location = at, .offset = offsetof(hle_vertex, name), .format = SDL_GPU_VERTEXELEMENTFORMAT_##type}
    static const SDL_GPUVertexAttribute parts[] = {PART(0, at, FLOAT4), PART(1, st, FLOAT2), PART(2, shade, UBYTE4_NORM), PART(3, prim, UBYTE4_NORM), PART(4, env, UBYTE4_NORM),
                                                   PART(5, fog, UBYTE4_NORM), PART(6, test, UBYTE4_NORM)};
    static const SDL_GPUVertexBufferDescription buffer = {.pitch = sizeof(hle_vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};
    const float steep = 2.0f * (float)g->times;                  /* from one of the console's pixels to the next */
    for (unsigned i = 0; i < PIPELINES && made; ++i) {
        const bool corners = i <= MARK, decals = i >= DECALS && i < MARK, marks = i == MARK;
        const unsigned depth = marks ? 0 : i < MARK ? i % BLENDS : i == FILL_DEPTH ? HLE_Z_WRITE : 0;
        if (i < MARK && decals != ((depth & HLE_Z_DECAL) != 0)) continue;  /* a decal's are in DECALS alone */
        const SDL_GPUBlendFactor behind = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        const SDL_GPUColorTargetDescription color = {.format = i == SHOW ? SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, .blend_state = {
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE, .dst_color_blendfactor = behind, .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE, .dst_alpha_blendfactor = behind, .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = i < MARK && i % 32 >= BLENDS, .enable_color_write_mask = marks || i == FILL_DEPTH}};  /* of nothing */
        const SDL_GPUStencilOpState stencil = {SDL_GPU_STENCILOP_KEEP, marks ? SDL_GPU_STENCILOP_REPLACE : SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP,
                                               marks ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_EQUAL};
        const SDL_GPUGraphicsPipelineCreateInfo info = {
            .vertex_shader = s[corners ? SHADER_corner : SHADER_place],
            .fragment_shader = s[corners ? SHADER_pixel : i == PAINT ? SHADER_paint : i == SHOW ? SHADER_shown : i == DEEP ? SHADER_deep : SHADER_plain],
            .vertex_input_state = {&buffer, corners, parts, corners ? SDL_arraysize(parts) : 0},
            .primitive_type = corners ? SDL_GPU_PRIMITIVETYPE_TRIANGLELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
            .rasterizer_state = {.enable_depth_clip = corners && !marks && !(depth & HLE_Z_CLAMP), .enable_depth_bias = marks || decals, .depth_bias_slope_factor = marks ? steep : decals ? -steep : 0},
            .depth_stencil_state = {.compare_op = marks ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL : decals ? SDL_GPU_COMPAREOP_LESS_OR_EQUAL : depth & HLE_Z_TEST ? SDL_GPU_COMPAREOP_LESS : SDL_GPU_COMPAREOP_ALWAYS,
                                    .back_stencil_state = stencil, .front_stencil_state = stencil, .compare_mask = 255, .write_mask = 255,
                                    .enable_depth_test = marks || decals || depth & (HLE_Z_TEST | HLE_Z_WRITE), .enable_depth_write = depth & HLE_Z_WRITE, .enable_stencil_test = marks || decals},
            .target_info = {.color_target_descriptions = &color, .num_color_targets = 1, .depth_stencil_format = g->depth_format, .has_depth_stencil_target = i < SHOW}};
        made = (g->pipeline[i] = SDL_CreateGPUGraphicsPipeline(g->device, &info)) != NULL;
    }
    for (unsigned i = 0; i < SHADERS; ++i) if (s[i]) SDL_ReleaseGPUShader(g->device, s[i]);
    return made;
}

hle_card *hle_gpu(unsigned times, unsigned lines, const char *driver)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return NULL;         /* the first game opens before the window */
    const SDL_GPUShaderFormat formats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL;
    SDL_GPUDevice *device = SDL_CreateGPUDevice(formats, false, driver);
    if (!device && driver) device = SDL_CreateGPUDevice(formats, false, NULL);  /* that API isn't here: SDL's choice, as the window's */
    hle_gpu_card *g = device ? SDL_calloc(1, sizeof *g) : NULL;
    if (!g) {
        if (device) SDL_DestroyGPUDevice(device);
        return SDL_QuitSubSystem(SDL_INIT_VIDEO), NULL;
    }
    g->is = (hle_card){set_pipeline, set_texture, set_image, read_image, draw, show, picture, close_card, read_depth};
    g->device = device;
    g->times = times;
    g->lines = lines;
    /* a texture's rows as Direct3D 12 wants them, or SDL copies once more; with Metal SDL ignores pixels_per_row */
    g->padding = SDL_strcmp(SDL_GetGPUDeviceDriver(device), "direct3d12") ? 0 : 63;
    g->depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT;   /* every card has this one or the other */
    if (!SDL_GPUTextureSupportsFormat(device, g->depth_format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) g->depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
    if (!SDL_GPUTextureSupportsFormat(device, g->depth_format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER)) g->is.depth = NULL;
    static const SDL_GPUSamplerAddressMode wraps[4] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
    for (unsigned i = 0; i < SDL_arraysize(g->sampler); ++i) {
        const SDL_GPUFilter filter = i & HLE_SMOOTH ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
        ok(g, (g->sampler[i] = SDL_CreateGPUSampler(device, &(SDL_GPUSamplerCreateInfo){.min_filter = filter, .mag_filter = filter, .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
            .address_mode_u = wraps[i & 3], .address_mode_v = wraps[i >> 2 & 3], .address_mode_w = wraps[2], .max_lod = 32})) != NULL);
    }
    ok(g, (g->vertices = SDL_CreateGPUBuffer(device, &(SDL_GPUBufferCreateInfo){.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = VERTEX_BYTES})) != NULL);
    const SDL_GPUTransferBufferUsage up = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, down = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    ok(g, (g->staging = SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){.usage = up, .size = STAGING})) != NULL);
    ok(g, (g->picture_down = SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){.usage = down, .size = 640 * lines * times * times * 4})) != NULL);
    g->screen = make(g, 640 * times, lines * times, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 0, 1);
    set_texture(&g->is, HLE_TEXTURES + 1, 0, 1, (const uint8_t[4]){0}, 1, 1);
    ok(g, make_pipelines(g));
    if (g->failed) return close_card(&g->is), NULL;
    return &g->is;
}
