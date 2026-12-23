/* The N64 machine's self-checks: the three ROM byte orders, the refusals
 * a broken file gets, a pad read through the PIF's joybus, the save chips
 * and the Controller Pak, the sound, a small RSP program, random RSP instructions, and random display lists drawn by the RDP and shown by the VI. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "pif.h"
#include "save.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static uint32_t word(const N64 *n, unsigned a)
{
    return (uint32_t)n->sp_mem[a] << 24 | (uint32_t)n->sp_mem[a + 1] << 16 | (uint32_t)n->sp_mem[a + 2] << 8 | n->sp_mem[a + 3];
}

/* The vector unit, a delay slot, an unaligned load across DMEM's end and BREAK. */
static void microcode(N64 *n, const uint32_t *code, unsigned count)
{
    for (unsigned i = 0; i < 4 * count; ++i) n->sp_mem[0x1000 + i] = (uint8_t)(code[i / 4] >> (24 - 8 * (i % 4)));
}

static int rsp_small(N64 *n)
{
    static const uint32_t code[] = {
        0xc8012000,  /* lqv v1[0], 0(r0) */
        0xc8022001,  /* lqv v2[0], 16(r0) */
        0x4a0208d0,  /* vadd v3, v1, v2 */
        0x4b020900,  /* vmulf v4, v1, v2[0] */
        0xe8032002,  /* sqv v3[0], 32(r0) */
        0xe8042003,  /* sqv v4[0], 48(r0) */
        0x4b010170,  /* vrcp v5[0], v1[0] */
        0x4b0109b2,  /* vrcph v6[1], v1[0] */
        0x48042800,  /* mfc2 r4, v5[0] */
        0x48053100,  /* mfc2 r5, v6[2] */
        0x10000002,  /* b over the next but one */
        0x24060055,  /* addiu r6, r0, 0x55 (the delay slot) */
        0x24060066,  /* addiu r6, r0, 0x66 (skipped) */
        0x8c070ffe,  /* lw r7, 0xffe(r0) */
        0x0000000d,  /* break */
    };
    microcode(n, code, sizeof code / 4);
    static const uint8_t in[32] = {0, 1, 0x7f, 0xff, 0x80, 0, 0x40, 0, [16] = 0x40, 0, 0, 1, 0xff, 0xff, 0x40, 0};
    memcpy(n->sp_mem, in, sizeof in);
    n->sp_mem[0xffe] = 0xab;
    n->sp_mem[0xfff] = 0xcd;
    rsp_init();
    rsp_set_pc(&n->rsp, 0);
    n->sp_status = 64;                                           /* running, an interrupt on BREAK */
    rsp_run(n, 1000);
    CHECK((n->sp_status & 3) == 3 && (n->mi_intr & MI_SP) && n->rsp.pc == sizeof code);
    CHECK(word(n, 32) == 0x40017fff && word(n, 36) == 0x80007fff);  /* clamped both ways */
    CHECK(word(n, 48) == 0x00014000 && word(n, 52) == 0xc0002000);  /* x 0.5, rounded */
    CHECK(n->rsp.r[4] == 0xffffc000 && n->rsp.r[5] == 0x7fff);      /* 1 / 1 */
    CHECK(n->rsp.r[6] == 0x55 && n->rsp.r[7] == 0xabcd0001);
    return 0;
}

/* -- random display lists -------------------------------------------------- */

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

static uint32_t hash(const void *data, size_t size)
{
    uint32_t h = 2166136261u;
    for (const uint8_t *p = data; size--; ++p) h = (h ^ *p) * 16777619u;
    return h;
}

/* Random vector instructions, loads and stores. The hash is of what the first
 * version did, one lane at a time, which n64-systemtest checked. */
