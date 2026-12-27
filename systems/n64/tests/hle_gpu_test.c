/* The window's card for fast graphics (gpu/hle_gpu.c): drawings whose colours are known, in the console's pixels, at 1x and 4x.
 * With a ROM, compare pictures beside the accurate machine. Without a GPU it is skipped (77), or fails with RETROCAST_STRICT=1. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#include "file.h"
#include "hle_gpu.h"
#include "n64_play.h"

enum { W = 64, H = 48, RED = 0xff0000ff, GREEN = 0xff00ff00, BLUE = 0xffff0000, FAR = 0x3ffff };  /* a colour as bytes: RGBA */
static hle_card *c;
static uint8_t rgba[W * H * 4];
static int failures;
#define CHECK(x) do { if (!(x)) printf("FAIL: line %d: %s\n", __LINE__, #x), ++failures; } while (0)

static bool is(const uint8_t *p, uint32_t color)
{
    for (int i = 0; i < 4; ++i) if (abs(p[i] - (int)(color >> 8 * i & 255)) > 2) return printf("  %02x%02x%02x%02x\n", p[3], p[2], p[1], p[0]), false;
    return true;
}
static const uint8_t *at(unsigned x, unsigned y) { return rgba + (y * W + x) * 4; }

/* A dot of the picture, 0x00RRGGBB: near this */
static bool dot(uint32_t rgb, uint32_t color)
{
    for (int i = 0; i < 24; i += 8) if (abs((int)(rgb >> i & 255) - (int)(color >> i & 255)) > 2) return printf("  %06x\n", (unsigned)rgb), false;
    return !(rgb >> 24);
}

static hle_draw fill(uint32_t kind, uint32_t first, uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    return (hle_draw){.kind = kind, .first = first, .x = x, .y = y, .width = width, .height = height};
}

/* The left half of a rectangle of 32 x 24 from the top left, or all of it: `right` columns, at a depth */
static void corners(hle_vertex v[6], float right, float depth, uint32_t shade)
{
    for (int i = 0; i < 6; ++i) {
        const float x = (float)("011010"[i] - '0'), y = (float)("001011"[i] - '0');
        v[i] = (hle_vertex){.at = {x * right, y * 24, depth, 1}, .st = {x, y}};
        memcpy(v[i].shade, &shade, 4);
    }
}
static const hle_pipeline shaded = {.color = {{0}, {HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_SHADE}}, .alpha = {{0}, {HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_SHADE}}, .blend = {{0, 4, 0, 3}, {0, 4, 0, 3}}};

/* A rectangle of a colour at a depth over a red picture whose depth is `was`; what is at its middle */
static const uint8_t *layer(uint32_t was, uint32_t mode, float depth, uint32_t shade)
{
    hle_vertex v[6];
    corners(v, 32, depth, shade);
    const hle_draw d[] = {fill(HLE_FILL_DEPTH, was, 0, 0, W, H), fill(HLE_FILL_COLOR, RED, 0, 0, W, H),
                          {.kind = HLE_TRIANGLES, .count = 6, .depth = mode, .width = W, .height = H}};
    c->draw(c, d, 3, v, 6);
    c->read(c, 0, rgba);
    return at(16, 12);
}

