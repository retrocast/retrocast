/* The N64 machine's self-checks: the three ROM byte orders, the refusals
 * a broken file gets, a pad read through the PIF's joybus, the save chips
 * and the Controller Pak, the sound, a small RSP program, random RSP instructions, and random display lists drawn by the RDP and shown by the VI, and lists for
 * fast graphics, a known one and broken ones. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "pif.h"
#include "save.h"

#include "rdp_job.h"
#include "rdp_lists.h"
#include "vi_job.h"
#include "vr4300_ops.h"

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
    /* LDV and SDV at the last full doubleword and wrapping in DMEM. */
    for (unsigned a = 0xff8; a <= 0xfff; ++a) {
        microcode(n, (const uint32_t[]){0xc8211c00, 0xe8411c00, 0x0000000d}, 3);
        n->rsp.r[1] = a;
        n->rsp.r[2] = 64;
        for (unsigned i = 0; i < 8; ++i) n->sp_mem[(a + i) & 0xfff] = (uint8_t)(a + i);
        rsp_set_pc(&n->rsp, 0);
        n->sp_status = 0;
        rsp_run(n, n->rsp.clock + 100);
        for (unsigned i = 0; i < 8; ++i) CHECK(n->sp_mem[64 + i] == (uint8_t)(a + i));
        CHECK(n->rsp.v[1][4] == ((a & 255) << 8 | ((a + 1) & 255)));
    }
    return 0;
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
    /* Alternate two paths to the same ADDU, and change the preceding
     * instruction at the same address. Only the LW path needs a stall. */
    for (unsigned i = 0; i < 6; ++i) {
        rsp_timed first, second;
        microcode(n, (const uint32_t[]){i & 1 ? LW : ADDIU, ADDU}, 2);
        n->rsp.at = 0;
        rsp_time(n, &first, 0, 1);
        n->rsp.at = first.out;
        rsp_time(n, &second, 4, 1);
        CHECK(first.cycles + second.cycles == (i & 1 ? 4 : 2) * RSP_CYCLE);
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
    static const uint32_t known[3][2] = {{0x2af7e285, 0x2ca5a17c}, {0x7a94ba43, 0x90a5cb40}, {0xc4fa2263, 0xc0e93471}};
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

/* A card that fails: the machine goes on without a scaled picture, and says so */
static unsigned fails, closed;
static bool fail_cells(scaled_gpu *g, const cells *m) { (void)g, (void)m; return true; }
static bool fail_draw(scaled_gpu *g, const drawing *d) { (void)g, (void)d; return ++fails, false; }
static bool fail_show(scaled_gpu *g, const showing *m, uint32_t *to) { (void)g, (void)m, (void)to; return ++fails, true; }
static void fail_close(scaled_gpu *g) { (void)g; ++closed; }
static int card_fails(void)
{
    static N64 n;
    static scaled_gpu card = {fail_cells, fail_draw, fail_show, fail_close, false};
    times = 2;
    lists_gpu = &card;
    const int bad = rdp_lists(&n, 5, false);
    lists_gpu = NULL;
    if (bad) return 1;
    unsigned width, height;
    n64_scaled_picture(&n, NULL, 0, &width, &height, NULL);
    CHECK(n64_scaled_failed(&n) && fails == 1 && !closed);       /* asked nothing after that */
    n64_scale(&n, 0);
    CHECK(closed == 1 && !n64_scaled_failed(&n) && !n.scaled.on);
    vi_scanout(&n);
    n64_free(&n);
    CHECK(closed == 1);
    return 0;
}

/* Fast graphics (hle.h): a card that notes what it is asked for, and whether it could be done */
static struct {
    bool known[HLE_PIPELINES], image[HLE_IMAGES], bad;
    hle_pipeline pipeline[HLE_PIPELINES];
    struct { unsigned width, height, missing; } texture[HLE_TEXTURES + 1];  /* missing: its levels still to come */
    unsigned width[HLE_IMAGES], height[HLE_IMAGES], made;        /* made: the last one's height */
    unsigned triangles, levels, sum, filled, over, empty, first;     /* over: pixels that others drew; empty, first: of them */
    hle_vertex corner[3];
    hle_draw last;
    unsigned shown, seen;                                        /* the width of the image that the VI shows; how many triangles there were then */
    unsigned cleared[2];                                         /* the depth's rows, of an image 64 wide and of others */
    uint8_t red[8];                                              /* of the last texture's first rows, their first texels' */
    int low[3], high[3];                                         /* of the last call's vertices: across and down in 16ths of a pixel, depth in 1024ths */
    hle_draw fill;
} asked;
static void ask_pipeline(hle_card *c, unsigned id, const hle_pipeline *p) { (void)c; asked.known[id] = true, asked.pipeline[id] = *p; }
static void ask_texture(hle_card *c, unsigned id, unsigned level, unsigned levels, const uint8_t *rgba, unsigned width, unsigned height)
{
    (void)c;
    asked.bad |= id > HLE_TEXTURES || !width || width > 1024 || !height || height > 1024 || level >= levels;
    if (asked.bad) return;
    if (!level) asked.texture[id].width = width, asked.texture[id].height = height, asked.texture[id].missing = levels;
    const unsigned w = asked.texture[id].width >> level, h = asked.texture[id].height >> level;
    asked.bad |= asked.texture[id].missing-- != levels - level || !(w | h) || width != (w ? w : 1) || height != (h ? h : 1);
    asked.levels += level > 0;
    asked.sum += rgba[0] + rgba[width * height * 4 - 1];
    for (unsigned i = 0; i < 8 && i < height; ++i) asked.red[i] = rgba[i * width * 4];
    asked.over = asked.empty = 0;
    for (unsigned i = width * height; id == HLE_TEXTURES && i--; ) if (rgba[i * 4 + 3]) ++asked.over, asked.empty += rgba[i * 4 + 3] == 128, asked.first = i;
}
static void ask_image(hle_card *c, unsigned id, unsigned width, unsigned height)
{
    (void)c;
    asked.image[id] = true;
    asked.width[id] = width, asked.made = asked.height[id] = height;
    asked.bad |= !width || width > 1024 || height > 1024;
}
static void ask_read(hle_card *c, unsigned id, uint8_t *rgba)   /* red goes across, green down; column 1 is empty */
{
    (void)c;
    asked.bad |= !asked.image[id];
    const unsigned width = asked.width[id];
    for (unsigned i = 0; i < width * asked.height[id]; ++i, rgba += 4) rgba[0] = (uint8_t)(i % width), rgba[1] = (uint8_t)(i / width), rgba[2] = 0, rgba[3] = i % width == 1 ? 0 : 255;
}
static void ask_depth(hle_card *c, unsigned id, uint8_t *rgba)  /* column 0 is far, 1 in the middle, the others near */
{
    (void)c;
    asked.bad |= !asked.image[id];
    for (unsigned i = 0; i < asked.width[id] * asked.height[id]; ++i, rgba += 4) memset(rgba, i % asked.width[id] ? 0 : 255, 3), rgba[2] = i % asked.width[id] == 1 ? 128 : rgba[2];
}
static void ask_draw(hle_card *c, const hle_draw *d, unsigned draws, const hle_vertex *v, unsigned vertices)
{
    (void)c;
    for (; draws; --draws, ++d) {
        asked.bad |= d->image >= HLE_IMAGES || !asked.image[d->image];
        if (d->kind == HLE_FILL_COLOR) asked.filled = d->first, asked.fill = *d;
        if (d->kind == HLE_FILL_DEPTH) asked.cleared[d->width != 64] = d->height;
        asked.bad |= d->kind == HLE_PAINT && !asked.texture[HLE_TEXTURES].width;
        if (d->kind != HLE_TRIANGLES) continue;
        asked.bad |= d->pipeline >= HLE_PIPELINES || !asked.known[d->pipeline] || d->texture > HLE_TEXTURES || d->sampling >= 32 ||
                     d->texture1 >= HLE_TEXTURES || d->sampling1 >= 32 ||
                     !d->count || d->count % 3 || d->first + d->count > vertices;
        if (asked.bad) return;
        asked.bad |= asked.texture[d->texture].missing || (asked.pipeline[d->pipeline].second && (asked.texture[d->texture1].missing || !asked.texture[d->texture1].width));
        asked.triangles += d->count / 3;
        asked.last = *d;
        memcpy(asked.corner, v + d->first, sizeof asked.corner);
        for (unsigned i = 0; i < 3 * d->count; ++i) {
            const float *at = v[d->first + i / 3].at;
            const int x = (int)fminf(fmaxf(at[i % 3] / at[3] * (i % 3 < 2 ? 16 : 1024) + 0.5f, -1e6f), 1e6f);  /* at the eye: by 0 */
            if (i < 3 || x < asked.low[i % 3]) asked.low[i % 3] = x;
            if (i < 3 || x > asked.high[i % 3]) asked.high[i % 3] = x;
        }
    }
}
static void ask_show(hle_card *c, unsigned image, const hle_view *v) { (void)c; asked.seen = asked.triangles; asked.bad |= v && !asked.image[image], asked.shown = v ? asked.width[image] : 0; }
static void ask_picture(hle_card *c, const uint32_t *rgb, unsigned width, unsigned height) { (void)c, (void)rgb, (void)width, (void)height; }
static void ask_close(hle_card *c) { (void)c; ++closed; }
static hle_card asked_card = {ask_pipeline, ask_texture, ask_image, ask_read, ask_draw, ask_show, ask_picture, ask_close, ask_depth};

static void store(uint8_t *to, const uint32_t *w, unsigned count)
{
    for (unsigned i = 0; i < 4 * count; ++i) to[i] = (uint8_t)(w[i / 4] >> (24 - 8 * (i % 4)));
}

static int fast_graphics(void)
{
    static N64 n;
    enum { LIST = 0x3000, NAME = 0x1000, MATRIX = 0x2000, VIEW = 0x2100, POINT = 0x2200 };
    /* a whole matrix is 1; a view of 320x240; a triangle over all of it, red, green and blue */
    static const uint32_t matrix[16] = {0x10000, 0, 1, 0, 0, 0x10000, 0, 1}, view[4] = {640 << 16 | 480, 511 << 16, 640 << 16 | 480, 511 << 16};
    static const uint32_t point[12] = {0xffffffff, 0, 0, 0xff0000ff, 0x1ffff, 0, 0, 0xff00ff, 1, 0, 0, 0xffff};
    static const uint32_t list[] = {
        0xff10013f, 0x100000, 0xed000000, 0x5003c0, 0xef000000, 0, 0xfcffffff, 0xfffe793c, 0xda380007, MATRIX, 0xda380003, MATRIX, 0xdc080008, VIEW,
        0xd9000000, 0x200004, 0x01003006, POINT, 0x05000204, 0, 0xe9000000, 0, 0xdf000000, 0,
    };
    enum { SETUP = sizeof list / 4 - 4 };
    n.rdram = calloc(1, N64_RDRAM);
    n.hidden = calloc(1, N64_RDRAM / 2);
    n.picture = calloc(640 * 288, sizeof *n.picture);
    closed = 0;
    CHECK(n.rdram && n.hidden && n.picture && hle_open(&n, &asked_card, false));
    memcpy(n.rdram + NAME, "RSP Gfx ucode F3DEX       fifo 2.04H ", 37);
    store(n.rdram + MATRIX, matrix, 16);
    store(n.rdram + VIEW, view, 4);
    store(n.rdram + POINT, point, 12);
    store(n.rdram + LIST, list, sizeof list / 4);
    store(n.sp_mem + 0xfc0, (const uint32_t[16]){1, [6] = NAME, [12] = LIST}, 16);
    hle_start(&n);
    const hle_vertex *v = asked.corner;
    CHECK(asked.triangles == 1 && asked.over == 320 * 240 && asked.empty == asked.over && !asked.bad && !hle_counted(&n).unknown);  /* it starts with RDRAM's picture */
    CHECK(v[0].at[0] == 0 && v[0].at[1] == 240 && v[1].at[0] == 320 && v[1].at[1] == 240 && v[2].at[0] == 160 && v[2].at[1] == 0 && v[2].at[3] == 1);
    CHECK(v[0].shade[0] == 255 && v[1].shade[1] == 255 && v[2].shade[2] == 255 && !v[2].shade[0]);
    CHECK(n.hle_due > n.cpu.cycles && n.dp_done >= n.hle_due);

    /* with a frozen RDP (Banjo-Tooie) the list's end waits for it */
    const uint64_t lasts = n.dp_done;
    n.dp_done = n.rdp.busy = 0;
    dpc_write(&n, 3, 8);
    hle_start(&n);
    CHECK(!n.dp_done);
    n.cpu.cycles = 1000000;
    dpc_write(&n, 3, 4);
    CHECK(n.dp_done > 1000000 && n.dp_done <= 1000000 + lasts + 200);  /* the command itself */

    /* the game loads its picture as a texture: RDRAM gets it; the CPU draws a pixel into it: so does the card, once */
    enum { PICTURE = 0x100000, PIXEL = PICTURE + (100 * 320 + 10) * 2 };
    static const uint32_t load[] = {0xfd10013f, PICTURE, 0xf5101000, 0x07000000, 0xf4000000, 0x0707c07c, 0xdf000000, 0};
    store(n.rdram + LIST + 0x1000, load, sizeof load / 4);
    store(n.sp_mem + 0xff0, (const uint32_t[]){LIST + 0x1000}, 1);
    hle_start(&n);
    CHECK(hle_counted(&n).reads == 1 && n.rdram[PIXEL] == 0x0b && n.rdram[PIXEL + 1] == 0x01);
    CHECK(n.rdram[PICTURE + 240 * 640 - 1] == 0x41 && !n.rdram[PICTURE + 240 * 640 + 1]);  /* its last pixel, and nothing after it */
    CHECK(n.rdram[PICTURE + 1] == 1 && !n.rdram[PICTURE + 3]);   /* one that is empty stays so (the ball boys of Mario Tennis) */
    store(n.sp_mem + 0xff0, (const uint32_t[]){LIST}, 1);
    hle_start(&n);
    CHECK(hle_counted(&n).painted == 1);
    n.rdram[PIXEL] = 0xff;
    vr4300_ram_written(&n.cpu, PIXEL, 1);
    hle_start(&n);
    hle_start(&n);
    CHECK(hle_counted(&n).painted == 2 && asked.over == 1 && !asked.empty && asked.first == 100 * 320 + 10);

    /* a list that the CPU itself gives the RDP; one of S2DEX2's sprites, 32x16 texels of half a pixel */
    static const uint32_t own[] = {0x2f300000, 0, 0x37000000, 0xf801f801, 0x360a00a0, 0};
    store(n.rdram + LIST + 0x1000, own, sizeof own / 4);
    dpc_write(&n, 0, LIST + 0x1000);
    dpc_write(&n, 1, LIST + 0x1000 + sizeof own);
    CHECK(asked.filled == 0xff0000ff && n.rdp.current == n.rdp.end && !hle_counted(&n).unknown);
    static const uint32_t object[] = {40 << 16 | 2048, 32 << 21, 80 << 16 | 2048, 16 << 21, 8 << 16, 0x20000};
    static const uint32_t sprites[] = {0xef000000, 0, 0xfcffffff, 0xfffcf279, 0x01000000, POINT + 0x100, 0xdf000000, 0};
    memcpy(n.rdram + NAME, "RSP Gfx[Safe] S2DEX  ", 21);
    store(n.rdram + POINT + 0x100, object, 6);
    store(n.rdram + LIST + 0x1000, sprites, sizeof sprites / 4);
    store(n.sp_mem + 0xff0, (const uint32_t[]){LIST + 0x1000}, 1);
    hle_start(&n);
    CHECK(v[0].at[0] == 10 && v[0].at[1] == 20 && v[1].at[0] == 26 && v[2].at[1] == 28 && !asked.bad && !hle_counted(&n).unknown);
    CHECK(v[0].st[0] < 0.001f && v[1].st[0] - v[0].st[0] == 1 && v[2].st[1] - v[0].st[1] == 1);
    /* a background's picture may start above its first row, where its last ones are (Neon Genesis Evangelion's sky) */
    static const uint32_t sky[] = {32 << 2, 32 << 2, 0xfe000000 | 32 << 2, 32 << 2, 0x200000, 2, 0, 0x4000400, 0, 0};
    store(n.rdram + POINT + 0x100, sky, sizeof sky / 4);
    store(n.rdram + LIST + 0x1010, (const uint32_t[]){0x09000000, POINT + 0x100}, 2);
    hle_start(&n);
    CHECK(asked.texture[asked.last.texture].height == 32 && v[0].st[1] > -0.51f && v[0].st[1] < -0.49f && v[2].st[1] > 0.46f && !hle_counted(&n).unknown);
    memcpy(n.rdram + NAME, "RSP Gfx ucode F3DEX  ", 21);
    store(n.sp_mem + 0xff0, (const uint32_t[]){LIST}, 1);

    /* lists of nonsense, which call each other: they end, and ask for nothing that is not there */
    static const uint8_t commands[] = {1, 1, 1, 2, 3, 4, 5, 5, 6, 6, 7, 7, 9, 10, 0xd5, 0xd7, 0xd7, 0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xe1, 0xe2, 0xe3,
        0xe4, 0xe5, 0xe9, 0xed, 0xef, 0xf0, 0xf1, 0xf2, 0xf2, 0xf3, 0xf4, 0xf5, 0xf5, 0xf6, 0xf7, 0xfa, 0xfb, 0xfc, 0xfc, 0xfd, 0xfe, 0xff};
    enum { SMALL = 0x4000, ANY = 0x8000, END = 0x100000, LISTS_AT = 0x600000, OF_LISTS = 16, LONG = 64 };  /* no image reaches the lists */
    memcpy(n.rdram + ANY, "RSP Gfx ucode S2DEX       fifo 2.04  ", 37);
    for (unsigned i = SMALL; i < ANY; i += 2) store(n.rdram + i, (const uint32_t[]){(uint32_t)(rnd(7) - 3) << 16}, 1);  /* vertices near the view */
    for (unsigned i = ANY + 64; i < END; ++i) n.rdram[i] = (uint8_t)rnd(256);
    store(n.rdram, (const uint32_t[]){0xdf000000, 0}, 2);        /* where `half` starts */
    n.rdp.z_addr = ANY;
    static uint8_t kept[ANY + 64];                               /* a segment may bring an image there */
    memcpy(kept, n.rdram, sizeof kept);
    for (unsigned i = 0; i < 600; ++i) {
        memcpy(n.rdram, kept, sizeof kept);
        const uint32_t from = ANY + rnd(END - ANY);              /* the CPU writes there, now and then all of it */
        for (unsigned k = i % 8 ? 1 : 300; k--; ) vr4300_ram_written(&n.cpu, from, 1 << 16);
        for (unsigned k = 0; k < 1 << 16; k += 97) n.rdram[from + k] = (uint8_t)rnd(256);
        for (unsigned k = 0; k < OF_LISTS * LONG; ++k) {
            const uint32_t c = commands[rnd(sizeof commands)], some = 1 + rnd(32), a = rnd(32) * 2, b = rnd(32) * 2, d = rnd(32) * 2;
            const uint32_t to[] = {SMALL + rnd(0x3c00), ANY + rnd(END - ANY), LISTS_AT + rnd(OF_LISTS) * LONG * 8, MATRIX, VIEW, rnd(1 << 16) << 16 | rnd(1 << 16), rnd(2) ? NAME : ANY};
            uint32_t w[2] = {c << 24 | rnd(1 << 12) << 12 | rnd(1 << 12), to[c == 0xde ? 2 : c >= 0xfe ? 1 : c == 0xe1 ? 6 : c == 1 ? 0 : c < 16 || c == 0xda || c == 0xdc || c > 0xfc ? rnd(5) : 5]};
            if (c == 1) w[0] = c << 24 | some << 12 | (some + rnd(33 - some)) << 1;
            if (c >= 5 && c <= 7) w[0] = c << 24 | a << 16 | b << 8 | d, w[1] = d << 16 | a << 8 | rnd(32) * 2;
            store(n.rdram + LISTS_AT + k * 8, w, 2);
        }
        store(n.rdram + LISTS_AT, list, SETUP);
        if (i % 4) store(n.rdram + LISTS_AT + SETUP * 4, (const uint32_t[]){0xfcffffff, 0xfffcf279}, 2);  /* the texture's colours */
        store(n.rdram + LISTS_AT + OF_LISTS * LONG * 8, (const uint32_t[]){0xdf000000, 0}, 2);
        store(n.sp_mem + 0xff0, (const uint32_t[]){LISTS_AT}, 1);
        hle_start(&n);
        n.vi[VI_ORIGIN] = ANY + rnd(END);
        vi_scanout(&n);
    }
    const hle_counts c = hle_counted(&n);
    CHECK(!asked.bad && c.tasks == 609 && asked.triangles > 100000 && c.textures > 200 && asked.levels > 30 && c.reads > 50 && c.painted > 50);
    hle_open(&n, NULL, false);
    CHECK(closed == 1 && !n.hle);
    free(n.picture);
    free(n.rdram);
    free(n.hidden);
    return 0;
}

/* A list for the reader, with a view of 320x240 as its first image */
enum { WHOLE = 0x2000, WIDE = 0x2100, FIRST = 0x100000 };
static void play(N64 *n, const uint32_t *list, unsigned count)
{
    static const uint32_t start[] = {0xff10013f, FIRST, 0xed000000, 0x5003c0, 0xef080000, 0, 0xfcffffff, 0xfffcf279, 0xf5101000, 0x14050, 0xda380007, WHOLE, 0xda380003, WHOLE, 0xdc080008, WIDE};
    static const uint32_t end[] = {0xe9000000, 0, 0xdf000000, 0};
    store(n->rdram + 0x4000, start, sizeof start / 4);
    store(n->rdram + 0x4000 + sizeof start, list, count);
    store(n->rdram + 0x4000 + sizeof start + count * 4, end, 4);
    hle_start(n);
}

static int fast_start(N64 *n)
{
    static const uint32_t whole[16] = {0x10000, 0, 1, 0, 0, 0x10000, 0, 1}, wide[4] = {640 << 16 | 480, 511 << 16, 640 << 16 | 480, 511 << 16};
    n->rom = calloc(1, n->rom_size = 0x1000);
    n->rdram = calloc(1, N64_RDRAM);
    n->hidden = calloc(1, N64_RDRAM / 2);
    n->picture = calloc(640 * 288, sizeof *n->picture);
    closed = 0;
    memset(&asked, 0, sizeof asked);
    CHECK(n->rom && n->rdram && n->hidden && n->picture);
    n64_reset(n);
    CHECK(hle_open(n, &asked_card, false));
    memcpy(n->rdram + 0x1000, "RSP Gfx ucode F3DEX       fifo 2.08 ", 37);
    store(n->rdram + WHOLE, whole, 16);
    store(n->rdram + WIDE, wide, 4);
    store(n->sp_mem + 0xfc0, (const uint32_t[16]){1, [6] = 0x1000, [12] = 0x4000}, 16);
    return 0;
}

/* The same shaded triangle, with the old matrices, segment, viewport,
 * geometry and vertex numbers. A nested list returns to the sync. */
static int fast_older(void)
{
    static N64 n;
    if (fast_start(&n)) return 1;
    static const uint32_t point[] = {0xffffffff, 0, 0, 0xff0000ff, 0x1ffff, 0, 0, 0xff00ff, 1, 0, 0, 0xffff};
    static const uint32_t list[] = {
        0xff10013f, FIRST, 0xed000000, 0x5003c0, 0xef000000, 0, 0xfcffffff, 0xfffe793c,
        0x01030040, WHOLE, 0x01020040, WHOLE, 0x03800010, WIDE, 0xbc000406, 0x2200,
        0xb7000000, 0x3204, 0xb6000000, 0x3000, 0x06000000, 0x5000, 0xe9000000, 0, 0xb8000000, 0
    };
    static const struct { const char *name; uint32_t load, draw, corners; } cases[] = {
        {"RSP Gfx ucode F3DEX.NoN     1.22", 0x04020c2f, 0xbf000000, 0x020406},
        {"RSP Gfx ucode F3DEX         0.95", 0x04040c2f, 0xbf000000, 0x040608},
        {"RSP SW Version: 2.0D, 04-01-96", 0x04230030, 0xbf000000, 0x1e2832},
        {"RSP SW Version: 2.0G, 09-30-96", 0x04240030, 0xb1000005, 0x46},
    };
    store(n.rdram + 0x2200, point, 12);
    store(n.rdram + 0x4000, list, sizeof list / 4);
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        memcpy(n.rdram + 0x1000, cases[i].name, strlen(cases[i].name) + 1);
        store(n.rdram + 0x5000, (const uint32_t[]){cases[i].load, 0x01000000, cases[i].draw, cases[i].corners, 0xb8000000, 0}, 6);
        hle_start(&n);
        const hle_vertex *v = asked.corner;
        CHECK(asked.triangles == i + 1 && !asked.bad && !hle_counted(&n).unknown);
        CHECK(v[0].at[0] == 0 && v[1].at[0] == 320 && v[2].at[1] == 0);
        CHECK(v[0].shade[0] == 255 && v[1].shade[1] == 255 && v[2].shade[2] == 255);
    }
    /* GoldenEye sends the sky straight to the RDP. Here its blue
     * increases by one each row. A broken packet must not eat the list. */
    uint32_t packet[84] = {0};
    for (unsigned i = 0; i < 40; ++i) packet[2 * i] = i == 39 ? 0xb3000000 : i & 1 ? 0xb2000000 : 0xb4000000;
    packet[1] = 0xce800140;
    packet[5] = 100 << 16;
    packet[7] = 0xfffec000;                                     /* 1.25 to the left each row: it ends at the long edge */
    packet[17] = 0x00100020;
    packet[19] = 0x003000ff;
    packet[35] = 0x00010000;
    packet[80] = 0xe9000000;
    packet[82] = 0xb8000000;
    store(n.rdram + 0x4000, packet, 84);
    hle_start(&n);
    CHECK(asked.triangles == 5 && !asked.bad && !hle_counted(&n).unknown);
    CHECK(asked.corner[1].at[0] == 100 && asked.corner[2].at[1] == 80 && asked.corner[2].shade[2] == 128);
    /* Cut at the view's edges it is a rectangle, between the long edge and the upper short one. */
    packet[1] = 0xce800140;
    packet[3] = 80 << 18;
    packet[13] = 100 << 16;
    store(n.rdram + 0x4000, packet, 84);
    hle_start(&n);
    CHECK(asked.triangles == 7 && !asked.bad && asked.low[0] == 0 && asked.high[0] == 1600 && asked.low[1] == 0 && asked.high[1] == 1280);
    asked.triangles = 5;
    packet[2] = 0xb8000000;
    store(n.rdram + 0x4000, packet, 84);
    hle_start(&n);
    CHECK(asked.triangles == 5 && !hle_counted(&n).unknown);
    /* Killer Instinct Gold has a list for the RDP alone, with the same rectangle as a triangle of its own. */
    uint32_t alone[42] = {0};
    for (unsigned i = 0; i < 40; ++i) alone[i] = packet[2 * i + 1];
    alone[0] = 0x0e800140;                                       /* the RDP reads 6 bits of the command */
    alone[1] = 80 << 18;
    alone[40] = 0xe9000000;
    store(n.rdram + 0x4000, alone, 42);
    hle_list(&n, 0x4000, 0x40a8);
    CHECK(asked.triangles == 7 && !asked.bad && asked.high[0] == 1600 && asked.high[1] == 1280 && !hle_counted(&n).unknown);
    asked.triangles = 5;

    /* Wave Race uses five units per vertex and a different load count. */
    memcpy(n.rdram + 0x1000, cases[2].name, strlen(cases[2].name) + 1);
    store(n.rdram + 0x3b8, (const uint32_t[]){0x3026000f}, 1);
    store(n.rdram + 0x4000, list, sizeof list / 4);
    store(n.rdram + 0x5000, (const uint32_t[]){0x0400062f, 0x01000000, 0xbf000000, 0x0000050a, 0xb8000000, 0}, 6);
    hle_start(&n);
    CHECK(asked.triangles == 6 && asked.corner[1].at[0] == 320 && !hle_counted(&n).unknown);

    /* A 0.95 rectangle uses B3/B2 for its texture coordinates and steps. */
    memcpy(n.rdram + 0x1000, cases[1].name, strlen(cases[1].name) + 1);
    static const uint32_t rect[] = {0xef000000, 0, 0xfcffffff, 0xfffcf279, 0xe4040020, 0, 0xb3000000, 0, 0xb2000000, 0x04000400, 0xb8000000, 0};
    store(n.rdram + 0x4000, rect, sizeof rect / 4);
    hle_start(&n);
    CHECK(asked.triangles == 8 && asked.corner[1].at[0] == 16 && asked.corner[2].at[1] == 8 && !hle_counted(&n).unknown);
    CHECK(asked.corner[1].st[0] > asked.corner[0].st[0] && asked.corner[2].st[1] > asked.corner[0].st[1]);

    /* The later 2.0D pair, with the same version string as the earlier one. */
    store(n.rdram + 0x3b8, (const uint32_t[]){0}, 1);
    memcpy(n.rdram + 0x1000, cases[2].name, strlen(cases[2].name) + 1);
    store(n.rdram + 0x4018, (const uint32_t[]){0xb4000000, 0, 0xb3000000, 0x04000400}, 4);
    hle_start(&n);
    CHECK(asked.triangles == 10 && asked.corner[1].st[0] > asked.corner[0].st[0] && !hle_counted(&n).unknown);

    /* A line, then a pair with opposite winding. Mortal Kombat 4
     * sets both cull bits and still draws the front face. */
    strcpy((char *)n.rdram + 0x1000, "RSP Gfx ucode L3DEX         1.21");
    store(n.rdram + 0x4000, list, sizeof list / 4);
    store(n.rdram + 0x5000, (const uint32_t[]){0x04000c2f, 0x01000000, 0xb5000000, 0x00000402, 0xb8000000, 0}, 6);
    hle_start(&n);
    CHECK(asked.triangles == 12 && !hle_counted(&n).unknown);
    strcpy((char *)n.rdram + 0x1000, "RSP Gfx ucode F3DLX.Rej     1.23");
    store(n.rdram + 0x5008, (const uint32_t[]){0xb7000000, 0x3000, 0xb1000204, 0x00000402, 0xb8000000, 0}, 6);
    hle_start(&n);
    CHECK(asked.triangles == 13 && asked.corner[1].at[0] == 320 && !hle_counted(&n).unknown);

    /* Sprite2D draws two rows from inside a wider CI8 image. Change
     * only its palette, then try the same load past the end of RAM. */
    strcpy((char *)n.rdram + 0x1000, "RSP SW Version: 2.0H, 02-12-97");
    static const uint32_t bitmap[] = {0xef000000, 0, 0xfcffffff, 0xfffcf279, 0x09000018, 0x2200,
                                      0xbe000000, 0x02000400, 0xbd000000, 0x00280050, 0xb8000000, 0};
    store(n.rdram + 0x4000, bitmap, sizeof bitmap / 4);
    store(n.rdram + 0x2200, (const uint32_t[]){0x2600, 0x2800, 0x00080004, 0x00020201, 0x00020001, 0}, 6);
    n.rdram[0x260a] = 1;
    n.rdram[0x2612] = 2;
    store(n.rdram + 0x2800, (const uint32_t[]){0xf801, 0x07c10000}, 2);
    hle_start(&n);
    CHECK(asked.triangles == 15 && asked.red[0] == 255 && !asked.red[1]);
    CHECK(asked.corner[0].at[0] == 10 && asked.corner[1].at[0] == 18 && asked.corner[2].at[1] == 22);
    store(n.rdram + 0x2800, (const uint32_t[]){0x07c1, 0xf8010000}, 2);
    hle_start(&n);
    CHECK(asked.triangles == 17 && !asked.red[0] && asked.red[1] == 255);
    store(n.rdram + 0x2200, (const uint32_t[]){N64_RDRAM - 12}, 1);
    hle_start(&n);
    CHECK(asked.triangles == 17 && !asked.bad && !hle_counted(&n).unknown);

    /* A task that the reader cannot identify stays on the RSP. */
    memset(n.rdram + 0x1000, 0, 0x800);
    const uint32_t tasks = hle_counted(&n).tasks;
    hle_start(&n);
    CHECK(hle_counted(&n).unrecognized == 1 && hle_counted(&n).tasks == tasks);

    /* S2DEX 1.x loads a sprite with 03, Fast3D's viewport command. */
    static const uint32_t object[] = {40 << 16 | 2048, 32 << 21, 80 << 16 | 2048, 16 << 21, 8 << 16, 0x20000};
    static const uint32_t sprites[] = {0xef000000, 0, 0xfcffffff, 0xfffcf279, 0x03000000, 0x2200, 0xb8000000, 0};
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode S2DEX  1.06", 26);
    store(n.rdram + 0x2200, object, 6);
    store(n.rdram + 0x4000, sprites, 8);
    hle_start(&n);
    CHECK(asked.corner[0].at[0] == 10 && asked.corner[1].at[0] == 26 && asked.corner[2].at[1] == 28 && !hle_counted(&n).unknown);
    store(n.rdram + 0x4010, (const uint32_t[]){0xb1000000, 0x40, 0x03000000, 0x2200, 0xb8000000, 0}, 6);
    hle_start(&n);
    CHECK(asked.corner[0].at[0] == 9.8125f && asked.corner[1].at[0] == 26.1875f && !hle_counted(&n).unknown);
    n64_free(&n);
    return 0;
}