/* What a few instructions take, in RCP cycles */
static int rsp_times(N64 *n)
{
    enum { ADDIU = 0x24010001, ADDU = 0x00211021, LW = 0x8c010000, SW = 0xac030000, VADD = 0x4a031050, VADD1 = 0x4a010910 };
    static const struct { uint32_t code[3]; unsigned count, cycles; } known[] = {
        {{ADDIU, ADDIU}, 2, 2},                                  /* one of each kind a cycle */
        {{ADDIU, VADD}, 2, 1}, {{VADD, ADDIU}, 2, 1}, {{ADDIU, VADD, ADDIU}, 3, 2},
        {{ADDIU, ADDU}, 2, 2}, {{LW, ADDU}, 2, 4}, {{LW, 0, ADDU}, 3, 4},  /* a loaded register */
        {{VADD, VADD}, 2, 2}, {{VADD, VADD1}, 2, 5},             /* a vector result: v1 */
        {{LW, SW}, 2, 2}, {{LW, 0, SW}, 3, 4},                   /* a store two cycles after a load */
        {{0x10000004, VADD}, 2, 2},                              /* a branch goes alone, its slot too */
    };
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i) {
        rsp_timed t;
        microcode(n, known[i].code, 3);
        n->rsp.at = 0;
        rsp_time(n, &t, 0, known[i].count);
        if (t.cycles != known[i].cycles * RSP_CYCLE) printf("sequence %u: %u\n", i, t.cycles / RSP_CYCLE);
        CHECK(t.cycles == known[i].cycles * RSP_CYCLE);
    }
    /* A taken branch to an even word, then an odd one: what is there goes alone. */
    for (unsigned odd = 0; odd < 2; ++odd) {
        rsp_timed t;
        microcode(n, (const uint32_t[]){0x10000004, 0, ADDIU, VADD}, 4);
        n->rsp.at = 0;
        rsp_time(n, &t, 0, 2);
        rsp_time_turned(&t, odd);
        n->rsp.at = t.turned[odd] - 1;
        rsp_time(n, &t, 8, 2);
        CHECK(t.cycles == (1 + odd) * RSP_CYCLE);
    }
    n->rsp.at = 0;
    return 0;
}

static int rsp_random(N64 *n)
{
    static const uint16_t edges[8] = {0, 1, 0x7fff, 0x8000, 0xffff, 0x8001, 0xfffe, 0x20};
    memset(n, 0, sizeof *n);
    rsp_init();
    rsp *s = &n->rsp;
    uint16_t *const accumulator[] = {s->acch, s->accm, s->accl}, *const flags[] = {s->vcol, s->vcoh, s->vccl, s->vcch, s->vce};
    uint32_t h = 2166136261u;
    seed = 9;
    for (unsigned t = 0; t < 200000; ++t) {
        if (t % 64 == 0) {
            for (unsigned i = 1; i < 32; ++i) s->r[i] = rnd(0x10000000) * 9;
            for (unsigned i = 0; i < 256; ++i) s->v[i / 8][i % 8] = (uint16_t)(rnd(3) ? rnd(0x10000) : edges[rnd(8)]);
            for (unsigned i = 0; i < 24; ++i) accumulator[i / 8][i % 8] = (uint16_t)(rnd(2) ? rnd(0x10000) : edges[rnd(8)]);
            for (unsigned i = 0; i < 40; ++i) flags[i / 8][i % 8] = (uint16_t)rnd(2);
            for (unsigned i = 0; i < 0x1000; ++i) n->sp_mem[i] = (uint8_t)rnd(256);
        }
        static const uint32_t kinds[8] = {0x4a000000, 0x4a000000, 0x4a000000, 0x4a000000, 0x4a000000, 0x48000000, 0xc8000000, 0xe8000000};
        unsigned k = rnd(8);
        uint32_t op = kinds[k] | rnd(k < 6 ? 0x2000000 : 0x4000000);
        for (unsigned i = 0; i < 4; ++i) n->sp_mem[0x1000 + i] = (uint8_t)(op >> (24 - 8 * i));
        s->clock = 0;
        rsp_set_pc(s, 0);
        rsp_run(n, 1);
        if (t % 16) continue;
        for (unsigned i = 0; i < 32; ++i) h = (h ^ s->r[i]) * 16777619u;
        for (unsigned i = 0; i < 256; ++i) h = (h ^ s->v[i / 8][i % 8]) * 16777619u;
        for (unsigned i = 0; i < 24; ++i) h = (h ^ accumulator[i / 8][i % 8]) * 16777619u;
        for (unsigned i = 0; i < 40; ++i) h = (h ^ flags[i / 8][i % 8]) * 16777619u;
        if (t % 1024 == 0) for (unsigned i = 0; i < 0x1000; ++i) h = (h ^ n->sp_mem[i]) * 16777619u;
    }
    if (h != 0xe620a292) return printf("FAIL: the random RSP instructions gave %08x\n", (unsigned)h), 1;
    return 0;
}

/* The same lists drawn by angrylion's renderer give these hashes
 * (docs/verification-log.md): the framebuffers and depths, and the picture. */
static unsigned times;                                            /* rdp_lists: n64_scale's */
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

/* Primitives wait in a queue: with textures loaded from where they draw, the
 * same comes out as with each drawn at once. */
