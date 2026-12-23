/* Random display lists for n64_tests.c and rdp_gpu_test.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

enum { LISTS = 64, FRAMEBUFFERS = 0x200000, TEXTURES = 0x100000, LIST = 0x700000 };
static uint32_t seed;
static uint8_t *list;
static uint32_t textures = TEXTURES;

static uint32_t rnd(uint32_t below)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 4) % below;
}

/* Several at once: C does not order the calls within one expression. */
static uint32_t q[8];
static void draw_numbers(void)
{
    for (int i = 0; i < 8; ++i) q[i] = rnd(0x10000000);
}

static void put(uint32_t v)
{
    for (int i = 24; i >= 0; i -= 8) *list++ = (uint8_t)(v >> i);
}
static void put2(uint32_t a, uint32_t b) { put(a); put(b); }

/* Two 16-bit numbers from -k to k. */
static void slopes(uint32_t k)
{
    uint32_t a = rnd(2 * k + 1) - k, b = rnd(2 * k + 1) - k;
    put(a << 16 | (b & 0xffff));
}

/* Four attributes: whole parts of the start and the slope in x, fractions, the slopes along the edge and in y. */
static void attributes(uint32_t a, uint32_t b, uint32_t k)
{
    put2(a, b);
    slopes(k); slopes(k);
    for (int i = 0; i < 4; ++i) put(rnd(0x10000000) * 16);
    for (int i = 0; i < 4; ++i) slopes(k);
    for (int i = 0; i < 4; ++i) put(rnd(0x10000000) * 16);
}

static void triangle(uint32_t tile)
{
    int32_t x[3], y[3];
    for (int i = 0; i < 3; ++i) {
        x[i] = (int32_t)rnd(80 << 16) - (8 << 16);
        y[i] = (int32_t)rnd(320) - 32;
        for (int k = i; k > 0 && y[k] < y[k - 1]; --k) {
            int32_t t = x[k]; x[k] = x[k - 1]; x[k - 1] = t;
            t = y[k]; y[k] = y[k - 1]; y[k - 1] = t;
        }
    }
    int32_t dh = (x[2] - x[0]) / (y[2] - y[0] + 1), dm = (x[1] - x[0]) / (y[1] - y[0] + 1), dl = (x[2] - x[1]) / (y[2] - y[1] + 1);
    uint32_t kind = 8 + rnd(8), level = rnd(3);
    put2(kind << 24 | (uint32_t)(dm > dh) << 23 | level << 19 | tile << 16 | (y[2] & 0x3fff),
         (uint32_t)(y[1] & 0x3fff) << 16 | (y[0] & 0x3fff));
    put2((uint32_t)x[1], (uint32_t)(dl * 4));
    put2((uint32_t)(x[0] - dh * (y[0] & 3)), (uint32_t)(dh * 4));
    put2((uint32_t)(x[0] - dm * (y[0] & 3)), (uint32_t)(dm * 4));
    uint32_t a = rnd(0x1000000) & 0xff00ff;
    if (kind & 4) attributes(a, a >> 1 & 0xff00ff, 9);
    if (kind & 2) attributes(a * 8, (0x1000 + rnd(0x6000)) << 16, 150);
    if (kind & 1) {
        put(rnd(0x8000) << 16);
        for (int i = 0; i < 3; ++i) slopes(300);
    }
}

