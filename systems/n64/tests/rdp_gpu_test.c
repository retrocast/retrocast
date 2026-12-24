/* The scaled pass on the graphics card (gpu/) gives the processor's bytes:
 * both do all of it, the random display lists of n64_tests at 1x, 2x and 4x,
 * side by side; the plane is compared after each drawing, and the pictures.
 * Without a GPU it is skipped (77), or fails with RETROCAST_STRICT=1. */
#include "rdp_gpu.h"
#include "rdp_job.h"
#include "rdp_lists.h"
#include "vi_job.h"

static struct {
    scaled_gpu is, *gpu;                                         /* both; the card's */
    n64_scaled *s;                                               /* the processor's */
    rdp_plane got;                                               /* room for the card's plane */
    uint32_t *picture;
    unsigned drawings, jobs, left, pictures;
    uint64_t pixels, changed;                                    /* compared, and drawn over */
    bool failed;
} both;

/* What the drawing's image and depths take of the plane */
static void area(const drawing *d, int depth, uint32_t range[2])
{
    const rdp *r = d->job[0].r;
    const unsigned up = 2 * both.s->plane.log2;
    int32_t first = INT32_MAX, last = 0;
    for (unsigned i = 0; i < d->jobs; ++i) first = SDL_min(first, d->job[i].first), last = SDL_max(last, d->job[i].last);
    const uint32_t row = r->color_width * (depth || r->color_size == 2 ? 2 : 4), base = (depth ? r->z_addr : r->color_addr) & ~3u;
    range[0] = (base + row * (uint32_t)first) << up;
    range[1] = (base + row * (uint32_t)(last + 1)) << up;
    if (range[1] > both.s->plane.size) range[0] = range[1] = 0;  /* no depths: they are beyond RDRAM */
}

static bool cells_too(scaled_gpu *g, const cells *m)
{
    (void)g;
    scaled_put_cells(both.s, m);
    return both.gpu->cells(both.gpu, m);
}

static bool draw_too(scaled_gpu *g, const drawing *d)
{
    (void)g;
    const rdp_plane *p = &both.s->plane;
    uint32_t range[2][2];
    for (int i = 0; i < 2; ++i) area(d, i, range[i]);
    const uint32_t size = range[0][1] - range[0][0];
    uint8_t *before = SDL_malloc(size);
    memcpy(before, p->ram + range[0][0], size);
    rdp_draw_scaled(both.s, d);
    bool ok = true;
    /* at the console's resolution a two-cycle pixel may need the one before: not in a tile */
    const bool waits = d->chained && !p->log2;
    if (waits) both.left += d->jobs;
    else ok = both.gpu->draw(both.gpu, d);
    for (int i = 0; i < 2 && ok; ++i) {
        const uint32_t from = range[i][0], to = range[i][1];
        if (from == to) continue;
        if (waits) {
            ok = rdp_gpu_put(both.gpu, p, from, to);
            continue;
        }
        if (!(ok = rdp_gpu_get(both.gpu, &both.got, from, to))) break;
        if (memcmp(both.got.ram + from, p->ram + from, to - from) || memcmp(both.got.hidden + from / 2, p->hidden + from / 2, (to - from) / 2)) {
            uint32_t many = 0, at = 0;
            for (uint32_t a = from; a < to; a += 2)
                if ((memcmp(both.got.ram + a, p->ram + a, 2) || both.got.hidden[a / 2] != p->hidden[a / 2]) && !many++) at = a;
            if (!both.failed)
                printf("FAIL: drawing %u, %u primitives, %s: %u places differ, the first at %07x: %02x%02x/%x, the processor %02x%02x/%x\n", both.drawings, d->jobs,
                       i ? "depths" : "colours", (unsigned)many, (unsigned)at, both.got.ram[at], both.got.ram[at + 1], both.got.hidden[at / 2],
                       p->ram[at], p->ram[at + 1], p->hidden[at / 2]);
            both.failed = true;
            ok = rdp_gpu_put(both.gpu, p, from, to);             /* the next one starts equal */
        }
    }
    for (uint32_t a = 0; a < size; a += 2) both.changed += memcmp(before + a, p->ram + range[0][0] + a, 2) != 0;
    both.pixels += size / 2;
    ++both.drawings;
    both.jobs += d->jobs;
    SDL_free(before);
    return ok;
}