static int rdp_queue(void)
{
    static N64 waiting, at_once;
    textures = FRAMEBUFFERS;
    if (rdp_lists(&waiting, 7, false) || rdp_lists(&at_once, 7, true)) return 1;
    textures = TEXTURES;
    CHECK(!memcmp(waiting.rdram, at_once.rdram, N64_RDRAM));
    CHECK(!memcmp(waiting.hidden, at_once.hidden, N64_RDRAM / 2));
    CHECK(!memcmp(waiting.rdp.last_mem, at_once.rdp.last_mem, sizeof at_once.rdp.last_mem));
    CHECK(!memcmp(waiting.rdp.last_shift, at_once.rdp.last_shift, sizeof at_once.rdp.last_shift));
    CHECK(!memcmp(waiting.rdp.tmem, at_once.rdp.tmem, sizeof at_once.rdp.tmem));
    return 0;
}

/* The scaled pass: at the console's resolution it gives RDRAM and the picture
 * again; at 2 and 4 times it leaves them alone, and its own keep their hashes. */
static int rdp_scaled(const N64 *plain)
{
    static const uint32_t known[3][2] = {{0x2af7e285, 0x2ca5a17c}, {0xc6fafe62, 0xf4e75140}, {0xf180c7e0, 0x0a492871}};
    static N64 n;
    for (unsigned log2 = 0; log2 < 3; ++log2) {
        times = 1u << log2;
        if (rdp_lists(&n, 5, false)) return 1;
        const n64_scaled *s = &n.scaled;
        static uint32_t picture[640 * 288 * 4 * 4];
        unsigned width, height;
        n64_scaled_picture(&n, picture, sizeof picture / sizeof *picture, &width, &height, NULL);
        CHECK(!memcmp(n.rdram, plain->rdram, N64_RDRAM) && !memcmp(n.hidden, plain->hidden, N64_RDRAM / 2));
        CHECK(!memcmp(n.picture, plain->picture, n.width * n.height * sizeof *n.picture));
        CHECK(width == n.width << log2 && height == n.height << log2);
        if (!log2) {
            unsigned drawn = 0;
            for (uint32_t a = FRAMEBUFFERS; a < FRAMEBUFFERS + LISTS * 0x4000; a += 64) {
                if (!s->layout[a / 64] || memcmp(s->copy + a, n.rdram + a, 64)) continue;  /* not drawn, or since drawn over unscaled */
                ++drawn;
                if (memcmp(s->plane.ram + a, n.rdram + a, 64) || memcmp(s->plane.hidden + a / 2, n.hidden + a / 2, 32))
                    return printf("FAIL: the scaled pass at 1x: %06x\n", (unsigned)a), 1;
            }
            CHECK(drawn > LISTS * 64);
            CHECK(!memcmp(picture, n.picture, n.width * n.height * sizeof *n.picture));
        }
        CHECK(!s->layout[0]);                                    /* nothing was drawn at address 0 */
        const uint32_t drawn = hash(s->plane.ram + (FRAMEBUFFERS << 2 * log2), (LISTS * 0x4000) << 2 * log2);
        uint32_t shown = 2166136261u;
        for (unsigned i = 0; i < width * height; ++i) shown = (shown ^ picture[i]) * 16777619u;
        if (drawn != known[log2][0] || shown != known[log2][1])
            return printf("FAIL: at %u times: drew %08x, showed %08x\n", times, (unsigned)drawn, (unsigned)shown), 1;

        /* what the CPU writes shows: a white picture */
        memset(n.rdram + FRAMEBUFFERS, 0xff, 320 * 2 * 242);
        for (unsigned i = 0; i < 5; ++i) vi_scanout(&n);         /* more pictures than may wait */
        n64_scaled_picture(&n, picture, sizeof picture / sizeof *picture, &width, &height, NULL);
        const unsigned middle = (height / 2) * width + width / 2;
        CHECK((picture[middle] & 0xf8f8f8) == 0xf8f8f8 && (picture[middle + width + 1] & 0xf8f8f8) == 0xf8f8f8);
        /* not waited for: that picture or the one before, here the same */
        const struct timespec past = {0};
        vi_scanout(&n);
        n64_scaled_picture(&n, picture, sizeof picture / sizeof *picture, &width, &height, &past);
        CHECK(width == n.width << log2 && (picture[middle] & 0xf8f8f8) == 0xf8f8f8);
        n64_free(&n);
    }
    times = 0;
    return 0;
}