/* Clears a 64 x 64 framebuffer and its depths, loads two textures and draws three primitives in random modes. */
static void display_list(uint32_t frame)
{
    static const uint8_t formats[9][2] = {{0, 2}, {0, 3}, {3, 1}, {3, 2}, {4, 0}, {4, 1}, {2, 0}, {2, 1}, {3, 0}};
    static const uint8_t targets[4] = {0 << 2 | 2, 0 << 2 | 3, 3 << 2 | 2, 4 << 2 | 1};
    uint32_t cycle = rnd(5) % 3, target = targets[cycle == 2 ? 0 : rnd(4)], tlut = rnd(4) == 0;
    put2(0x2d000000, 64 << 14 | ((target & 7) == 3 ? 32 : 64) << 2);
    put2(0x2f300000, 0);
    put2(0x3f10003f, frame + 0x2000); put2(0x37000000, 0xfffcfffc); put2(0x360fc0fc, 0);
    put2(0x3f10003f, frame); put2(0x37000000, rnd(0x10000000) * 16); put2(0x360fc0fc, 0);
    put2(0x3f00003f | target << 19, frame); put2(0x3e000000, frame + 0x2000);
    put2(0x3d100000, textures + rnd(0x1000) * 8); put2(0x35100100, 0x07000000); put2(0x30000000, 0x073fc000);
    for (uint32_t t = 0; t < 3; ++t) {
        uint32_t k = tlut ? 6 + rnd(2) : cycle == 2 ? 0 : rnd(9), format = formats[k][0], size = formats[k][1];
        uint32_t loaded = size ? size : 1, width = size ? 32 : 16, line = size == 3 ? 8 : 2 << size, tmem = t * 128;
        put2(0x3d000000 | format << 21 | loaded << 19 | (width - 1), textures + rnd(0xe00) * 16);
        put2(0x35000000 | format << 21 | loaded << 19 | line << 9 | tmem, 0x06000000);
        if (rnd(2)) put2(0x34000000, 0x06000000 | (width - 1) << 14 | 15 << 2);
        else put2(0x33000000, 0x06000000 | (width * 16 - 1) << 12 | 2048 / (width << loaded >> 4));
        draw_numbers();
        uint32_t wrap = q[0] % 4 << 18 | q[1] % 6 << 14 | q[2] % 3 << 10 | q[3] % 4 << 8 | q[4] % 6 << 4 | q[5] % 3;
        put2(0x35000000 | format << 21 | size << 19 | line << 9 | tmem, t << 24 | q[6] % 16 << 20 | wrap);
        put2(0x32000000 | (k + 1) << 12 | k * 2, t << 24 | (k + 125) << 12 | (k * 2 + 60));
    }
    for (int i = 0; i < 3; ++i) {
        static const uint8_t dithers[3] = {0, 1, 3};             /* 2 is noise */
        draw_numbers();
        uint32_t lod = cycle == 1 && q[0] % 3 == 0, high = cycle << 20 | q[1] % 2 << 19 | lod << 16 | tlut << 15 | q[2] % 4 << 12;
        uint32_t filters = q[3] % 8 ? 3u << 10 : 0, dither = dithers[q[4] % 3] << 6 | dithers[q[5] % 3] << 4;
        uint32_t low = (q[6] & 0x3fff) << 2 | (q[7] % 3 == 0), blend = rnd(3) ? 0x00500000 : rnd(0x10000) << 16;
        put2(0x2f000000 | high | filters | dither, cycle == 2 ? low & 1 : blend | low);
        /* the combiner: neither noise nor, in the first cycle, a result there is not yet */
        uint32_t c[16];
        for (int k = 0; k < 16; ++k) c[k] = 1 + rnd(k % 8 == 2 ? 5 : 6);
        put2(0x3c000000 | c[0] << 20 | c[2] << 15 | c[4] << 12 | c[6] << 9 | c[8] << 5 | c[10],
             c[1] << 28 | c[9] << 24 | c[12] << 21 | c[14] << 18 | c[3] << 15 | c[5] << 12 | c[7] << 9 | c[11] << 6 | c[13] << 3 | c[15]);
        draw_numbers();                                          /* blend, fog, primitive, environment; depth */
        for (uint32_t k = 0; k < 4; ++k) put2((0x38 + k) << 24 | (k == 2 ? q[4] % 0x2000 : 0), q[k] * 16);
        put2(0x2e000000, q[5] % 0x8000 << 16 | 1u << q[6] % 16);
        draw_numbers();
        if (cycle == 2 || rnd(3) == 0) {
            uint32_t x = q[0] % 120, y = q[1] % 120, step = cycle == 2 ? 4096 : 1024 - q[2] % 700;
            put2(0x24000000 | (x + 4 + q[3] % 150) << 12 | (y + 4 + q[4] % 150), q[5] % 2 << 24 | x << 12 | y);
            put2(q[6] % 1024 << 16 | q[7] % 1024, step << 16 | 1024);
        } else {
            triangle(rnd(2));
        }
        put2(0x27000000, 0);
    }
}

/* The same lists drawn by angrylion's renderer give these hashes
 * (docs/verification-log.md): the framebuffers and depths, and the picture. */
static unsigned times;                                            /* n64_scale's */
static bool (*lists_gpu)(n64_scaled *s, const void *drawing);     /* and who draws the scaled copy, if not the processor */
static void *lists_context;
static int rdp_lists(N64 *n, uint32_t first, bool at_once)
{
    static const uint32_t vi[14] = {0x13012, FRAMEBUFFERS + 640, 320, 2, 0, 0x03e52239, 0x20d, 0xc15, 0x0c150c15,
                                    0x006c02ec, 0x002501ff, 0x000e0204, 0x155, 0x2aa};
    memset(n, 0, sizeof *n);
    n->rdram = calloc(1, N64_RDRAM);
    n->hidden = malloc(N64_RDRAM / 2);
    n->picture = malloc(640 * 288 * sizeof *n->picture);
    CHECK(n->rdram && n->hidden && n->picture);
    memset(n->hidden, 3, N64_RDRAM / 2);
    CHECK(n64_scale(n, times));
    n->scaled.least = 0;
    n->scaled.gpu = lists_gpu;
    n->scaled.gpu_context = lists_context;
    seed = first;
    for (uint32_t i = 0; i < 0x20000; ++i) n->rdram[TEXTURES + i] = (uint8_t)rnd(256);
    list = n->rdram + LIST;
    for (uint32_t i = 0; i < LISTS; ++i) display_list(FRAMEBUFFERS + i * 0x4000);
    put2(0x29000000, 0);
    rdp_init();
    dpc_write(n, 0, LIST);
    for (uint32_t end = LIST + 8; at_once && end < (uint32_t)(list - n->rdram); end += 8) {
        dpc_write(n, 1, end);
        rdp_flush(n);
    }
    dpc_write(n, 1, (uint32_t)(list - n->rdram));
    CHECK(n->rdp.primitives == LISTS * 5);
    memcpy(n->vi, vi, sizeof vi);
    vi_scanout(n);
    return 0;
}