static void drawings(unsigned times)
{
    static uint32_t rgb[640 * 240 * 4 * 4];
    hle_vertex v[12];
    c->image(c, 0, W, H);
    c->read(c, 0, rgba);
    CHECK(is(at(5, 5), 0xff000000));                             /* a new image is black */
    c->pipeline(c, 0, &shaded);

    /* its depths come back: a rectangle's, and a fill's beside it */
    if (c->depth) {
        layer(0x3ffff, HLE_Z_TEST | HLE_Z_WRITE, 0.75f, GREEN);
        c->depth(c, 0, rgba);
        const uint8_t *in = at(31, 23), *out = at(32, 23);
        CHECK(SDL_abs((in[0] | in[1] << 8 | in[2] << 16) - 0xc00000) < 4 && out[0] == 255 && out[1] == 255 && out[2] == 255);
    } else {
        SDL_Log("this card does not give its depths back");
    }

    /* a fill's edges, and a triangle's behind it, which a scissor cuts */
    corners(v, 32, 0.5f, GREEN);
    const hle_draw first[] = {fill(HLE_FILL_COLOR, RED, 0, 0, W, H), fill(HLE_FILL_COLOR, BLUE, 40, 30, 8, 8), {.kind = HLE_TRIANGLES, .count = 6, .x = 4, .y = 3, .width = 20, .height = H}};
    c->draw(c, first, 3, v, 6);
    c->read(c, 0, rgba);
    CHECK(is(at(39, 30), RED) && is(at(40, 30), BLUE) && is(at(47, 37), BLUE) && is(at(48, 37), RED) && is(at(40, 29), RED));
    CHECK(is(at(3, 10), RED) && is(at(4, 10), GREEN) && is(at(10, 2), RED) && is(at(10, 3), GREEN) && is(at(23, 23), GREEN) && is(at(24, 10), RED) && is(at(10, 24), RED));

    /* depth: nothing asked, nearer, farther, too far to be drawn, unless it is told so */
    CHECK(is(layer(0, 0, 0.5f, GREEN), GREEN));
    CHECK(is(layer(FAR, HLE_Z_TEST, 0.5f, GREEN), GREEN));
    CHECK(is(layer(FAR / 4, HLE_Z_TEST, 0.5f, GREEN), RED));
    CHECK(is(layer(FAR, HLE_Z_WRITE, 1.5f, GREEN), RED));
    CHECK(is(layer(FAR, HLE_Z_WRITE | HLE_Z_CLAMP, 1.5f, GREEN), GREEN));
    /* a decal lies on what is there, or less than 2^-12 from it here and 2^-15 far away, and on nothing else; also when the 255 marks have been used up */
    const uint32_t middle = FAR / 8 * 5, far = FAR / 16 * 15;
    const float at_middle = (float)middle / FAR, at_far = (float)far / FAR;
    for (int side = -1; side < 2; side += 2) {
        CHECK(is(layer(middle, HLE_Z_DECAL, at_middle + (float)side / 5000, GREEN), GREEN));
        CHECK(is(layer(middle, HLE_Z_DECAL, at_middle + (float)side / 3000, GREEN), RED));
        CHECK(is(layer(far, HLE_Z_DECAL, at_far + (float)side / 50000, GREEN), GREEN));
        CHECK(is(layer(far, HLE_Z_DECAL, at_far + (float)side / 10000, GREEN), RED));
    }
    CHECK(is(layer(middle, HLE_Z_DECAL, at_middle, GREEN), GREEN));
    bool none = true;
    for (int i = 0; i < 256; ++i) none &= is(layer(middle, HLE_Z_DECAL, at_middle - 1 / 3000.0f, GREEN), RED);
    CHECK(none);
    /* more where it is steep, at any resolution as from one of the console's pixels to the next, here 1/2000 */
    for (int side = -1; side < 2; ++side) {
        corners(v, 32, 0.9f, RED);
        corners(v + 6, 32, 0.9f + (float)side / 2500, GREEN);
        for (unsigned i = 0; i < 12; ++i) v[i].at[2] += v[i].at[0] / 2000;
        const hle_draw steep[] = {fill(HLE_FILL_DEPTH, FAR, 0, 0, W, H), {.kind = HLE_TRIANGLES, .count = 6, .depth = HLE_Z_TEST | HLE_Z_WRITE, .width = W, .height = H},
                                  {.kind = HLE_TRIANGLES, .first = 6, .count = 6, .depth = HLE_Z_DECAL, .width = W, .height = H}};
        c->draw(c, steep, 3, v, 12);
        c->read(c, 0, rgba);
        CHECK(is(at(16, 12), GREEN) && is(at(2, 20), GREEN) && is(at(30, 3), GREEN));
    }
    /* a clear of the depth leaves the colours, and what follows it is where it was */
    corners(v, 32, 0.5f, GREEN);
    const hle_draw cleared[] = {fill(HLE_FILL_COLOR, BLUE, 0, 0, W, H), {.kind = HLE_TRIANGLES, .count = 3, .width = W, .height = H}, fill(HLE_FILL_DEPTH, FAR, 0, 0, W, H),
                                {.kind = HLE_TRIANGLES, .first = 3, .count = 3, .depth = HLE_Z_TEST, .width = W, .height = H}};
    c->draw(c, cleared, 4, v, 6);
    c->read(c, 0, rgba);
    CHECK(is(at(2, 2), GREEN) && is(at(30, 22), GREEN) && is(at(40, 40), BLUE));

    /* half of the picture behind a pixel, by its alpha times 31 / 32; and alpha compared with the vertices' */
    hle_pipeline p = shaded;
    p.blends = 1;
    memcpy(p.blend[1], (uint8_t[4]){0, 0, 1, 0}, 4);
    c->pipeline(c, 1, &p);
    c->pipeline(c, 0, &p);
    CHECK(is(layer(0, 0, 0.5f, 0x8000ff00), 0xff007c83));
    p = shaded;
    p.test = 1;
    c->pipeline(c, 0, &p);
    corners(v, 32, 0.5f, 0x4000ff00);
    corners(v + 6, 32, 0.5f, 0x80ff0000);
    for (int i = 0; i < 12; ++i) v[i].test = 0x60, v[i].at[1] += i < 6 ? 0 : 24;
    const hle_draw tested[] = {fill(HLE_FILL_COLOR, RED, 0, 0, W, H), {.kind = HLE_TRIANGLES, .count = 12, .width = W, .height = H}};
    c->draw(c, tested, 2, v, 12);
    c->read(c, 0, rgba);
    CHECK(is(at(16, 12), RED) && is(at(16, 36), 0xffff0000));

    /* two textures, the second's place moved by half: the first times one half and the second; repeated, mirrored and clamped */
    static const uint32_t halves[4] = {RED, BLUE, RED, BLUE}, grey[4] = {0xff404040, 0xff808080, 0xff404040, 0xff808080};
    c->texture(c, 3, 0, 1, (const uint8_t *)halves, 2, 2);
    c->texture(c, 4, 0, 1, (const uint8_t *)grey, 2, 2);
    p = shaded;
    p.second = 1;
    p.two = 1;
    memcpy(p.color[0], (uint8_t[4]){HLE_TEXEL, HLE_ZERO, HLE_PRIM, HLE_ZERO}, 4);
    memcpy(p.color[1], (uint8_t[4]){HLE_TEXEL1, HLE_ZERO, HLE_ONE, HLE_COMBINED}, 4);
    memcpy(p.alpha[1], (uint8_t[4]){HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_ONE}, 4);
    c->pipeline(c, 0, &p);
    corners(v, 64, 0.5f, 0);
    for (int i = 0; i < 6; ++i) v[i].st[0] *= 2, memset(v[i].prim, 128, 4);
    hle_draw textured = {.kind = HLE_TRIANGLES, .count = 6, .width = W, .height = H, .texture = 3, .texture1 = 4, .st1 = {1, 1, 0.5f, 0}};
    static const struct { uint32_t how; uint32_t colors[4]; } wraps[] = {{HLE_REPEAT, {0xff8080ff, 0xffbf4040, 0xff8080ff, 0xffbf4040}}, {HLE_MIRROR, {0xff8080ff, 0xffbf4040, 0xffff8080, 0xff4040bf}},
                                                                         {HLE_CLAMP, {0xff8080ff, 0xffbf4040, 0xffff8080, 0xffbf4040}}};
    for (int i = 0; i < 3; ++i) {
        textured.sampling = wraps[i].how;
        c->draw(c, &textured, 1, v, 6);
        c->read(c, 0, rgba);
        for (unsigned k = 0; k < 4; ++k) CHECK(is(at(8 + 16 * k, 6), wraps[i].colors[k]));
    }

    /* the level of detail: a texture of 32 texels over 32 pixels is its first, over 16 its second and over 8 its third */
    p = shaded;
    p.lod = HLE_LODS | HLE_LEVELS;
    p.second = 1;
    memcpy(p.color[1], (uint8_t[4]){HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_TEXEL}, 4);
    c->pipeline(c, 0, &p);
    static const uint32_t levels[3] = {RED, GREEN, BLUE};
    static uint32_t texels[32 * 32];
    for (unsigned k = 0; k < 3; ++k) {
        for (unsigned i = 0; i < SDL_arraysize(texels); ++i) texels[i] = levels[k];
        c->texture(c, 5, k, 3, (const uint8_t *)texels, 32u >> k, 32u >> k);
    }
    for (unsigned k = 0; k < 3; ++k) {
        corners(v, (float)(32u >> k), 0.5f, 0xff000000);
        const hle_draw d = {.kind = HLE_TRIANGLES, .count = 6, .width = W, .height = H, .texture = 5, .texture1 = 5, .st1 = {1, 1}, .lod = {32 * 32.5f, 0, 2, 0}};
        c->draw(c, &d, 1, v, 6);
        c->read(c, 0, rgba);
        CHECK(is(at(4, 12), levels[k]));
    }

    /* what others drew: where its alpha is not 0, and that says whether the pixel is covered */
    static uint32_t over[W * H];
    c->texture(c, 6, 0, 1, (const uint8_t *)over, W, H);         /* another of its size */
    over[0] = GREEN, over[1] = 0x800000ff, over[W] = BLUE;
    c->texture(c, HLE_TEXTURES, 0, 1, (const uint8_t *)over, W, H);
    const hle_draw painted[] = {fill(HLE_FILL_COLOR, 0xff808080, 0, 0, W, H), fill(HLE_PAINT, 0, 0, 0, W, H)};
    c->draw(c, painted, 2, NULL, 0);
    c->read(c, 0, rgba);
    CHECK(is(at(0, 0), GREEN) && is(at(1, 0), 0x000000ff) && is(at(2, 0), 0xff808080) && is(at(0, 1), BLUE));

    /* many textures of one size, of which one is replaced by a larger one and one comes after that; each drawn by itself */
    p = shaded;
    memcpy(p.color[1], (uint8_t[4]){HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_TEXEL}, 4);
    c->pipeline(c, 0, &p);
    for (uint32_t k = 0; k < 42; ++k) {
        const uint32_t id = k == 40 ? 107 : 100 + k, size = k == 40 ? 16 : 8;
        for (unsigned i = 0; i < SDL_arraysize(texels); ++i) texels[i] = 0xff000000 | (k * 5 + 10) * 0x000103u;
        c->texture(c, id, 0, 1, (const uint8_t *)texels, size, size);
    }
    for (uint32_t k = 0; k < 42; ++k) {
        if (k == 7) continue;
        corners(v, 1, 0.5f, 0xff000000);
        for (int i = 0; i < 6; ++i) v[i].at[0] += (float)k;
        c->draw(c, &(hle_draw){.kind = HLE_TRIANGLES, .count = 6, .width = W, .height = H, .texture = k == 40 ? 107 : 100 + k}, 1, v, 6);
    }
    c->read(c, 0, rgba);
    for (uint32_t k = 0; k < 42; ++k) if (k != 7) CHECK(is(at(k, 12), 0xff000000 | (k * 5 + 10) * 0x000103u));

    /* a second image of the size has the same depth; and one of another size its own */
    c->image(c, 1, W, H);
    c->image(c, 2, W / 2, H);
    c->pipeline(c, 0, &shaded);
    corners(v, 32, 0.5f, GREEN);
    hle_draw shared[] = {fill(HLE_FILL_DEPTH, FAR / 4, 0, 0, W, H), {.kind = HLE_TRIANGLES, .image = 1, .count = 6, .depth = HLE_Z_TEST, .width = W, .height = H}};
    c->draw(c, shared, 2, v, 6);
    c->read(c, 1, rgba);
    CHECK(is(at(16, 12), 0xff000000));
    shared[1].image = 2;
    c->draw(c, shared, 2, v, 6);
    c->read(c, 2, rgba);
    CHECK(is(rgba + (12 * W / 2 + 16) * 4, GREEN));

    /* the picture: a part of the image, half as bright, on a part of the screen, 8 dots a pixel and so without a blur; the same again; none; the machine's own */
    const hle_draw screen[] = {fill(HLE_FILL_COLOR, RED, 0, 0, W, H), fill(HLE_FILL_COLOR, BLUE, 0, H / 2, W, H / 2)};
    c->draw(c, screen, 2, NULL, 0);
    const hle_view view = {{0, 0, 1, 1}, {0.2f, 0, 1, 1}, 0.5f, 0};
    for (int i = 0; i < 2; ++i) {
        c->show(c, 0, &view);
        SDL_memset4(rgb, 0x123456, SDL_arraysize(rgb));
        CHECK(hle_gpu_picture(c, rgb));
        const uint32_t row = 640 * times, x = row / 5;
        CHECK(!rgb[0] && !rgb[x - 1] && dot(rgb[x], 0x800000) && rgb[x] == rgb[row - 1]);
        CHECK(rgb[row * (120 * times - 1) + x] == rgb[x] && dot(rgb[row * 120 * times + x], 0x000080) && rgb[row * 240 * times - 1] == rgb[row * 120 * times + x]);
    }
    c->show(c, 0, NULL);
    CHECK(hle_gpu_picture(c, rgb) && !rgb[640 * times - 1]);
    c->show(c, 0, &view);
    CHECK(hle_gpu_picture(c, rgb) && dot(rgb[640 * times - 1], 0x800000));
    c->draw(c, screen, 1, NULL, 0);
    c->show(c, 0, &view);
    CHECK(hle_gpu_picture(c, rgb) && dot(rgb[640 * times * 240 * times - 1], 0x800000));
    c->draw(c, &(hle_draw){.kind = HLE_FILL_COLOR, .first = GREEN, .width = W, .height = H}, 1, NULL, 0);
    c->show(c, 0, &(hle_view){{0, 0, 1, 1}, {0, 0, 1, 1}, 0.25f, 1});
    CHECK(hle_gpu_picture(c, rgb) && dot(rgb[0], 0x008000));  /* the root of a quarter */
    c->picture(c, rgb, 640, 240);
    CHECK(!hle_gpu_picture(c, rgb) && !hle_gpu_failed(c));
}