/* A console's times for a rectangle of 320x240, from Thar0's RDP-Timing-Tests (docs/sources.md). */
static uint32_t rdp_list(N64 *n, const uint32_t *w, unsigned count)
{
    for (unsigned i = 0; i < 4 * count; ++i) n->rdram[0x600000 + i] = (uint8_t)(w[i / 4] >> (24 - 8 * (i % 4)));
    const uint64_t from = n->rdp.busy > n->cpu.cycles * 2 ? n->rdp.busy : n->cpu.cycles * 2;
    dpc_write(n, 0, 0x600000);
    dpc_write(n, 1, 0x600000 + 4 * count);
    return (uint32_t)((n->rdp.busy - from) / 3);
}

static int rdp_times(void)
{
    enum { TWO = 1 << 20, READ = 0x40, Z_READ = 0x10, Z_WRITE = 0x20, FAR = 0x400000, NEAR = 0x125800 };
    static const struct { uint32_t cycle, mode, z_addr, z, vi, cycles; } known[] = {
        {0, 0, FAR, 0xfffc, 0, 80494}, {TWO, 0, FAR, 0xfffc, 0, 157385}, {0, READ, FAR, 0xfffc, 0, 163567},
        {0, READ | Z_READ | Z_WRITE, FAR, 0xfffc, 0, 280964}, {TWO, READ | Z_READ | Z_WRITE, FAR, 0xfffc, 0, 277845},
        {0, READ | Z_READ | Z_WRITE, NEAR, 0xfffc, 0, 360029}, {0, READ | Z_READ | Z_WRITE, FAR, 0, 0, 167090},  /* one bank; behind what is there */
        {0, READ | Z_READ | Z_WRITE, FAR, 0xfffc, 0x500000, 309818}, {0, READ | Z_READ | Z_WRITE, FAR, 0xfffc, 0x14b000, 339893},
    };
    static N64 n;
    n.rdram = calloc(1, N64_RDRAM);
    n.hidden = calloc(1, N64_RDRAM / 2);
    CHECK(n.rdram && n.hidden);
    rdp_init();
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i) {
        for (uint32_t k = 0; k < 320 * 240 * 2; ++k) n.rdram[known[i].z_addr + k] = (uint8_t)(known[i].z >> (k & 1 ? 0 : 8));
        n.vi[VI_CONTROL] = known[i].vi ? 2 : 0;
        n.vi[VI_ORIGIN] = known[i].vi;
        const uint32_t setup[] = {
            0x2d000000, 320 << 14 | 240 << 2, 0x3f100000 | 319, 0x100000, 0x3e000000, known[i].z_addr, 0x3cffffff, 0xfffdf6fb,
            0x2f0000f0 | known[i].cycle, 0x204 | known[i].mode, 0x2e000000, 0x7fff0000, 0x29000000, 0,
        };
        CHECK(rdp_list(&n, setup, sizeof setup / 4) == 7 + 50);
        const uint32_t cycles = rdp_list(&n, (const uint32_t[]){0x36000000 | 320 << 14 | 240 << 2, 0, 0x29000000, 0}, 4) - 51;
        CHECK(cycles > known[i].cycles * 0.99 && cycles < known[i].cycles * 1.01);
    }
    /* what comes while it works waits; after a pause it starts when it comes */
    const uint32_t sync[] = {0x27000000, 0, 0x29000000, 0};
    CHECK(rdp_list(&n, sync, 4) == 102);
    n.cpu.cycles = n.rdp.busy;
    CHECK(rdp_list(&n, sync, 4) == 102 && n.rdp.busy == n.cpu.cycles * 2 + 306);
    free(n.rdram);
    free(n.hidden);
    return 0;
}

/* A picture of strips with edges inside pixels, blended, in each mode: at
 * twice the resolution the same, each pixel four times. */
