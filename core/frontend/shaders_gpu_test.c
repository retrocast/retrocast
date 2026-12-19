/* Every display shader on this machine's GPU API (Metal, Direct3D 12 or
 * Vulkan), without a window: each must load, and draw a known picture with
 * its colours in their places; then its own checks (shaders_gpu_test.h).
 * No GPU renderer here: skipped (77), or failed with RETROCAST_STRICT=1. */
#include "shaders_gpu_test.h"
#include "shaders.h"

#include <stdio.h>
#include <stdlib.h>

extern const ShaderTest *const shader_tests[];  /* written by CMake, in SHADER_LIST's order; NULL: no test.c */

static SDL_Renderer *ren;
static int failures, current;
#define NAME(name) #name,
static const char *const NAMES[] = {"none", SHADER_LIST(NAME)};

/* shaders.c logs a shader that does not load and draws without it: here that fails */
static void SDLCALL on_log(void *user, int category, SDL_LogPriority priority, const char *message) {
    (void)user, (void)category, (void)priority;
    printf("  %s\n", message);
    if (!SDL_strncmp(message, "shader ", 7)) failures++;
}

void shader_check(int ok, const char *what, int line) {
    if (!ok) printf("FAIL %s, line %d: %s\n", NAMES[current], line, what), failures++;
}

static SDL_Surface *draw(const Uint32 *px, int w, int h, float zoom, int which) {
    static const int grid[4] = {1, 1, 0, 0};
    const int W = (int)(w * zoom), H = (int)(h * zoom);
    const SDL_FRect src = {0, 0, (float)w, (float)h}, dst = {0, 0, (float)W, (float)H};
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    SDL_Texture *out = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, W, H);
    SDL_Surface *got = NULL;
    if (tex && out && SDL_UpdateTexture(tex, NULL, px, w * (int)sizeof px[0]) && SDL_SetRenderTarget(ren, out)) {
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        shaders_draw(ren, which, tex, &src, &dst, grid);
        got = SDL_RenderReadPixels(ren, NULL);
    }
    SDL_Surface *rgb = got ? SDL_ConvertSurface(got, SDL_PIXELFORMAT_RGB24) : NULL;
    if (!rgb) {
        printf("FAIL %s: no picture: %s\n", NAMES[which], SDL_GetError());
        exit(1);
    }
    SDL_DestroySurface(got);
    SDL_SetRenderTarget(ren, NULL);
    SDL_DestroyTexture(tex), SDL_DestroyTexture(out);
    return rgb;
}
SDL_Surface *shader_draw(const Uint32 *px, int w, int h, float zoom) { return draw(px, w, h, zoom, current); }
SDL_Surface *plain_draw(const Uint32 *px, int w, int h, float zoom) { return draw(px, w, h, zoom, SHADER_NONE); }

static const Uint8 *at(const SDL_Surface *s, int x, int y) { return (const Uint8 *)s->pixels + y * s->pitch + x * 3; }

static void mean(const SDL_Surface *s, int x0, int y0, int w, int h, double rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            for (int c = 0; c < 3; c++) rgb[c] += at(s, x, y)[c] / (double)(w * h);
}

double brightness(const SDL_Surface *s, int x, int y, int w, int h) {
    double rgb[3];
    mean(s, x, y, w, h, rgb);
    return (rgb[0] + rgb[1] + rgb[2]) / 3;
}

long differences(const SDL_Surface *a, const SDL_Surface *b) {
    long n = 0;
    for (int y = 0; y < a->h; y++)
        for (int x = 0; x < a->w; x++)
            for (int c = 0; c < 3; c++) n += SDL_abs(at(a, x, y)[c] - at(b, x, y)[c]) > 8;
    return n;
}

enum { SIZE = 32, ZOOM = 8 };