/* What single games among the older ones showed */
static int fast_older_details(void)
{
    static N64 n;
    if (fast_start(&n)) return 1;
    enum { LIST = 0x4000, INNER = 0x5000, AT = 0x2200, SLOPE = 0x2400, TWICE = 0x2440, TEXELS = 0x2600, COLORS = 0x2800 };
    const hle_vertex *v = asked.corner;
    static const uint32_t start[] = {
        0xff10013f, FIRST, 0xed000000, 0x5003c0, 0xef000000, 0, 0xfcffffff, 0xfffe793c, 0x01030040, WHOLE, 0x01020040, WHOLE,
        0x03800010, WIDE, 0xb6000000, 0x3000, 0x06000000, INNER, 0xe9000000, 0, 0xb8000000, 0
    };
    static const uint32_t picture[] = {0xff10013f, FIRST, 0xed000000, 0x5003c0, 0xef000000, 0, 0xfcffffff, 0xfffcf279, 0x06000000, INNER, 0xb8000000, 0};
    store(n.rdram + LIST, start, sizeof start / 4);

    /* the fog of a corner made by a cut comes from the corner's own depth (Mission Impossible's water); F3DEX2 takes the mean */
    strcpy((char *)n.rdram + 0x1000, "RSP Gfx ucode F3DEX.NoN     1.21");
    store(n.rdram + AT, (const uint32_t[]){0x0000ffff, 0, 0, 0, 0x00000001, 0, 0, 0, 0x00080000, 0x10000, 0, 0}, 12);
    store(n.rdram + INNER, (const uint32_t[]){0xb7000000, 0x10205, 0xbc000008, 0x08000000, 0xbc000404, 2, 0x04000c2f, AT, 0xbf000000, 0x000204, 0xb8000000, 0}, 12);
    hle_start(&n);
    CHECK(asked.triangles == 2 && !hle_counted(&n).unknown);
    for (unsigned i = 0; i < 3; ++i) CHECK(v[i].shade[3] == (v[i].at[0] > 160 * v[i].at[3] ? 255 : 0));

    /* a triangle that lies flat gets its depth without the bits that the depth image drops (Nagano Winter Olympics) */
    store(n.rdram + SLOPE, (const uint32_t[16]){0x10000, 0, 1, 0, 0, 0, 0, 1, [13] = 0x01000000}, 16);  /* z is 1/256 of the vertex's */
    static const uint32_t flat[12] = {0xffffffff, 0x10000, 0, 0xffffffff, 0x1ffff, 0x10000, 0, 0xffffffff, 1, 0x10000, 0, 0xffffffff};
    store(n.rdram + AT, flat, 12);
    store(n.rdram + INNER, (const uint32_t[]){0xb6000000, 0x10000, 0xb7000000, 1, 0x01020040, SLOPE, 0x04000c2f, AT, 0xbf000000, 0x000204, 0xb8000000, 0}, 12);
    hle_start(&n);
    CHECK(asked.triangles == 3 && v[0].at[2] == 0x200e0 / 262144.0f);

    /* where a list does not say how far, they cut at the view's edges: Extreme-G has its code right after a picture */
    store(n.rdram + 0x4100, (const uint32_t[]){160 << 16 | 120, 511 << 16, 640 << 16 | 480, 511 << 16}, 4);
    store(n.rdram + AT, (const uint32_t[]){0xfffcfffc, 0, 0, 0, 0x0004fffc, 0, 0, 0, 0x00000004, 0, 0, 0}, 12);
    store(n.rdram + INNER, (const uint32_t[]){0x03800010, 0x4100, 0x01020040, WHOLE, 0x04000c2f, AT, 0xbf000000, 0x000204, 0xb8000000, 0}, 10);
    hle_start(&n);
    CHECK(asked.low[0] == 120 << 4 && asked.high[0] == 200 << 4 && asked.low[1] == 90 << 4 && asked.high[1] == 150 << 4);
    const unsigned before = asked.triangles;
    store(n.rdram + AT, flat, 12);

    /* a matrix that the task's stack has no room for is loaded, but not pushed (SpaceStation Silicon Valley) */
    store(n.rdram + TWICE, (const uint32_t[16]){0x20000, 0, 1, 0, 0, 0x10000, 0, 1}, 16);
    store(n.sp_mem + 0xfe4, (const uint32_t[]){64}, 1);
    for (unsigned i = 0; i < 3; ++i) memset(n.rdram + AT + 16 * i + 4, 0, 4);  /* at depth 0: inside the view */
    store(n.rdram + INNER, (const uint32_t[]){0x01060040, TWICE, 0x01060040, TWICE, 0xbd000000, 0, 0x04000c2f, AT, 0xbf000000, 0x000204, 0xb8000000, 0}, 12);
    hle_start(&n);
    CHECK(asked.triangles == before + 1 && asked.high[0] == 320 << 4);

    /* .Rej: a vertex far outside is drawn once it is moved (WWF Attitude), and so are ones never loaded (Rat Attack), up to the 80th (Quake II) */
    strcpy((char *)n.rdram + 0x1000, "RSP Gfx ucode F3DLP.Rej     1.23");
    store(n.rdram + AT, (const uint32_t[]){0x03e80000}, 1);
    store(n.rdram + INNER, (const uint32_t[]){0x04000c2f, AT, 0xb2180000, 40 << 16 | 40, 0xb218008c, 80 << 16 | 40, 0xb218008e, 40 << 16 | 80, 0xb218000c, 0,
                                              0xbf000000, 0x008c8e, 0xb8000000, 0}, 14);
    hle_start(&n);
    CHECK(asked.triangles == before + 2 && v[0].at[0] == 10 * v[0].at[3] && v[1].at[0] == 20 * v[1].at[3] && v[2].at[1] == 20 * v[2].at[3]);
    CHECK(!asked.bad && !hle_counted(&n).unknown);

    /* a tiny picture stretched over the whole screen, not smoothed: to its very end (Mario no Photopie's fades) */
    store(n.rdram + LIST, picture, sizeof picture / 4);
    strcpy((char *)n.rdram + 0x1000, "RSP Gfx ucode S2DEX  1.07");
    store(n.rdram + AT, (const uint32_t[]){0x10, 0xa00, 4, 0x780, TEXELS, 0x330002, 0, 0x60002, 0, 0x21000}, 10);
    store(n.rdram + INNER, (const uint32_t[]){0x01000000, AT, 0xb8000000, 0}, 4);
    hle_start(&n);
    CHECK(asked.triangles == before + 4 && v[1].at[0] == 640 && v[2].at[1] == 480 && !hle_counted(&n).unknown);

    /* Sprite2D: a picture of 16 bits has no palette, though it may name one (WCW Nitro); one that many sprites show is work once */
    strcpy((char *)n.rdram + 0x1000, "RSP SW Version: 2.0H, 02-12-97");
    static const uint32_t show[] = {0x09000018, AT, 0xbe000000, 0x04000400, 0xbd000000, 0x00280050};
    enum { SPRITES = 600 };
    store(n.rdram + AT, (const uint32_t[]){TEXELS, COLORS, 0x01000100, 0x00f00002, 0, 0}, 6);
    store(n.rdram + TEXELS, (const uint32_t[]){0xf8010000}, 1);
    store(n.rdram + LIST + 0x24, (const uint32_t[]){0x80000}, 1);
    for (unsigned i = 0; i < SPRITES; ++i) store(n.rdram + 0x80000 + i * sizeof show, show, 6);
    store(n.rdram + 0x80000 + SPRITES * sizeof show, (const uint32_t[]){0xb8000000, 0}, 2);
    hle_start(&n);
    CHECK(asked.triangles == before + 4 + 2 * SPRITES && asked.red[0] == 255 && !asked.bad && !hle_counted(&n).unknown);

    /* a picture that is cleared as if it were the depth image is cleared all the same (Ide Yosuke no Mahjong Juku) */
    store(n.rdram + LIST + 0x24, (const uint32_t[]){INNER}, 1);
    store(n.rdram + INNER, (const uint32_t[]){0xfe000000, FIRST, 0xba001402, 0x300000, 0xf7000000, 0xf801f801, 0xf64fc3bc, 0, 0xb8000000, 0}, 10);
    asked.filled = 0;
    hle_start(&n);
    CHECK(asked.filled == 0xff0000ff && !asked.bad);
    n64_free(&n);
    return 0;
}