static int rdp_strips(void)
{
    static N64 n;
    n.rdram = calloc(1, N64_RDRAM);
    n.hidden = calloc(1, N64_RDRAM / 2);
    CHECK(n.rdram && n.hidden && n64_scale(&n, 2));
    for (unsigned i = 0; i < sizeof n.rdp.tmem; ++i) n.rdp.tmem[i] = (uint8_t)rnd(256);
    n.cpu.cycles = 1000;
    for (uint32_t cycle = 0; cycle < 4; ++cycle) {
        const uint32_t edge = cycle < 2 ? 0 : 4;                 /* copy and fill draw the pixel of the right edge */
        const uint32_t set[] = {0xff10013f, 0x200000, 0xed000000, 0x5003c0, 0xef002c00 | cycle << 20, cycle < 2 ? 0x005041c8 : 0,
                                0xf5101000, 0x0000c030, 0xf2000000, 0x0007c07c, 0xf7000000, 0x12345678, 0xfcffffff, cycle < 2 ? 0xfffcf279 : 0xffffffff};
        memset(n.rdram + 0x200000, 0x55, 320 * 2 * 240);
        rdp_list(&n, set, sizeof set / sizeof *set);
        for (uint32_t x = 0; x < 320; x += 16) {
            const uint32_t left = x * 4 + (cycle < 2 ? x / 16 % 4 : 0), right = x * 4 + 64 - edge + (cycle < 2 ? (x / 16 + 1) % 4 : 0);
            const uint32_t strip[] = {0xe4000000 | right << 12 | (129 - edge), left << 12, 0, cycle == 2 ? 0x10000400 : 0x4000800};
            rdp_list(&n, strip, 4);
        }
        rdp_flush(&n);
        unsigned width, height, drawn = 0;
        n64_scaled_picture(&n, NULL, 0, &width, &height, NULL);
        for (uint32_t y = 0; y < 64; ++y) {
            for (uint32_t x = 0; x < 640; ++x) {
                const uint8_t *one = n.rdram + 0x200000 + (y / 2 * 320 + x / 2) * 2, *two = n.scaled.plane.ram + 0x800000 + (y * 640 + x) * 2;
                drawn += one[0] != 0x55 || one[1] != 0x55;
                if (memcmp(one, two, 2)) return printf("FAIL: a rectangle at twice the resolution, mode %u, %u, %u\n", (unsigned)cycle, (unsigned)x, (unsigned)y), 1;
            }
        }
        CHECK(drawn > 640 * 16);
    }
    n64_scale(&n, 0);
    free(n.rdram);
    free(n.hidden);
    return 0;
}

/* -- saves and sound ------------------------------------------------------- */

static void cartridge(N64 *n, uint8_t *rom, const char *id, uint8_t revision)
{
    memset(n, 0, sizeof *n);
    memcpy(rom + 0x3b, id, 4);
    rom[0x3f] = revision;
    n->rom = rom;
    save_detect(n);
    save_power(n);
}

static void bus(N64 *n, uint32_t address, uint32_t v)
{
    save_address(n, 0x08000000 + address);
    save_write(n, (uint16_t)(v >> 16));
    save_write(n, (uint16_t)v);
}

static uint32_t bus_word(N64 *n, uint32_t address)
{
    uint16_t a = 0xdead, b = 0xdead;
    save_address(n, 0x08000000 + address);
    save_read(n, &a);
    save_read(n, &b);
    return (uint32_t)a << 16 | b;
}