static bool show_too(scaled_gpu *g, const showing *m, uint32_t *to)
{
    (void)g;
    const size_t size = (640 * (size_t)m->height) << 2 * both.s->plane.log2;
    vi_show_scaled(both.s, m, to);
    if (!both.gpu->show(both.gpu, m, both.picture)) return false;
    size_t at = 0, many = 0;
    for (size_t i = 0; i < size; ++i) if (both.picture[i] != to[i] && !many++) at = i;
    if (many && !both.failed) printf("FAIL: picture %u: %u dots differ, the first is number %u: %06x, the processor %06x\n", both.pictures, (unsigned)many, (unsigned)at,
                                     (unsigned)both.picture[at], (unsigned)to[at]);
    both.failed |= many != 0;
    ++both.pictures;
    return true;
}

static void close_neither(scaled_gpu *g) { (void)g; }

static bool open_both(unsigned log2)
{
    const size_t size = (size_t)N64_RDRAM << 2 * log2;
    SDL_free(both.got.ram);
    SDL_free(both.got.hidden);
    SDL_free(both.picture);
    SDL_zero(both);
    both.is = (scaled_gpu){cells_too, draw_too, show_too, close_neither, false};
    both.got = (rdp_plane){SDL_malloc(size), SDL_malloc(size / 2), 0, 0, 0};
    both.picture = SDL_malloc((640 * 288 * sizeof(uint32_t)) << 2 * log2);
    return both.got.ram && both.got.hidden && both.picture;
}

static SDL_GPUDevice *open_device(void)
{
#if !defined(_WIN32) && !defined(__APPLE__)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");             /* Vulkan without a display */
#endif
    if (!SDL_Init(SDL_INIT_VIDEO)) return NULL;
    SDL_PropertiesID p = SDL_CreateProperties();                 /* the slower of two cards, if asked */
    SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN, SDL_getenv("RETROCAST_LOW_POWER") != NULL);
    SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, SDL_getenv("SDL_GPU_DEBUG") != NULL);
    SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(p);
    SDL_DestroyProperties(p);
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
    bool failed = false;
    for (unsigned log2 = 0; log2 < 3; ++log2) {
        static N64 n;
        times = 1u << log2;
        if (!open_both(log2)) return 1;
        lists_gpu = &both.is;
        both.s = &n.scaled;
        for (uint32_t first = 5; first < 9; ++first) {
            if (!(both.gpu = rdp_gpu_open(device, log2, false))) return printf("FAIL: %s\n", SDL_GetError()), 1;  /* empty, as the processor's */
            if (rdp_lists(&n, first, false)) return 1;
            static const uint32_t modes[][2] = {{0x1301e, 0x2aa}, {0x10116, 0x155}, {0x3303, 0x400}, {0x30a, 0x0c0}};  /* gamma and noise, dither, 32 bits, no filters: lines twice */
            for (unsigned i = 0; i < SDL_arraysize(modes); ++i) {
                n.vi[VI_CONTROL] = modes[i][0];
                n.vi[VI_Y_SCALE] = modes[i][1];
                vi_scanout(&n);
                ++n.frames;
                vi_scanout(&n);                                  /* same filtered lines, fresh field noise */
            }
            put2(0x2f300000, 0);                                 /* the largest image, in one primitive */
            put2(0x3f1003ff, FRAMEBUFFERS); put2(0x2d000000, 0xffffff); put2(0x37000000, 0x12345678); put2(0x36ffffff, 0);
            put2(0x29000000, 0);
            dpc_write(&n, 1, (uint32_t)(list - n.rdram));
            n.vi[VI_WIDTH] = 1024;                               /* that image's rows: the settings now stay as they are */
            vi_scanout(&n);
            put2(0x37000000, 0xfedcba98); put2(0x36ffffff, 0); put2(0x29000000, 0);
            dpc_write(&n, 1, (uint32_t)(list - n.rdram));
            vi_scanout(&n);                                      /* after a drawing alone: filtered again */
            memset(n.rdram + FRAMEBUFFERS, 0x5a, 1024 * 2 * 100);
            vi_scanout(&n);                                      /* and after what the CPU wrote */
            unsigned width, height;
            n64_scaled_picture(&n, NULL, 0, &width, &height, NULL);  /* all is drawn */
            CHECK(!n64_scaled_failed(&n));
            n64_free(&n);
            both.gpu->close(both.gpu);
        }
        printf("%u times: %u drawings, %u primitives (%u left out), %u pictures; %llu of %llu places drawn over\n", times, both.drawings, both.jobs, both.left, both.pictures,
               (unsigned long long)both.changed, (unsigned long long)both.pixels);
        CHECK(both.jobs > 1000 && both.changed > both.pixels / 8 && both.pictures == 48);
        failed |= both.failed;
    }
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    if (failed) return 1;
    puts("the scaled pass on the GPU: the processor's bytes");
    return 0;
}