static int fast_details(void)
{
    static N64 n;
    if (fast_start(&n)) return 1;

    /* What the microcode itself made of two games' normals, read from its memory: colours, and texture coordinates */
    static const struct {
        uint32_t geometry, scale, matrix[16], lights, light[5][3];
        uint32_t point[12];
        uint8_t shade[3][3];
        int st[3][2];
    } games[] = {
        {0x260004, 4032, {0xffff0000, 0, 0, 0, 0xffff0000, 0xffff0000, 0, 1, 0xfe1d0000, 0x00aa0000, 0x200, 0, 0xff550000, 0xfe1d0000}, 2,  /* Roadsters */
         {{0, 0, 0x81000000}, {0x800000, 0x800000, 0x007f0a00}, {0xffffff00, 0xffffff00, 0xf5379b00}, {0x50505000, 0x50505000, 0x0b2d6500}, {0x30303000, 0x30303000}},
         {0xff9cff9c, 0, 0, 0x360073ff, 0x64ff9c, 0, 0, 0x5b2c4dff, 0x64, 0, 0, 0xf77c1bff},
         {{0xcb, 0xcb, 0xcb}, {0xa8, 0xa8, 0xa8}, {0xd1, 0xd1, 0xd1}}, {{1693, 943}, {1868, 1312}, {1010, 1951}}},
        {0x2e0004, 2048, {0, 0xffff0000, 0xffff0000, 0xffff0000, 1, 0, 0, 1, 0xed5b0000, 0xa01a0000, 0xa01a0000, 0x12a50000}, 1,  /* S.C.A.R.S. */
         {{0, 0, 0xa6005a00}, {0x800000, 0x800000, 0x007f0080}, {0xffff0000, 0xffff0000, 0x7f00}, {0xffff0000, 0xffff0000}},
         {0x10000, 0xffff0000, 0, 0x87f7dcff, 0xffff0000, 0xffff0000, 0, 0x86f8deff, 0, 0x10000, 0, 0x89f7d6ff},
         {{0xff, 0xff}, {0xff, 0xff}, {0xff, 0xff}}, {{931, 430}, {935, 435}, {919, 414}}},
    };
    const hle_vertex *v = asked.corner;
    for (unsigned g = 0; g < 3; ++g) {
        const unsigned k = g % 2;
        uint32_t light[5][3];
        memcpy(light, games[k].light, sizeof light);
        if (g == 2) light[4][1] = 0;                             /* a colour's second copy is a load's first, third... vertex's (Re-Volt) */
        uint32_t list[32] = {0xd7000002, games[k].scale << 16 | games[k].scale, 0xd9000000, games[k].geometry, 0xdb020000, games[k].lights * 24};
        unsigned at = 6;
        for (unsigned l = 0; l < games[k].lights + 3; ++l) {
            store(n.rdram + 0x5000 + l * 16, light[l], 3);
            list[at++] = 0xdc08000a | (l * 3) << 8, list[at++] = 0x5000 + l * 16;
        }
        store(n.rdram + 0x5100, games[k].matrix, 16);
        store(n.rdram + 0x5200, games[k].point, 12);
        const uint32_t rest[] = {0xda380003, 0x5100, 0x01003006, 0x5200, 0x05000204, 0};
        memcpy(list + at, rest, sizeof rest);
        play(&n, list, at + 6);
        for (unsigned c = 0; c < 3; ++c) {
            const uint8_t less = g == 2 && c != 1 ? 0x30 : 0;
            for (unsigned e = 0; e < 3; ++e) CHECK(v[c].shade[e] == games[k].shade[c][e] - less);
            for (unsigned e = 0; e < 2; ++e) CHECK((int)((v[c].st[e] * 32 - 1.0f / 64) * 32 + 0.5f) == games[k].st[c][e]);
        }
    }
    CHECK(asked.triangles == 3 && !asked.bad && !hle_counted(&n).unknown);

    /* without perspective the RSP's 1/w scales a texture: a half, but with few bits of w 7/16 (Taz Express) */
    static const uint32_t flat[12] = {0, 0, 0x20000000, 0xffffffff, 0x10000, 0, 0x20000000, 0xffffffff, 1, 0, 0x20000000, 0xffffffff};
    store(n.rdram + 0x5200, flat, 12);
    uint32_t scaled[] = {0xd7000002, 0x80008000, 0xd9000000, 0x200004, 0xe3000c00, 0, 0xdb0e0000, 0xffff, 0x01003006, 0x5200, 0x05000204, 0};
    for (unsigned i = 0; i < 2; ++i, scaled[7] = 0x10) {
        play(&n, scaled, 12);
        CHECK((int)((v[0].st[0] * 32 - 1.0f / 64) * 32 + 0.5f) == (i ? 0x1000 * 7 / 16 : 0x1000 / 2));
    }
    /* a number of the finished matrix written over: twice as wide; and the matrix made anew without it (Kirby 64) */
    const uint32_t wider[] = {0xdb000000, 0x20000, 0xd5000001, 0, 0x01003006, 0x5200, 0x05000204, 0};
    play(&n, wider, 8);
    CHECK(asked.high[0] == 320 << 4);
    play(&n, (const uint32_t[]){0xdb000000, 0x20000, 0x01003006, 0x5200, 0x05000204, 0}, 6);
    CHECK(asked.high[0] == 480 << 4 && !hle_counted(&n).unknown);
    /* F-Zero X's: alpha by a table, which counts up here, as a normal is along a direction of 16 bits, or against it */
    static const uint32_t shiny[12] = {0, 0, 0, 0x007f0000, 0x10000, 0, 0, 0x00007f00, 1, 0, 0, 0x00800000}, up[4] = {0, 0, 0x4000};
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DFLX.Rej  fifo 2.03F", 37);
    store(n.rdram + 0x5200, shiny, 12);
    store(n.rdram + 0x5000, up, 4);
    for (unsigned i = 0; i < 256; ++i) n.rdram[0x5400 + i] = (uint8_t)i;
    play(&n, (const uint32_t[]){0xd622c0ff, 0x5400, 0xdc08030a, 0x5000, 0xd9000000, 0x260004, 0xdb020000, 24, 0x01003006, 0x5200, 0x05000204, 0}, 12);
    CHECK(v[0].shade[3] == 254 && v[1].shade[3] == 128 && v[2].shade[3] == 0 && !hle_counted(&n).unknown);
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DEX       fifo 2.08 ", 37);

    /* a triangle far beyond a small view: cut off at twice its size, or where the game says; and at its back; .Rej leaves it
     * out. A rectangle that ends before it starts: nothing */
    static const uint32_t small[4] = {160 << 16 | 120, 511 << 16, 640 << 16 | 480, 511 << 16};
    static const uint32_t point[24] = {0xfff0fff0, 0, 0, 0xffffffff, 0x10fff0, 0, 0, 0xffffffff, 0x10, 0, 0, 0xffffffff,
                                       0xffffffff, 0, 0, 0xff0000ff, 0x1ffff, 0, 0, 0xff0000ff, 1, 0x40000, 0, 0x00ff00ff};
    store(n.rdram + 0x5200, point, 24);
    store(n.rdram + 0x5300, small, 4);
    const uint32_t cuts[] = {0xdc080008, 0x5300, 0xd9000000, 0x200005, 0xdb040004, 1, 0x0100600c, 0x5200, 0x05000204, 0,
                             0xe4010004, 0x3ec000, 0xe1000000, 0, 0xf1000000, 0x04000400};
    uint32_t list[16];
    memcpy(list, cuts, sizeof list);
    list[5] = 2;
    play(&n, list, 10);
    CHECK(asked.low[0] == 80 << 4 && asked.low[1] == 60 << 4 && asked.high[0] == 240 << 4 && asked.high[1] == 180 << 4);
    play(&n, cuts, 10);
    CHECK(asked.low[0] == 120 << 4 && asked.low[1] == 90 << 4 && asked.high[0] == 200 << 4 && asked.high[1] == 150 << 4);
    const unsigned before = asked.triangles;
    list[8] = 0x0506080a;
    play(&n, list, 10);                                          /* its top is 4 deep: a quarter of it is left */
    CHECK(asked.triangles == before + 2 && asked.low[2] == 511 && asked.high[2] == 1022 && asked.low[1] == 135 << 4 && asked.high[1] == 150 << 4);
    CHECK(v[0].shade[0] == 0xbf && v[0].shade[1] == 0x3f && v[1].shade[0] == 0xff);
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DLX.Rej   fifo 2.08 ", 37);
    play(&n, list, 16);
    CHECK(asked.triangles == before + 2 && !asked.bad);
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DEX       fifo 2.08 ", 37);

    /* a tile that is clamped far away but repeats before (Super Smash Bros.); a mode command for a bit too many (Monopoly), with
     * one beside them; the combiner takes a chroma key's numbers (Taz Express) */
    const uint32_t wall[] = {0xf5101000, 0x94250, 0xf2000000, 0x7cffc, 0xd7000002, 0xffffffff, 0xeb000000, 0x80ff, 0xfc000026, 0x06fc01f9,
                             0xe200031d, 0x20552078, 0xd9000000, 0x200004, 0x01003006, 0x5230, 0x05000204, 0};
    play(&n, wall, 18);
    const hle_pipeline *key = &asked.pipeline[asked.last.pipeline];
    CHECK(asked.texture[asked.last.texture].width == 32 && asked.texture[asked.last.texture].height == 32 && asked.last.sampling == HLE_CLAMP);
    CHECK(n.rdp.mode[1] == 0x20552078 && key->color[1][1] == HLE_K4 && key->color[1][2] == HLE_K5 && key->k4 == 0x80 && key->k5 == 0xff);
    /* a decal does not write its depth, though told to: another may lie on it (Kirby 64's shadows on leaves) */
    for (unsigned i = 0; i < 2; ++i) {
        play(&n, (const uint32_t[]){0xe200001f, i ? 0x20552078 : 0x20552c78, 0x01003006, 0x5230, 0x05000204, 0}, 6);
        CHECK((asked.last.depth & 7) == (HLE_Z_TEST | (i ? HLE_Z_WRITE : HLE_Z_DECAL)));
    }
    /* a rectangle of 19x16 texels, of tiles that say 1024: its textures are not much larger (Mario Tennis' power shots) */
    const uint32_t shot[] = {0xef100000, 0, 0xfc117fff, 0xfffffc38, 0xf5100a00, 0, 0xf2000000, 0xffcffc, 0xf5100b00, 0x01000401, 0xf2000000, 0x01ffcffc,
                             0xe404c040, 0, 0xe1000000, 0, 0xf1000000, 0x04000400};
    play(&n, shot, 18);
    CHECK(asked.texture[asked.last.texture].width == 32 && asked.texture[asked.last.texture].height == 32 && v[1].st[0] - v[0].st[0] == 19.0f / 32);
    CHECK(asked.texture[asked.last.texture1].width == 16 && asked.texture[asked.last.texture1].height == 16 && n.rdp.tile[0].shi == 4092 && n.rdp.tile[1].thi == 4092);
    /* rows 22 to 25 of a tile whose 26 are more than TMEM has: it kept the last ones, from its middle on */
    for (unsigned i = 0; i < 26; ++i) n.rdram[0x60000 + i * 768] = (uint8_t)(i << 3);
    play(&n, (const uint32_t[]){0xfd10017f, 0x60000, 0xf510c000, 0x07000000, 0xf4000000, 0x075fc064, 0xf510c000, 0, 0xf2000000, 0x005fc064,
                                0xe45001a0, 0x00000190, 0xe1000000, 22 << 5, 0xf1000000, 0x04000400}, 16);
    const unsigned rows = asked.texture[asked.last.texture].height, row = (unsigned)(v[0].st[1] * (float)rows + 0.01f);
    CHECK(rows == 6 && row == 2 && asked.red[row] == 22 * 33 >> 2 && asked.red[row + 3] == 25 * 33 >> 2 && asked.last.sampling % 16 / 4 == HLE_CLAMP);
    /* rows 1016 to 1023 of a tile that is mirrored every 512: rows 7 to 0, though the texture is shorter (a soccer game's boxes) */
    play(&n, (const uint32_t[]){0xe3000a01, 0x200000, 0xf5400600, 0x00164190, 0xf2000000, 0x000bc05c, 0xe407c29c, 0x00060280, 0xe1000000, 0x7f00, 0xf1000000, 0x10000400,
                                0xe3000a01, 0}, 14);
    const float high = (float)asked.texture[asked.last.texture].height;
    CHECK(high >= 8 && fabsf(v[0].st[1] * high - 8) < 0.05f && fabsf(v[2].st[1] * high) < 0.05f && !hle_counted(&n).unknown);
    /* a triangle through all six sides of the view makes 12 new corners, and is there (the ground of a scene in Kirby 64) */
    static const uint32_t deep[16] = {0x10000, 0, 1, 0, 0, 0x10001, 0, 0xfb1e0000, 0, 0, 0, 0, 0, 0x80000000};
    static const uint32_t ground[12] = {0x09c49a70, 0xf5740000, 0, 0xffffffff, 0x8eb800c8, 0x18380000, 0, 0xffffffff, 0x0a8c3e80, 0x07d00000, 0, 0xffffffff};
    store(n.rdram + 0x5100, deep, 16);
    store(n.rdram + 0x5200, ground, 12);
    const unsigned others = asked.triangles;
    play(&n, (const uint32_t[]){0xda380003, 0x5100, 0xd9000000, 0x200005, 0xdb040004, 1, 0x01003006, 0x5200, 0x05000204, 0}, 10);
    CHECK(asked.triangles > others && !asked.bad && !hle_counted(&n).unknown);
    /* a list in circles is given up, but does not keep the game waiting */
    n.dp_done = 0;
    play(&n, (const uint32_t[]){0xde010000, 0x4000}, 2);
    CHECK(n.dp_done);
    /* a light near the vertices, for Turok 2's microcode: numbers by hand */
    const uint32_t glow[] = {0xdc080c0a, 0x5400, 0xd9000000, 0x200084, 0x01003006, 0x5230, 0x05000204, 0};
    store(n.rdram + 0x5400, (const uint32_t[]){0x1ffff, 0x4080, 0xff00000a, 0x19990000}, 4);
    memset(n.rdram + 0x5254, 0, 4);                              /* the top is no deeper than the rest */
    play(&n, glow, 8);
    CHECK(v[0].shade[0] == 255 && !v[0].shade[1] && !v[0].shade[2]);
    store(n.sp_mem + 0xfd0, (const uint32_t[]){0x7000}, 1);
    store(n.rdram + 0x75c0, (const uint32_t[]){0x32730080}, 1);
    play(&n, glow, 8);
    CHECK(v[0].shade[0] == 255 && v[0].shade[1] == 102 && v[0].shade[2] == 203 && v[2].shade[0] == 44 && v[2].shade[1] == 255 && v[2].shade[2] == 178);
    n.rdram[0x75c0] = 0;
    /* a microcode loaded in a list: .Rej leaves out what reaches the view's edges, till a load says twice as far again (Space Invaders) */
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DLX.Rej   fifo 2.08 ", 37);
    uint32_t again[] = {0xdb040004, 1, 0, 0, 0, 0, 0xd9000000, 0x200004, 0x01003006, 0x5230, 0x05000204, 0};
    const unsigned drawn = asked.triangles;
    play(&n, again, 12);
    CHECK(asked.triangles == drawn);
    memcpy(again + 2, (const uint32_t[]){0xe1000000, 0x1000, 0xdd0007ff, 0x7000}, 16);
    play(&n, again, 12);
    CHECK(asked.triangles == drawn + 1 && !hle_counted(&n).unknown);
    memcpy(n.rdram + 0x1000, "RSP Gfx ucode F3DEX       fifo 2.08 ", 37);

    /* the depth's memory, cleared as 10 rows of 320 pixels, is that of 50 rows of 64 too (Mario Tennis' figures) */
    play(&n, (const uint32_t[]){0xef300000, 0, 0xff10003f, 0x200000, 0xf60fc0fc, 0, 0xfe000000, 0x300000, 0xff10013f, 0x300000, 0xf7000000, 0xfffcfffc, 0xf64fc024, 0}, 14);
    CHECK(asked.cleared[0] == 50 && asked.cleared[1] == 10);
    /* and it may be cleared before it is named the depth image: once, for the first that is drawn with it (Ocarina of Time's Link) */
    asked.cleared[0] = asked.cleared[1] = 0;
    uint32_t early[] = {0xef300000, 0, 0xed000000, 0x1001c0, 0xff10003f, 0x380000, 0xf7000000, 0xfffcfffc, 0xf60fc1bc, 0, 0xff10003f, 0x200000, 0xf60fc1bc, 0,
                        0xfe000000, 0x380000, 0xef000000, 0x30, 0xd9000000, 0x200005, 0x01003006, 0x5230, 0x05000204, 0};
    play(&n, early, 24);
    CHECK(asked.cleared[0] == 112 && !asked.cleared[1]);
    /* and the game looks there, where RDRAM has nothing: it gets the card's depths, once (the halos of its flames) */
    const uint32_t looks = hle_counted(&n).reads, behind = 0x380000 + 50 * 128;
    hle_fetch(&n, behind, behind + 2);
    hle_fetch(&n, behind, behind + 2);
    CHECK(hle_counted(&n).reads == looks + 1 && !asked.bad);
    CHECK(n.rdram[behind] == 0xff && n.rdram[behind + 1] == 0xfc && n.rdram[behind + 2] == 0x20 && !n.rdram[behind + 3] && !n.rdram[behind + 4] && !n.rdram[behind + 5]);
    asked.cleared[0] = 0;
    early[8] = 0xe7000000;                                       /* not cleared again */
    play(&n, early, 24);
    CHECK(!asked.cleared[0]);

    /* a game clips at 480 rows: of a usual screen no more than PAL's; of one of 449 all, though none was shown yet (Duke Nukem) */
    uint32_t clips[] = {0xef300000, 0, 0xed000000, 0x500780, 0xff10013f, 0x500000, 0xf64fc77c, 0, 0xed000000, 0x5003c0};
    n.vi[VI_WIDTH] = 320, n.vi[VI_V_START] = 0x2d0237, n.vi[VI_Y_SCALE] = 0x400;
    play(&n, clips, 10);
    CHECK(asked.made == 288);
    clips[5] = 0x580000, n.vi[VI_Y_SCALE] = 0x20006e5;
    play(&n, clips, 10);
    CHECK(asked.made == 457);

    /* the right half of two, by an address in the first row, is drawn into the screen (Super Bowling); but two screens side by side,
     * each in a task of its own, are two (Lode Runner 3-D) */
    enum { SCREEN = 0x600000, HALF = SCREEN + 160 * 2 };
    const uint32_t halves[] = {0xef300000, 0, 0xed000000, 0x5003c0, 0xff10013f, SCREEN, 0xf64fc3bc, 0, 0xed000000, 0x2803c0, 0xff10013f, HALF, 0xf627c3bc, 0,
                               0xef000000, 0, 0xfcffffff, 0xfffcf87c, 0xe404c040, 0x4000, 0xe1000000, 0, 0xf1000000, 0x04000400};
    asked.made = 0;
    play(&n, halves, 24);
    CHECK(asked.made == 240 && asked.fill.x == 160 && asked.fill.width == 160 && asked.last.image == asked.fill.image && asked.last.x == 160 && asked.last.width == 160);
    CHECK(v[0].at[0] == 161 && v[0].at[1] == 0 && v[1].at[0] == 179);
    const unsigned screen = asked.fill.image;
    const uint32_t corner[] = {0xed000000, 0x5003c0, 0xff10013f, SCREEN, 0xd9000000, 0x200004, 0x01003006, 0x5230, 0x05000204, 0,
                               0xed000000, 0x2803c0, 0xff10013f, HALF, 0x05000204, 0};
    play(&n, corner, 10);
    const float left = v[0].at[0] / v[0].at[3];
    play(&n, corner, 16);
    CHECK(asked.last.x == 160 && fabsf(v[0].at[0] / v[0].at[3] - left - 160) < 0.01f);
    play(&n, (const uint32_t[]){0xef300000, 0, 0xed000000, 0x2803c0, 0xff10013f, HALF, 0xf627c3bc, 0}, 8);
    CHECK(!asked.fill.x && asked.fill.image != screen);
    play(&n, (const uint32_t[]){0xef300000, 0, 0xed000000, 0x5003c0, 0xff10013f, SCREEN, 0xf64fc3bc, 0, 0xff10013f, HALF, 0xf64fc3bc, 0}, 12);
    CHECK(!asked.fill.x);                                        /* as wide as the screen: no part of it */

    /* the CPU reads a picture that only the card has; the next one begins in its last page, and stays there */
    enum { SECOND = FIRST + 320 * 240 * 2, LAST = SECOND - 2, PAGE_BITS = 12 };
    const uint32_t reads = hle_counted(&n).reads;
    const uint32_t both[] = {0xef300000, 0, 0xf64fc3bc, 0, 0xff10013f, SECOND, 0xf64fc3bc, 0};
    play(&n, both, 8);
    CHECK(n.cpu.written[FIRST >> PAGE_BITS] & n.cpu.written[SECOND >> PAGE_BITS] & VR4300_AWAY && !n.rdram[LAST + 1] && !(asked.filled >> 24));
    hle_fetch(&n, LAST, LAST + 2);
    CHECK(hle_counted(&n).reads == reads + 1 && n.rdram[LAST] == 0x3f && n.rdram[LAST + 1] == 0x41);  /* column 319, row 239, as ask_read has them */
    CHECK(!(n.cpu.written[FIRST >> PAGE_BITS] & VR4300_AWAY) && n.cpu.written[SECOND >> PAGE_BITS] & VR4300_AWAY && !n.rdram[SECOND + 641]);
    /* so many others that it makes room: RDRAM gets it */
    for (uint32_t i = 1; i <= HLE_IMAGES; ++i) play(&n, (const uint32_t[]){0xef300000, 0, 0xff10013f, SECOND + i * 0x30000, 0xf64fc3bc, 0}, 6);
    CHECK(hle_counted(&n).reads >= reads + 2 && n.rdram[SECOND + 641] == 1);
    /* the VI shows one of them, or a little more: the card has it; it slides from one into the next: both are read */
    memcpy(&n.vi[VI_CONTROL], (const uint32_t[]){2, FIRST + 8 * 640, 320}, 12);
    memcpy(&n.vi[VI_H_START], (const uint32_t[]){108 << 16 | 748, 34 << 16 | 514, 0, 512, 1024}, 20);
    memset(n.rdram + FIRST, 0, 2 * (SECOND - FIRST));
    play(&n, both, 8);
    const uint32_t shown = hle_counted(&n).reads;
    vi_scanout(&n);
    CHECK(hle_counted(&n).reads == shown && !n.picture[300]);
    n.vi[VI_ORIGIN] = FIRST + 120 * 640;
    vi_scanout(&n);
    CHECK(hle_counted(&n).reads == shown + 2 && n.rdram[LAST] == 0x3f && n.rdram[SECOND + 641] == 1 && n.picture[300]);
    /* the screen is not a small picture that starts at the same place (Ocarina of Time's Link) */
    play(&n, both, 8);
    for (unsigned i = 0; i < 12; ++i) play(&n, (const uint32_t[]){0xef300000, 0, 0xed000000, 0x1001c0, 0xff10003f, FIRST, 0xf60fc1bc, 0}, 8);
    n.vi[VI_ORIGIN] = FIRST + 640;
    vi_scanout(&n);
    CHECK(asked.shown == 320);
    /* a task that draws into the picture shown is not seen until it is done (Banjo-Kazooie) */
    n.hle_due = n.dp_done = 0;
    const unsigned were = asked.triangles;
    play(&n, corner, 10);
    n.vi[VI_ORIGIN] = SCREEN + 640;
    play(&n, corner, 10);
    CHECK(n.hle_due && asked.triangles == were + 2 && asked.shown == 320);
    vi_scanout(&n);
    CHECK(asked.seen == were + 1);
    n.hle_due = n.dp_done = 0;
    vi_scanout(&n);
    CHECK(asked.seen == were + 2);
    n.rdp.status |= DPC_FREEZE;                                  /* nor while the game holds the RDP for it */
    play(&n, (const uint32_t[]){0xed000000, 0x5003c0, 0xff10013f, SCREEN, 0xd9000000, 0x200004, 0x01003006, 0x5230, 0x05000204, 0, 0xe9000000, 0}, 12);
    n.hle_due = n.dp_done = 0;
    vi_scanout(&n);
    CHECK(asked.triangles == were + 3 && asked.seen == were + 2);
    n.rdp.status &= ~(uint32_t)DPC_FREEZE;
    hle_go_on(&n);
    vi_scanout(&n);
    CHECK(asked.seen == were + 3);
    CHECK(!n.rdram[SECOND + HLE_IMAGES * 0x30000 + 641] && hle_open(&n, NULL, false) && n.rdram[SECOND + HLE_IMAGES * 0x30000 + 641] == 1);
    CHECK(closed == 1 && !asked.bad);
    n64_free(&n);
    return 0;
}