static int saves(N64 *n, uint8_t *rom)
{
    static const struct { const char *id; uint8_t revision; int type; uint32_t size; } games[] = {
        {"NYSE", 0, SAVE_EEPROM, 2048}, {"NSME", 0, SAVE_EEPROM, 512}, {"CZLE", 0, SAVE_SRAM, 0x8000}, {"NZSE", 0, SAVE_FLASH, N64_SAVE},
        {"NK4J", 0, SAVE_SRAM, 0x8000}, {"NK4J", 2, SAVE_EEPROM, 2048}, {"ND3J", 0, SAVE_EEPROM, 2048}, {"ND3E", 0, SAVE_NONE, 0},
        {"NED ", 0x40, SAVE_SRAM, 0x18000}, {"NED ", 0xf0, SAVE_NONE, 0}, {" NAE", 0, SAVE_NONE, 0}, {"", 0, SAVE_NONE, 0},
    };
    for (unsigned i = 0; i < sizeof games / sizeof *games; ++i) {
        char id[4] = {0};
        for (unsigned k = 0; k < 4 && games[i].id[k]; ++k) id[k] = games[i].id[k];
        cartridge(n, rom, id, games[i].revision);
        CHECK(n->save_type == games[i].type && n->save_size == games[i].size);
    }

    /* 4 Kbit of EEPROM: what it is; block 63 written; 64 is block 0; busy for 6 ms */
    cartridge(n, rom, "NSME", 0);
    uint8_t rx[33] = {0}, write[10] = {5, 63, 1, 2, 3, 4, 5, 6, 7, 8}, read[2] = {4, 63}, info = 0;
    memset(rx, 0xff, 3);                                         /* as games leave it */
    CHECK(eeprom_command(n, &info, 1, rx, 3) && rx[0] == 0 && rx[1] == 0x80 && rx[2] == 0);
    CHECK(eeprom_command(n, write, 10, rx, 1) && n->save_written && n->save[511] == 8);
    CHECK(eeprom_command(n, &info, 1, rx, 3) && rx[2] == 0x80);
    n->cpu.cycles += N64_CLOCK / 100;
    CHECK(eeprom_command(n, read, 2, rx, 8) && !memcmp(rx, write + 2, 8));
    write[1] = 64;
    CHECK(eeprom_command(n, write, 10, rx, 1) && n->save[0] == 1);

    /* SRAM: 32 KB repeats, three banks do not */
    cartridge(n, rom, "CZLE", 0);
    bus(n, 0x7ffc, 0x01020304);
    CHECK(bus_word(n, 0xfffc) == 0x01020304);
    cartridge(n, rom, "CDZJ", 0);
    bus(n, 0x80004, 0x01020304);
    CHECK(n->save[0x10004] == 1 && bus_word(n, 0x80004) == 0x01020304 && bus_word(n, 0xc0004) == 0xdeaddead);

    /* FlashRAM: its ID, a page programmed, bits that only go to 0, a sector erased; the first chip counts in words */
    for (unsigned words = 0; words < 2; ++words) {
        cartridge(n, rom, words ? "NZSE" : "NMQE", 0);
        const uint32_t page = 0x81 << (words ? 6 : 7);
        bus(n, 0x10000, 0xe1000000);
        CHECK(bus_word(n, 0) == 0x11118001 && save_read(n, (uint16_t[1]){0}));
        for (unsigned i = 0; i < 2; ++i) {
            bus(n, 0x10000, 0xb4000000);
            bus(n, 0x7c, i ? 0x0000ffff : 0x12345678);
            bus(n, 0x10000, 0xa5000081);
            CHECK((bus_word(n, 0) & 0xff) == 0x0d);              /* the first half: still the read before */
            n->cpu.cycles += N64_CLOCK / 100;
            CHECK((bus_word(n, 0) & 0xff) == 0x8c);
        }
        CHECK(n->save[0x81 * 128 + 0x7e] == 0x56 && n->save[0x81 * 128 + 0x7c] == 0);
        bus(n, 0x10000, 0xf0000000);
        CHECK(bus_word(n, page + (words ? 0x3e : 0x7c)) == 0x00005678);
        bus(n, 0x10000, 0x4b000080);
        bus(n, 0x10000, 0x78000000);
        CHECK(n->save[0x81 * 128 + 0x7e] == 0xff && (bus_word(n, 0) & 0xff) == 0x0e);
    }

    /* the pak: the address's CRC as games send it (0x8001), 32 bytes there and back, a wrong address */
    uint8_t out[35] = {3, 0x01, 0x00}, in[3] = {2, 0x80, 0x01};
    memset(rx, 0xee, sizeof rx);
    CHECK(pak_command(n, in, 3, rx, 33) && rx[0] == 0 && rx[32] == 0);
    in[2] = 0x02;
    CHECK(pak_command(n, in, 3, rx, 33) && rx[32] == 0xff);
    in[1] = 0x05, in[2] = 0x40;
    unsigned crc = 0;
    while (crc < 32 && !(in[2] = (uint8_t)(0x40 | crc), pak_command(n, in, 3, rx, 33), rx[32] == 0)) ++crc;
    CHECK(crc < 32);
    out[1] = in[1], out[2] = in[2];
    for (unsigned i = 0; i < 32; ++i) out[3 + i] = (uint8_t)(i * 7);
    uint8_t answer = 0;
    CHECK(pak_command(n, out, 35, &answer, 1) && n->pak_written && n->pak[0x540 + 5] == 35);
    CHECK(pak_command(n, in, 3, rx, 33) && !memcmp(rx, out + 3, 32) && rx[32] == answer);
    n->rom = NULL;
    return 0;
}

/* A second of a 24 kHz ramp at 48 kHz: each sample, and the middle between it and the next. */
static int sound(N64 *n)
{
    memset(n, 0, sizeof *n);
    n->rdram = calloc(1, N64_RDRAM);
    n->picture = calloc(640 * 288, sizeof *n->picture);
    CHECK(n->rdram && n->picture);
    for (int i = 0; i < 1000; ++i) n->rdram[0x1000 + i * 4] = (uint8_t)(i * 8 >> 8), n->rdram[0x1001 + i * 4] = (uint8_t)(i * 8);
    n->ai_control = 1;
    n->ai_dacrate = 2027;                                        /* 24005 Hz */
    n->ai_addr[0] = 0x1000;
    n->ai_len[0] = 4000;
    n->ai_count = 1;
    n->ai_next = N64_CLOCK / 24;
    n->sp_status = 1;
    n->vi_next = 1;
    vr4300_reset(&n->cpu, (vr4300_bus){NULL, NULL, n, n->rdram});
    n->cpu.pc = 0xffffffff80000000ull, n->cpu.next = n->cpu.pc + 4;  /* a loop: beq r0, r0, -1 */
    n->rdram[0] = 0x10, n->rdram[2] = n->rdram[3] = 0xff;
    for (int i = 0; i < 60; ++i) n64_run_frame(n);
    size_t second = (size_t)(n->cpu.cycles * 8 / 15625);
    CHECK(n->sound_length / 2 >= second && n->sound_length / 2 <= second + 1 && second > 47000 && second < 49000);
    CHECK(abs(n->sound[2 * 200] - 800) <= 1 && abs(n->sound[2 * 201] - 804) <= 1 && n->sound[2 * 200 + 1] == 0);
    CHECK(n->sound[2 * 3000] == 0);                              /* the buffer has ended */
    n64_free(n);
    return 0;
}