/* Compare averages of 8x8 blocks so that a sharper edge counts little. */
static bool compare(const uint32_t *fast, const uint32_t *accurate, unsigned height, unsigned field)
{
    unsigned far = 0;
    double sum = 0;
    for (unsigned y = 0; y < height; y += 8)
        for (unsigned x = 0; x < 640; x += 8) {
            int diff[3] = {0};
            for (unsigned j = 0; j < 8; ++j)
                for (unsigned i = 0; i < 8; ++i) {
                    const unsigned at = (y + j) * 640 + x + i;
                    for (unsigned k = 0; k < 3; ++k)
                        diff[k] += (int)(fast[at] >> (8 * k) & 255) - (int)(accurate[at] >> (8 * k) & 255);
                }
            const double distance = (abs(diff[0]) + abs(diff[1]) + abs(diff[2])) / 192.0;
            sum += distance;
            far += distance > 24;
        }
    const unsigned blocks = 640 * height / 64;
    printf("field %u: mean %.2f, %.2f%% of blocks over 24\n", field, sum / blocks, 100.0 * far / blocks);
    return sum >= 12 * blocks || far * 100 >= 4 * blocks;
}

static int game(const char *path, bool buttons)
{
    static N64 n;
    static uint32_t fast[640 * 288];
    size_t size;
    uint8_t *rom = file_read(path, &size);
    char err[200];
    if (!rom) return fprintf(stderr, "cannot read %s\n", path), 2;
    const int failed = n64_load(&n, rom, size, err, sizeof err);
    free(rom);
    if (failed) return fprintf(stderr, "%s\n", err), 2;
    const unsigned height = n.pal ? 288 : 240;
    c = hle_gpu(1, height, SDL_getenv("RETROCAST_GPU_DRIVER"));
    if (!c || !hle_open(&n, c, true)) {
        n64_free(&n);
        return fprintf(stderr, "cannot open the graphics card: %s\n", SDL_GetError()), 2;
    }
    unsigned pictures = 0, flagged = 0;
    for (unsigned f = 0; f < 1440; ++f) {
        if (buttons) play(&n, f);
        n64_run_frame(&n);
        if ((f + 1) % 120 || !hle_gpu_picture(c, fast)) continue;
        ++pictures;
        flagged += compare(fast, n.picture, height, f + 1);
    }
    const hle_counts a = hle_counted(&n);
    const bool lost = hle_gpu_failed(c);
    printf("%u tasks, %u unrecognized, %u unknown commands (last %08x), %u/%u pictures flagged\n",
           a.tasks, a.unrecognized, a.unknown, a.last_unknown, flagged, pictures);
    n64_free(&n);
    return lost || !a.tasks || a.unrecognized || a.unknown || !pictures || flagged;
}

int main(int argc, char **argv)
{
#if !defined(_WIN32) && !defined(__APPLE__)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");             /* Vulkan without a display */
#endif
    if (argc == 2 || (argc == 3 && !SDL_strcmp(argv[2], "--play"))) return game(argv[1], argc == 3);
    if (argc != 1) return fprintf(stderr, "usage: n64_hle_gpu_test [ROM [--play]]\n"), 2;
    for (unsigned times = 1; times <= 4; times *= 4) {
        c = hle_gpu(times, 240, SDL_getenv("RETROCAST_GPU_DRIVER"));
        if (!c) {
            printf("no GPU: %s\n", SDL_GetError());
            return SDL_getenv("RETROCAST_STRICT") && !SDL_strcmp(SDL_getenv("RETROCAST_STRICT"), "1") ? 1 : 77;
        }
        drawings(times);
        c->close(c);
    }
    puts(failures ? "FAILED" : "fast graphics in the window: checks passed");
    return failures != 0;
}
