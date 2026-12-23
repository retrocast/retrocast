/* The scaled pass on this machine's GPU API (Direct3D 12, Metal or Vulkan)
 * beside the processor's: random display lists at 1, 2 and 4 times, each
 * drawing the same bytes. No GPU here: skipped (77), or failed with
 * RETROCAST_STRICT=1. */
#include "rdp_gpu.h"
#include "rdp_lists.h"

static struct {
    rdp_gpu *gpu;
    unsigned drawings, jobs, left;                               /* left: primitives of modes the shader has not */
    uint64_t pixels, changed;                                    /* compared, and drawn over */
    bool failed;
} seen;

/* The shader has one mode so far: another is made that one, for both. False: it cannot be. */
static bool adapt(job *j)
{
    modes *m = &j->m;
    if (m->cycle >= CYCLE_COPY) return false;
    if (m->cycle == CYCLE_2) memcpy(m->blend[0], m->blend[1], sizeof m->blend[0]);
    m->cycle = CYCLE_1;
    m->texel0 = false;
    m->shade = m->blend[0][1] == 2;
    for (unsigned i = 0; i < 16; ++i) {
        uint8_t *at = &m->pick[1][i / 4][i % 4];
        if (*at < AT(texel0)) *at = (uint8_t)(AT(shade) + *at);
        else if (*at >= AT(texel1) && *at < AT(shade)) *at -= 4;
        else if (*at == AT(lod_frac)) *at = AT(prim_lod_frac);
        else if (*at == AT(noise)) *at = AT(zero);
        m->texel0 |= *at >= AT(texel0) && *at < AT(texel1);
        m->shade |= *at >= AT(shade) && *at < AT(lod_frac);
    }
    m->lod = m->texel1 = m->later0 = m->later1 = m->noise = m->alpha_dither = m->convert_one = false;
    m->bilerp[0] = true;
    if (m->rgb_dither == 2) m->rgb_dither = 0;
    if (m->a_dither == 2) m->a_dither = 0;
    return rdp_gpu_takes(j);
}

/* The drawing with only the primitives the shader takes; NULL: none */
static drawing *adapted(const drawing *d)
{
    drawing *mine = SDL_aligned_alloc(64, (sizeof *d + d->jobs * sizeof(job) + 63) & ~(size_t)63);
    *mine = *d;
    mine->jobs = 0;
    for (unsigned i = 0; i < d->jobs; ++i) {
        mine->job[mine->jobs] = d->job[i];
        if (adapt(&mine->job[mine->jobs])) ++mine->jobs;
        else ++seen.left;
    }
    if (mine->jobs && !d->chained) return mine;
    SDL_aligned_free(mine);
    return NULL;
}

/* What the drawing's image and depths take of the plane */
static void area(const n64_scaled *s, const drawing *d, int depth, uint32_t range[2])
{
    const rdp *r = d->job[0].r;
    int32_t first = INT32_MAX, last = 0;
    for (unsigned i = 0; i < d->jobs; ++i) first = SDL_min(first, d->job[i].first), last = SDL_max(last, d->job[i].last);
    const uint32_t row = r->color_width * (depth || r->color_size == 2 ? 2 : 4), base = (depth ? r->z_addr : r->color_addr) & ~3u;
    range[0] = (base + row * (uint32_t)first) << 2 * s->plane.log2;
    range[1] = (base + row * (uint32_t)(last + 1)) << 2 * s->plane.log2;
}