/* 1 MB at the usual cartridge's speed; 0x4dc9b left of the RSP's count in the 6105's IPL3 comes from it. */
static int cartridge_time(N64 *n)
{
    memset(n, 0, sizeof *n);
    memcpy(n->pi_bsd, (const uint32_t[]){0x40, 0x12, 7, 3}, 16);
    CHECK(n64_pi_time(n, 0x10001000, 1 << 20) == 12449624ull * 3 / 2);
    CHECK(n64_pi_time(n, 0x10001000, 128) == (79 + 64 * 23 + 28) * 3 / 2);
    CHECK(n64_pi_time(n, 0x100011fe, 4) == (2 * 79 + 2 * 23 + 4) * 3 / 2);  /* over the end of a page */
    CHECK(n64_pi_time(n, 0x08000000, 2) == (15 + 2 + 2) * 3 / 2);  /* domain 2, not set up */
    return 0;
}

/* IPL3 sets Count to 0 and asks whether RDRAM is set up: a console would take some 97 ms to do it, once. */
static int boot_time(N64 *n, uint8_t *rom)
{
    static const uint32_t code[] = {0x40804800, 0x3c08a470, 0x8d02000c, 0x40034800, 0x8d02000c, 0x40044800, 0x1000ffff, 0};
    memset(n, 0, sizeof *n);
    n->rom = rom;
    n->rdram = calloc(1, N64_RDRAM);
    n->hidden = malloc(N64_RDRAM / 2);
    n->picture = calloc(640 * 288, sizeof *n->picture);
    CHECK(n->rdram && n->hidden && n->picture);
    for (unsigned i = 0; i < 32; ++i) rom[0x40 + i] = (uint8_t)(code[i / 4] >> (24 - i % 4 * 8));
    n64_reset(n);
    for (int i = 0; i < 8; ++i) n64_run_frame(n);
    const uint32_t first = (uint32_t)n->cpu.r[3], again = (uint32_t)n->cpu.r[4];
    CHECK(n->cpu.r[2] == 0x14);
    CHECK(first >= N64_CLOCK / 2 / 1000 * 95 && first <= N64_CLOCK / 2 / 1000 * 105 && again - first < 200);
    n->rom = NULL;                                               /* the caller's */
    n64_free(n);
    return 0;
}

/* A save state brings all of it back; one with a value out of range is refused and changes nothing. */
static int states(N64 *n)
{
    static const char path[] = "n64_tests.state";
    char err[200];
    n->cpu.timer_at = n->vi_next = n->cpu.cycles + 1000;         /* a machine between two fields */
    n->sound_at = n->cpu.cycles * 8 / (N64_CLOCK / 6000);
    n->rsp.clock = n->cpu.cycles * 2;
    const uint32_t pipe = n->rsp.at = rsp_pipe_number(&(rsp_pipe){.wrote = {2}, .open = 1});
    n->cpu.bus.ram = n->rdram;
    n->cpu.r[5] = 77;
    n->rdram[0x1234] = 0x5a;
    n->save[3] = n->pak[4] = 9;
    n->save_written = n->pak_written = false;
    CHECK(!n64_state_save(n, path));
    uint32_t picture = n->picture[1000], generation = n->cpu.written[1];
    n->cpu.r[5] = 0;
    n->rsp.at = 0;
    n->rdram[0x1234] = 0;
    n->save[3] = 0;
    n->picture[1000] ^= 1;
    CHECK(!n64_state_load(n, path, err, sizeof err));
    CHECK(pipe && n->rsp.at == pipe);
    CHECK(n->cpu.r[5] == 77 && n->rdram[0x1234] == 0x5a && n->save[3] == 9 && n->picture[1000] == picture);
    CHECK(n->save_written && !n->pak_written);                   /* the chip changed: the file beside the game must follow */
    CHECK(n->cpu.written[1] == generation + 1 && n->cpu.bus.ram == n->rdram);  /* recompiled code is checked again */

    uint32_t *const wrong[] = {&n->rdp.count, &n->rdp.tile[3].size, &n->rsp.pc, &n->sp_now.length, &n->vi_line, &n->ai_count};
    for (unsigned i = 0; i < sizeof wrong / sizeof *wrong; ++i) {
        uint32_t good = *wrong[i];
        *wrong[i] = 0x10001;
        CHECK(!n64_state_save(n, path));
        *wrong[i] = good;
        n->rdram[0x1234] = (uint8_t)i;
        CHECK(n64_state_load(n, path, err, sizeof err) == -1 && strstr(err, "damaged"));
        CHECK(*wrong[i] == good && n->rdram[0x1234] == i);
    }
    n->rom_hash ^= 1;
    CHECK(n64_state_load(n, path, err, sizeof err) == -1 && strstr(err, "another game"));
    remove(path);
    return 0;
}