void check_scanlines(void) {
    static Uint32 px[SIZE * SIZE];
    SDL_memset(px, 0xFF, sizeof px);
    SDL_Surface *s = shader_draw(px, SIZE, SIZE, ZOOM);
    /* the middle four lines, over whole texels (and masks) across; from edge to edge, so a curve's shift does not matter */
    int swings = 0;
    for (int line = SIZE / 2 - 2; line < SIZE / 2 + 2; line++) {
        double lo = 255, hi = 0;
        for (int y = 0; y < ZOOM; y++) {
            const double b = brightness(s, 14 * ZOOM, line * ZOOM + y, 4 * ZOOM, 1);
            lo = SDL_min(lo, b), hi = SDL_max(hi, b);
        }
        swings += lo < 0.9 * hi;
    }
    CHECK(swings == 4);
    SDL_DestroySurface(s);
}

/* What every shader must do: four squares, red, green, blue and white, stay
 * where they are, with a black diagonal where they meet (an even square has
 * nothing for a shader to change). */
static void check_picture(const ShaderTest *own) {
    static const Uint8 COLOUR[4][3] = {{220, 20, 20}, {20, 220, 20}, {20, 20, 220}, {220, 220, 220}};
    static Uint32 px[SIZE * SIZE];
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            const Uint8 *c = COLOUR[(y >= SIZE / 2) * 2 + (x >= SIZE / 2)];
            px[y * SIZE + x] = x == y && x >= 12 && x < 20 ? 0 : (Uint32)c[0] << 16 | (Uint32)c[1] << 8 | c[2];
        }
    SDL_Surface *s = shader_draw(px, SIZE, SIZE, ZOOM), *plain = plain_draw(px, SIZE, SIZE, ZOOM);
    const long differs = differences(s, plain);
    printf("%-10s", NAMES[current]);
    for (int q = 0; q < 4; q++) {  /* each square's mean over 8 x 8 whole texels, away from its edges */
        double rgb[3], lit = 255, dark = 0;
        mean(s, (q % 2 * 16 + 4) * ZOOM, (q / 2 * 16 + 4) * ZOOM, 8 * ZOOM, 8 * ZOOM, rgb);
        printf("  %3.0f %3.0f %3.0f", rgb[0], rgb[1], rgb[2]);
        /* scanlines and masks darken: the square's own colours at least 60, and twice the others */
        for (int c = 0; c < 3; c++)
            if (COLOUR[q][c] > 100) lit = SDL_min(lit, rgb[c]);
            else dark = SDL_max(dark, rgb[c]);
        if (lit < 60 || lit < 2 * dark) printf(" <- FAIL"), failures++;
    }
    printf("  %ld differ from none\n", differs);
    if (current == SHADER_NONE || (own && own->plain_at_whole_zoom)) CHECK(!differs);
    else CHECK(differs);  /* drawn as none: it did not run */
    SDL_DestroySurface(s), SDL_DestroySurface(plain);
}

int main(int argc, char **argv) {
    (void)argc, (void)argv;
    SDL_SetLogOutputFunction(on_log, NULL);
#if !defined(_WIN32) && !defined(__APPLE__)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");  /* Vulkan without a display */
#endif
    ren = SDL_Init(SDL_INIT_VIDEO) ? shaders_renderer(NULL, NULL) : NULL;
    SDL_GPUDevice *device = ren ? SDL_GetGPURendererDevice(ren) : NULL;
    if (!device) {
        const char *strict = SDL_getenv("RETROCAST_STRICT");
        printf("no GPU renderer: %s\n", SDL_GetError());
        return strict && !SDL_strcmp(strict, "1") ? 1 : 77;
    }
    printf("%s, %s\n", SDL_GetGPUDeviceDriver(device),
           SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_NAME_STRING, "unnamed device"));
    for (current = SHADER_NONE; current < SHADER_COUNT; current++) {
        const ShaderTest *own = current ? shader_tests[current - 1] : NULL;
        check_picture(own);
        if (own && own->run) own->run();
    }
    shaders_quit(ren);
    SDL_DestroyRenderer(ren);
    SDL_Quit();
    if (!failures) puts("shaders on the GPU: all checks passed");
    return failures != 0;
}