/* In the processor's place (n64_scaled.gpu): both draw it, over what is there */
static bool compare(n64_scaled *s, const void *message)
{
    drawing *d = adapted(message);
    if (!d) return true;
    static rdp_plane gpu;
    if (!gpu.ram) gpu = (rdp_plane){SDL_malloc((size_t)N64_RDRAM * 16), SDL_malloc((size_t)N64_RDRAM * 8), 0, 0, 0};
    uint32_t range[2][2];
    bool ok = true;
    for (int i = 0; i < 2; ++i) {
        area(s, d, i, range[i]);
        if (i && range[1][1] > s->plane.size) range[1][0] = range[1][1] = 0;  /* no depths: they are beyond RDRAM */
        if (range[i][0] < range[i][1]) ok &= rdp_gpu_put(seen.gpu, &s->plane, range[i][0], range[i][1]);
        memcpy(gpu.ram + range[i][0], s->plane.ram + range[i][0], range[i][1] - range[i][0]);
    }
    ok &= rdp_gpu_draw(seen.gpu, d);
    uint8_t *before = SDL_malloc(range[0][1] - range[0][0]);
    memcpy(before, gpu.ram + range[0][0], range[0][1] - range[0][0]);
    rdp_draw_scaled(s, d);
    for (int i = 0; i < 2 && ok; ++i) {
        const uint32_t from = range[i][0], size = range[i][1] - from;
        if (!size) continue;
        if (!(ok = rdp_gpu_get(seen.gpu, &gpu, from, from + size))) break;
        if (memcmp(gpu.ram + from, s->plane.ram + from, size) || memcmp(gpu.hidden + from / 2, s->plane.hidden + from / 2, size / 2)) {
            uint32_t a = 0, many = 0, at = 0;
            for (; a < size; a += 2)
                if ((memcmp(gpu.ram + from + a, s->plane.ram + from + a, 2) || gpu.hidden[(from + a) / 2] != s->plane.hidden[(from + a) / 2]) && !many++) at = from + a;
            if (!seen.failed) printf("FAIL: drawing %u, %u primitives, %s: %u places differ, the first at %07x: %02x%02x/%x, the processor %02x%02x/%x\n", seen.drawings, d->jobs, i ? "depths" : "colours", (unsigned)many, (unsigned)at,
                                     gpu.ram[at], gpu.ram[at + 1], gpu.hidden[at / 2], s->plane.ram[at], s->plane.ram[at + 1], s->plane.hidden[at / 2]);
            seen.failed = true;
        }
    }
    for (uint32_t a = 0; a < range[0][1] - range[0][0]; a += 2) seen.changed += memcmp(before + a, s->plane.ram + range[0][0] + a, 2) != 0;
    if (!ok) printf("FAIL: %s\n", SDL_GetError()), seen.failed = true;
    seen.pixels += (range[0][1] - range[0][0]) / 2;
    ++seen.drawings;
    seen.jobs += d->jobs;
    SDL_free(before);
    SDL_aligned_free(d);
    return true;
}

static SDL_GPUDevice *open_device(void)
{
#if !defined(_WIN32) && !defined(__APPLE__)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");             /* Vulkan without a display */
#endif
    if (!SDL_Init(SDL_INIT_VIDEO)) return NULL;
    SDL_GPUDevice *device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL, SDL_getenv("SDL_GPU_DEBUG") != NULL, NULL);
    if (device) printf("%s, %s\n", SDL_GetGPUDeviceDriver(device), SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_NAME_STRING, "unnamed device"));
    return device;
}

int main(int argc, char **argv)
{
    (void)argc, (void)argv;
    SDL_GPUDevice *device = open_device();
    if (!device) {
        const char *strict = SDL_getenv("RETROCAST_STRICT");
        printf("no GPU: %s\n", SDL_GetError());
        return strict && !SDL_strcmp(strict, "1") ? 1 : 77;
    }
    lists_gpu = compare;
    for (unsigned log2 = 0; log2 < 3; ++log2) {
        static N64 n;
        seen.gpu = rdp_gpu_open(device, log2);
        if (!seen.gpu) return printf("FAIL: %s\n", SDL_GetError()), 1;
        times = 1u << log2;
        for (uint32_t first = 5; first < 13; ++first) {
            if (rdp_lists(&n, first, false)) return 1;
            unsigned width, height;
            n64_scaled_picture(&n, NULL, 0, &width, &height, NULL);  /* all is drawn */
            n64_free(&n);
        }
        rdp_gpu_close(seen.gpu);
        printf("%u times: %u drawings, %u primitives (%u left out), %llu of %llu places drawn over\n", times, seen.drawings, seen.jobs, seen.left,
               (unsigned long long)seen.changed, (unsigned long long)seen.pixels);
        CHECK(!seen.failed && seen.jobs > 500 && seen.changed > seen.pixels / 8);
        SDL_zero(seen);
    }
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    puts("the scaled pass on the GPU: the processor's bytes");
    return 0;
}