/* Others write black into a picture that only the card has, where RDRAM has been black for long: that is painted, all else
 * stays the card's, and nothing of the card's is put over it later (Tonic Trouble's cells) */
static int fast_writes(void)
{
    static N64 n;
    enum { ROW = FIRST + 100 * 640, PIXEL = ROW + 16 * 2, AWAY = 0x400000 };
    const uint64_t cached = 0xffffffff80000000, direct = 0xffffffffa0000000;
    static const uint32_t again[] = {0xef300000, 0, 0xf64fc3bc, 0}, dot[] = {0x2f300000, 0, 0x37000000, 0, 0x36000000 | 16 << 14 | 100 << 2, 16 << 14 | 100 << 2};
    static const unsigned across[] = {1, 1, 8, 1, 1};            /* pixels */
    static const char path[] = "n64_tests.state";
    char err[200];
    if (fast_start(&n)) return 1;
    for (unsigned way = 0; way < sizeof across / sizeof *across; ++way) {
        memset(n.rdram + FIRST, 0, 320 * 240 * 2);
        play(&n, again, 4);
        const uint32_t painted = hle_counted(&n).painted;
        n.cpu.r[4] = cached | PIXEL;
        switch (way) {
        case 0: vr4300_store(&n.cpu, direct | PIXEL, 2, 0); break;
        case 1: vr4300_store(&n.cpu, cached | PIXEL, 2, 0); break;
        case 2:                                                  /* a line of its own, filled from nowhere */
            vr4300_cache(&n.cpu, 0xbc8d0000);
            for (unsigned i = 0; i < 16; i += 8) vr4300_store(&n.cpu, n.cpu.r[4] + i, 8, 0);
            break;
        case 3:                                                  /* a DMA */
            for (unsigned i = 0; i < 3; ++i) n.cpu.bus.write(&n, 0x04600000 + (i < 2 ? i * 4 : 12), (const uint32_t[]){PIXEL, 0x10000000, 1}[i], 4);
            break;
        case 4:                                                  /* the RDP, for a microcode that is not known */
            n.rsp_running = true;
            rdp_list(&n, dot, 6);
            rdp_flush(&n);
            n.rsp_running = false;
            break;
        }
        vr4300_store(&n.cpu, n.cpu.r[4] + AWAY, 2, 0);           /* the line makes room */
        hle_fetch(&n, FIRST, FIRST + 320 * 240 * 2);
        for (unsigned x = 0; x < 320; ++x) {
            const unsigned is = n.rdram[ROW + x * 2] << 8 | n.rdram[ROW + x * 2 + 1];
            CHECK(is == (x >= 16 && x < 16 + across[way] ? 0 : (x & 0xff) >> 3 << 11 | 100 >> 3 << 6 | (x != 1)));
        }
        play(&n, again, 4);
        CHECK(hle_counted(&n).painted == painted + 1 && asked.over == across[way] && asked.first == 100 * 320 + 16);
    }
    /* a saved state, and the start: the card's pictures are none of theirs */
    vr4300_store(&n.cpu, direct | PIXEL, 2, 0);
    CHECK(!n64_state_save(&n, path));
    play(&n, again, 4);
    CHECK(!n64_state_load(&n, path, err, sizeof err));
    hle_fetch(&n, FIRST, FIRST + 320 * 240 * 2);
    CHECK(!n.rdram[PIXEL] && n.rdram[PIXEL + 16] == 0x1b);
    /* a picture of 65x3 pixels ends in the middle of a line that the CPU reads for what comes after it */
    uint64_t v;
    play(&n, (const uint32_t[]){0xef300000, 0, 0xff100040, AWAY, 0xf6100008, 0}, 6);
    CHECK(vr4300_load(&n.cpu, cached | (AWAY + 0x18f), 1, &v) && vr4300_load(&n.cpu, cached | (AWAY + 0x180), 2, &v) && v == 0x3801);
    play(&n, (const uint32_t[]){0xef300000, 0, 0xff10013f, N64_RDRAM - 256, 0xf64fc3bc, 0}, 6);  /* one whose first row goes beyond RDRAM */
    play(&n, again, 4);
    n64_reset(&n);
    hle_fetch(&n, FIRST, FIRST + 320 * 240 * 2);
    CHECK(!n.rdram[PIXEL + 16] && !asked.bad);
    /* nothing is marked once the card is closed, however often a page is written to */
    hle_open(&n, NULL, false);
    for (unsigned i = 0; i < VR4300_PAGES; ++i) {
        CHECK(!(n.cpu.written[i] & VR4300_AWAY));
        n.cpu.written[i] = ((1u << i % 32) - 2) & ~VR4300_AWAY;
        vr4300_ram_written(&n.cpu, i << 12, 1 << 12);
        CHECK(!(n.cpu.written[i] & VR4300_AWAY));
    }
    remove(path);
    n64_free(&n);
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
    static const uint32_t blend[2] = {0x005041c8, 0x001041c8};   /* the first of two without memory: scaled, that is another pixel's (rdp.c) */
    for (uint32_t cycle = 0; cycle < 4; ++cycle) {
        const uint32_t edge = cycle < 2 ? 0 : 4;                 /* copy and fill draw the pixel of the right edge */
        const uint32_t set[] = {0xff10013f, 0x200000, 0xed000000, 0x5003c0, 0xef002c00 | cycle << 20, cycle < 2 ? blend[cycle] : 0,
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

/* A second of a 24 kHz ramp at 48 kHz: each sample, and the middle between it and the next, 12 late. */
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
    CHECK(abs(n->sound[2 * 200] - 704) <= 2 && abs(n->sound[2 * 201] - 708) <= 2 && n->sound[2 * 200 + 1] == 0);
    CHECK(n->sound[2 * 3000] == 0);                              /* the buffer has ended */
    /* 60 fields of 263 lines are as long as the VI's clock says, though each line begins late: what sound a game makes for a
     * field would run out (Banjo-Kazooie). And two buffers in a row have no gap. */
    static const uint32_t slow[] = {0x0062001a, 0x00002012, 0x0062001a, 0x00002012, 0x1000fffb, 0};  /* divisions: an event waits for one's end */
    for (int i = 0; i < 24; ++i) n->rdram[0x4000 + i] = (uint8_t)(slow[i / 4] >> (24 - 8 * (i % 4)));
    n->cpu.pc = 0xffffffff80004000ull, n->cpu.next = n->cpu.pc + 4;
    n->vi[VI_CONTROL] = 2, n->vi[VI_V_SYNC] = 525, n->vi[VI_H_SYNC] = 3093, n->vi[VI_V_START] = 0x250000;
    n64_run_frame(n);
    n64_run_frame(n);
    const uint64_t from = n->cpu.cycles;
    for (int i = 0; i < 60; ++i) n64_run_frame(n);
    CHECK(llabs((long long)(n->cpu.cycles - from) - (long long)(60ull * 263 * 3094 * N64_CLOCK / 48681818)) < 200);
    for (int i = 0; i < 1000; ++i) n->rdram[0x1000 + i * 4] = 0x10, n->rdram[0x1001 + i * 4] = 0;
    n->ai_count = 2, n->ai_len[0] = n->ai_len[1] = 2000, n->ai_addr[0] = n->ai_addr[1] = 0x1000;
    n->ai_started = n->cpu.cycles, n->ai_next = n->cpu.cycles + N64_CLOCK / 24005 * 500, n->ai_taken = 0, n->sound_length = 0;
    for (int i = 0; i < 600; ++i) {                              /* an end is late by a hundredth of a sample */
        n64_run_frame(n);
        n->ai_count = 2, n->ai_len[1] = 2000, n->ai_addr[1] = 0x1000;
    }
    CHECK(n->sound_length / 2 > 470000);
    for (int i = 100; i < 470000; ++i) CHECK(abs(n->sound[2 * i] - 0x1000) <= 1);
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
    CHECK(n->cpu.written[1] == generation + 2 && n->cpu.bus.ram == n->rdram);  /* recompiled code is checked again */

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

/* The scaled thread draws while the machine is reset, loads states, changes the
 * scale and closes: the picture sent before is whole (and -DSANITIZE=thread finds no race). */
static int scaled_busy(void)
{
    static N64 n;
    static uint32_t picture[640 * 288 * 4];
    unsigned width, height;
    times = 2;
    if (rdp_lists(&n, 5, false)) return 1;
    times = 0;
    n.rom = calloc(1, 0x1000);
    CHECK(n.rom);
    dpc_write(&n, 0, LIST);                                      /* all of it again: the reset comes while that is drawn */
    dpc_write(&n, 1, (uint32_t)(list - n.rdram));
    n64_reset(&n);
    n64_scaled_picture(&n, picture, sizeof picture / sizeof *picture, &width, &height, NULL);
    uint32_t shown = 2166136261u;
    for (unsigned i = 0; i < width * height; ++i) shown = (shown ^ picture[i]) * 16777619u;
    CHECK(shown == 0x90a5cb40);                                  /* rdp_scaled's, at 2 times */
    vi_scanout(&n);
    if (states(&n)) return 1;
    vi_scanout(&n);
    CHECK(n64_scale(&n, 4));
    vi_scanout(&n);
    n64_free(&n);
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
    CHECK(n64_pal_region(0x50) && !n64_pal_region(0x45) && !n64_pal_region(0));  /* P, E, none */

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
    if (rsp_small(&n) || rsp_times(&n) || rsp_random(&n) || rdp_lists(&n, 5, false) || rdp_scaled(&n) || rdp_queue() || rdp_times() || rdp_strips() || card_fails() || fast_graphics() || fast_older() || fast_older_details() || fast_details() || fast_writes()) return 1;
    uint32_t drawn = hash(n.rdram + FRAMEBUFFERS, LISTS * 0x4000), shown = 2166136261u;
    for (unsigned i = 0; i < n.width * n.height; ++i) shown = (shown ^ n.picture[i]) * 16777619u;
    if (drawn != 0x84828a29 || shown != 0x2ca5a17c) {
        printf("FAIL: the display lists drew %08x, the VI showed %08x\n", (unsigned)drawn, (unsigned)shown);
        return 1;
    }
    if (states(&n) || scaled_busy()) return 1;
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