int main(void)
{
    uint8_t z64[8] = {0x80, 0x37, 0x12, 0x40, 1, 2, 3, 4};
    uint8_t v64[8] = {0x37, 0x80, 0x40, 0x12, 2, 1, 4, 3};
    uint8_t n64[8] = {0x40, 0x12, 0x37, 0x80, 4, 3, 2, 1};
    uint8_t bad[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(n64_byteswap(v64, 8) && !memcmp(v64, z64, 8));
    CHECK(n64_byteswap(n64, 8) && !memcmp(n64, z64, 8));
    CHECK(!n64_byteswap(bad, 8));

    static uint8_t rom[0x2000];
    static N64 n;
    char err[200];
    CHECK(n64_load(&n, rom, 100, err, sizeof err) && strstr(err, "bytes"));
    CHECK(n64_load(&n, rom, sizeof rom, err, sizeof err) && strstr(err, "byte order"));
    memcpy(rom, z64, 4);
    CHECK(n64_load(&n, rom, sizeof rom, err, sizeof err) && strstr(err, "boot chip"));

    /* pad 1 read (command 1: 1 byte out, 4 back), pad 2 absent, the end */
    memset(&n, 0, sizeof n);
    n.pad[0] = 0x9020;  /* A, Start, C-Down... any bits */
    n.stick[0][0] = -5;
    n.stick[0][1] = 7;
    uint8_t cmd[] = {0x01, 0x04, 0x01, 0xff, 0xff, 0xff, 0xff, 0x01, 0x04, 0x01, 0xff, 0xff, 0xff, 0xff, 0xfe};
    memcpy(n.pif_ram, cmd, sizeof cmd);
    n.pif_ram[63] = 0x01;
    pif_written(&n);
    pif_read(&n);
    CHECK(n.pif_ram[3] == 0x90 && n.pif_ram[4] == 0x20 && n.pif_ram[5] == 0xfb && n.pif_ram[6] == 7);
    CHECK(n.pif_ram[8] == 0x04);  /* pad 2 */
    CHECK(n.pif_ram[63] == 0);

    if (saves(&n, rom) || cartridge_time(&n) || boot_time(&n, rom) || sound(&n)) return 1;
    memset(&n, 0, sizeof n);
    if (rsp_small(&n) || rsp_times(&n) || rsp_random(&n) || rdp_lists(&n, 5, false) || rdp_scaled(&n) || rdp_queue() || rdp_times() || rdp_strips()) return 1;
    uint32_t drawn = hash(n.rdram + FRAMEBUFFERS, LISTS * 0x4000), shown = 2166136261u;
    for (unsigned i = 0; i < n.width * n.height; ++i) shown = (shown ^ n.picture[i]) * 16777619u;
    if (drawn != 0x84828a29 || shown != 0x2ca5a17c) {
        printf("FAIL: the display lists drew %08x, the VI showed %08x\n", (unsigned)drawn, (unsigned)shown);
        return 1;
    }
    if (states(&n)) return 1;
    n.cpu.pc = 0xffffffff80001000ull;                            /* "b self; nop" under a VI whose picture starts past its last line */
    n.cpu.next = n.cpu.pc + 4;
    n.cpu.cop0[VR4300_STATUS] = 0;
    memcpy(n.rdram + 0x1000, "\x10\x00\xff\xff\0\0\0\0", 8);
    n.vi[VI_CONTROL] = 2;
    n.vi[VI_V_SYNC] = 100;
    n.vi[VI_V_START] = 600u << 16;
    n.vi[VI_H_SYNC] = 3093;
    n64_run_frame(&n);
    CHECK(!n.frame_done);
    n64_free(&n);
    puts("n64 machine: checks passed");
    return 0;
}
