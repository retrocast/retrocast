/* The Nintendo 64 machine: the physical memory map, the RCP's interfaces
 * and their events on one timeline, the cartridge and the boot. The RSP
 * is in rsp.c, the RDP in rdp.c, the VI's picture in vi.c. n64-systemtest
 * checks the registers; how each behaves, and the PI's times, follow ares
 * (docs/sources.md):
 *
 * Copyright (c) 2004-2025 ares team, Near et al
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE. */
#include "n64.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pif.h"
#include "save.h"
#include "zip.h"  /* zip_crc32 */

enum { NEVER = 0 };  /* an event time of 0: none pending */
enum { RSP_SLICE = 128 };  /* the RSP runs at most this many CPU cycles behind; an access to its side catches it up */

static uint64_t get_be(const uint8_t *p, unsigned size)
{
    uint64_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | p[i];
    return v;
}

static void put_be(uint8_t *p, uint64_t v, unsigned size)
{
    for (unsigned i = size; i-- > 0; v >>= 8) p[i] = (uint8_t)v;
}

/* -- the ROM ---------------------------------------------------------- */

bool n64_byteswap(uint8_t *rom, size_t size)
{
    if (size < 4) return false;
    uint32_t first = (uint32_t)get_be(rom, 4);
    if (first == 0x80371240u) return true;                        /* .z64: big endian */
    if (first == 0x37804012u) {                                   /* .v64: bytes of each half swapped */
        for (size_t i = 0; i + 1 < size; i += 2) {
            uint8_t t = rom[i]; rom[i] = rom[i + 1]; rom[i + 1] = t;
        }
        return true;
    }
    if (first == 0x40123780u) {                                   /* .n64: little-endian words */
        for (size_t i = 0; i + 3 < size; i += 4) {
            uint8_t a = rom[i], b = rom[i + 1];
            rom[i] = rom[i + 3]; rom[i + 1] = rom[i + 2]; rom[i + 2] = b; rom[i + 3] = a;
        }
        return true;
    }
    return false;
}

static uint32_t rotl(uint32_t v, uint32_t s) { return v << (s & 31) | v >> (-s & 31); }
static uint32_t rotr(uint32_t v, uint32_t s) { return v >> (s & 31) | v << (-s & 31); }

static uint32_t mix(uint32_t a0, uint32_t a1, uint32_t a2)
{
    if (!a1) a1 = a2;
    uint64_t p = (uint64_t)a0 * a1;
    uint32_t d = (uint32_t)(p >> 32) - (uint32_t)p;
    return d ? d : a0;
}

/* The checksum IPL2 takes of the boot code (1008 words from 0x40) with a
 * CIC's seed: the console boots only when it matches the CIC's own.
 * Written from ares's description (docs/sources.md). */
static uint64_t ipl2_checksum(const uint8_t *ipl3, uint32_t seed)
{
    uint32_t data = (uint32_t)get_be(ipl3, 4), init = (0x6c078965u * (seed & 0xff) + 1) ^ data;
    uint32_t st[16], next = data, last;
    for (int i = 0; i < 16; ++i) st[i] = init;
    for (uint32_t loop = 1;; ++loop) {
        last = data;
        data = next;
        st[0] += mix(1007 - loop, data, loop);
        st[1] = mix(st[1], data, loop);
        st[2] ^= data;
        st[3] += mix(data + 5, 0x6c078965u, loop);
        st[9] = last < data ? mix(st[9], data, loop) : st[9] + data;
        st[4] += rotr(data, last & 31);
        st[7] = mix(st[7], rotl(data, last & 31), loop);
        st[6] = data < st[6] ? (st[3] + st[6]) ^ (data + loop) : (st[4] + data) ^ st[6];
        st[5] += rotl(data, last >> 27);
        st[8] = mix(st[8], rotr(data, last >> 27), loop);
        if (loop == 1008) break;
        next = (uint32_t)get_be(ipl3 + 4 * loop, 4);
        st[15] = mix(mix(st[15], rotl(data, last >> 27), loop), rotl(next, data >> 27), loop);
        st[14] = mix(mix(st[14], rotr(data, last & 31), loop), rotr(next, data & 31), loop);
        st[13] += rotr(data, data & 31) + rotr(next, next & 31);
        st[10] = mix(st[10] + data, next, loop);
        st[11] = mix(st[11] ^ data, next, loop);
        st[12] += st[8] ^ data;
    }
    uint32_t buf[4] = {st[0], st[0], st[0], st[0]};
    for (uint32_t i = 0; i < 16; ++i) {
        data = st[i];
        uint32_t t = buf[0] + rotr(data, data & 31);
        buf[0] = t;
        buf[1] = data < t ? buf[1] + data : mix(buf[1], data, i);
        buf[2] = ((data >> 1) & 1) == (data & 1) ? buf[2] + data : mix(buf[2], data, i);
        buf[3] = (data & 1) ? buf[3] ^ data : mix(buf[3], data, i);
    }
    return ((uint64_t)mix(buf[0], buf[1], 16) << 32 | (buf[3] ^ buf[2])) & 0xffffffffffffull;
}

/* Each CIC's seed and the checksum IPL2 expects; the PAL chips share their
 * NTSC twin's. */
int n64_cic(const uint8_t *rom)
{
    static const struct { int cic; uint32_t seed; uint64_t sum; } known[] = {
        {CIC_6101, 0x3f, 0x45cc73ee317aull}, {CIC_7102, 0x3f, 0x44160ec5d9afull},
        {CIC_6102, 0x3f, 0xa536c0f1d859ull}, {CIC_6103, 0x78, 0x586fd4709867ull},
        {CIC_6105, 0x91, 0x8618a45bc2d3ull}, {CIC_6106, 0x85, 0x2bbad4e6eb74ull},
    };
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; ++i)
        if (ipl2_checksum(rom + 0x40, known[i].seed) == known[i].sum) return known[i].cic;
    return CIC_UNKNOWN;
}

/* -- interrupts and the timeline -------------------------------------- */

static void mi_update(N64 *n)
{
    vr4300_set_line(&n->cpu, 2, (n->mi_intr & n->mi_mask) != 0);
}

static void mi_raise(N64 *n, uint32_t bit) { n->mi_intr |= bit; mi_update(n); }
static void mi_lower(N64 *n, uint32_t bit) { n->mi_intr &= ~bit; mi_update(n); }

static uint64_t now(const N64 *n) { return n->rsp_running ? n->rsp.clock / 2 : n->cpu.cycles; }

static uint32_t video_clock(const N64 *n) { return n->pal ? 49656530u : 48681818u; }

/* -- the VI ----------------------------------------------------------- */

static bool vi_active(const N64 *n) { return (n->vi[VI_CONTROL] & 3) != 0; }

/* One line, as ares counts them: the VI interrupt at its line, the field
 * scanned out at V_START. */
static void vi_line(N64 *n)
{
    uint32_t cycles;
    if (vi_active(n)) {
        uint32_t halflines = n->vi[VI_V_SYNC] & 0x3ff, coincidence = n->vi[VI_V_INTR] & 0x3ff;
        ++n->vi_line;
        if ((n->vi_line << 1 | n->vi_field) >= halflines + 1) {
            n->vi_line = 0;
            n->vi_field ^= !(halflines & 1);
        }
        if (n->vi_line == ((n->vi[VI_V_START] >> 16) & 0x3ff) >> 1) {
            rdp_flush(n);
            vi_scanout(n);
            ++n->frames;
            n->frame_done = true;
        }
        if (halflines & 1) {                                     /* progressive */
            if (n->vi_line == coincidence >> 1) mi_raise(n, MI_VI);
        } else {                                                 /* interlaced */
            uint32_t halfline = n->vi_line << 1 | n->vi_field;
            if ((coincidence & 1) && n->vi_line == coincidence >> 1) mi_raise(n, MI_VI);
            if (!(coincidence & 1)) {
                if (!n->vi_field && halfline == coincidence) mi_raise(n, MI_VI);
                if (n->vi_field && halfline + 1 == coincidence) mi_raise(n, MI_VI);
                if (!n->vi_field && halfline == halflines && coincidence == 0) mi_raise(n, MI_VI);
            }
        }
        cycles = (n->vi[VI_H_SYNC] & 0xfff) + 1;
    } else {
        /* the VI is off: no lines, but a field's time still passes for the frontend */
        n->vi_line = 0;
        cycles = 0x800;
        if (++n->vi_idle >= video_clock(n) / (n->pal ? 50 : 60) / 0x800) {
            n->vi_idle = 0;
            ++n->frames;
            n->frame_done = true;
        }
    }
    uint64_t scaled = (uint64_t)cycles * N64_CLOCK + n->vi_fraction;
    /* From when this line was due: from now, each a few cycles late, fields are 0.2% too long. Banjo-Kazooie's sound, made for two
     * fields at a time, then ran out 24 times a second. */
    const uint64_t length = scaled / video_clock(n);
    n->vi_next = (n->vi_next + length > now(n) ? n->vi_next : now(n)) + length;
    n->vi_fraction = scaled % video_clock(n);
}

static uint32_t vi_read(N64 *n, unsigned r)
{
    if (r == VI_V_CURRENT) return (n->vi_line << 1 | n->vi_field) & 0x3ff;
    return r < 14 ? n->vi[r] : 0;
}

static void vi_write(N64 *n, unsigned r, uint32_t v)
{
    static const uint32_t mask[14] = {0x1ffff, 0xffffff, 0xfff, 0x3ff, 0, 0x3fffffff, 0x3ff,
                                      0x1f0fff, 0xfff0fff, 0x3ff03ff, 0x3ff03ff, 0x3ff03ff, 0xfff0fff, 0xfff0fff};
    if (r >= 14) return;
    if (r == VI_V_CURRENT) {
        mi_lower(n, MI_VI);
        return;
    }
    n->vi[r] = v & mask[r];
}

/* -- the AI ----------------------------------------------------------- */

unsigned n64_ai_rate(const N64 *n)
{
    unsigned rate = video_clock(n) / ((n->ai_dacrate & 0x3fff) + 1);
    return rate ? rate : 1;
}

/* A buffer starts playing: its end is the next AI event. */
static void ai_start(N64 *n, uint64_t at)
{
    uint64_t samples = n->ai_len[0] / 4;
    n->ai_started = at;
    n->ai_next = at + (samples * N64_CLOCK) / n64_ai_rate(n) + 1;
    n->ai_taken = 0;
}

/* A low pass at 0.9 of half the game's rate, by the time since a sample, in PHASES of one: a windowed sinc. A straight line
 * between two samples leaves a hiss above what the game has, 35 dB below it. */
enum { TAPS = N64_SOUND_TAPS, PHASES = 64 };
static int16_t taps[PHASES + 1][TAPS];                           /* a phase's add up to 32768 */

static double bessel(double x)                                   /* I0, for Kaiser's window */
{
    double sum = 1, term = 1;
    for (int k = 1; k < 24; ++k) sum += term *= x * x / (4.0 * k * k);
    return sum;
}

static void make_taps(void)
{
    for (int p = 0; p <= PHASES; ++p) {
        double w[TAPS], all = 0;
        for (int k = 0; k < TAPS; ++k) {
            const double at = k - (TAPS / 2 - 1) - (double)p / PHASES, x = 0.9 * 3.14159265358979323846 * at, edge = 1 - at * at * 4 / (TAPS * TAPS);
            all += w[k] = (x ? sin(x) / x : 1) * bessel(6 * sqrt(edge > 0 ? edge : 0));
        }
        int rest = 32768;
        for (int k = 0; k < TAPS; ++k) rest -= taps[p][k] = (int16_t)lround(w[k] / all * 32768);
        taps[p][TAPS / 2 - 1 + p * 2 / PHASES] += (int16_t)rest;
    }
}

static void take_sample(N64 *n, int16_t left, int16_t right)
{
    n->ai_at = (n->ai_at + 1) % TAPS;
    for (unsigned twice = 0; twice < 2; ++twice) n->ai_past[0][n->ai_at + twice * TAPS] = left, n->ai_past[1][n->ai_at + twice * TAPS] = right;
}

/* The playing buffer's samples before `end` */
static void take_samples(N64 *n, uint64_t end)
{
    for (; n->ai_taken < end; ++n->ai_taken) {
        const uint8_t *p = n->rdram + ((n->ai_addr[0] + n->ai_taken * 4) & (N64_RDRAM - 1));
        take_sample(n, (int16_t)get_be(p, 2), (int16_t)get_be(p + 2, 2));
    }
}

/* The sound up to a time, at N64_SOUND_RATE, half of TAPS of the game's samples late; silence with no buffer playing.
 * Called before anything about the buffers changes.
 * shortcut: the buffers are read when they play, not by a DMA before. */
static void sound_to(N64 *n, uint64_t time)
{
    enum { TICKS = N64_CLOCK / 6000 };                           /* a sample lasts TICKS / 8 cycles */
    const uint64_t unit = (uint64_t)N64_CLOCK * 8, rate = n64_ai_rate(n), end = time * 8, started = n->ai_started * 8;
    const bool on = n->ai_count && (n->ai_control & 1);
    if (!taps[0][TAPS / 2 - 1]) make_taps();
    for (uint64_t t; (t = n->sound_at * TICKS) < end; ++n->sound_at) {
        if (n->sound_length + 2 > n->sound_cap) {
            size_t cap = n->sound_cap ? n->sound_cap * 2 : 8192;
            int16_t *p = realloc(n->sound, cap * sizeof *p);
            if (!p) return;
            n->sound = p;
            n->sound_cap = cap;
        }
        const uint64_t played = on && t >= started ? (t - started) * rate : 0, i = played / unit;
        int32_t part = 0;                                        /* of a phase, in 32768ths */
        const int16_t *a = taps[0];
        if (on && t >= started && i < n->ai_len[0] / 4) {
            take_samples(n, i + 1);
            const uint32_t phase = (uint32_t)((played % unit) * (PHASES * 32768ull) / unit);
            a = taps[phase >> 15];
            part = phase & 0x7fff;
        } else {
            take_sample(n, 0, 0);
        }
        const int16_t *b = part ? a + TAPS : a;
        for (unsigned side = 0; side < 2; ++side) {
            const int16_t *past = n->ai_past[side] + n->ai_at + 1;  /* the oldest first */
            int64_t sum = 1 << 29;
            for (unsigned k = 0; k < TAPS; ++k) sum += (int64_t)past[k] * (a[k] * 32768 + (b[k] - a[k]) * part);
            sum >>= 30;
            n->sound[n->sound_length++] = (int16_t)(sum < -32768 ? -32768 : sum > 32767 ? 32767 : sum);
        }
    }
}
static void sound_run(N64 *n) { sound_to(n, now(n)); }

static void ai_done(N64 *n)
{
    const uint64_t at = n->ai_next - 1;                          /* the next begins just then, however late this is */
    n->ai_next = NEVER;
    if (!n->ai_count) return;
    sound_to(n, at);
    take_samples(n, n->ai_len[0] / 4);
    if (--n->ai_count) {
        n->ai_addr[0] = n->ai_addr[1];
        n->ai_len[0] = n->ai_len[1];
        mi_raise(n, MI_AI);
        ai_start(n, at);
    } else {
        n->ai_len[0] = 0;
    }
}

static uint32_t ai_read(N64 *n, unsigned r)
{
    if (r == 3) {                                                /* AI_STATUS */
        uint32_t v = 1u << 20 | 1u << 24 | (n->ai_control & 1) << 25;
        if (n->ai_count > 1) v |= 1u << 0 | 1u << 31;
        if (n->ai_count > 0) v |= 1u << 30;
        return v;
    }
    if (!n->ai_count) return n->ai_len[0] & 0x3ffff;             /* AI_LENGTH, mirrored */
    uint64_t played = (now(n) - n->ai_started) * n64_ai_rate(n) / N64_CLOCK * 4;
    return played >= n->ai_len[0] ? 0 : (uint32_t)(n->ai_len[0] - played) & 0x3fff8;
}

static void ai_write(N64 *n, unsigned r, uint32_t v)
{
    sound_run(n);
    switch (r) {
    case 0: if (n->ai_count < 2) n->ai_addr[n->ai_count] = v & 0xfffff8; break;
    case 1:
        if (n->ai_count < 2) {
            n->ai_len[n->ai_count] = v & 0x3fff8;
            if (n->ai_count++ == 0) {
                mi_raise(n, MI_AI);
                ai_start(n, now(n));
            }
        }
        break;
    case 2: n->ai_control = v & 1; break;
    case 3: mi_lower(n, MI_AI); break;
    case 4: n->ai_dacrate = v & 0x3fff; break;
    case 5: n->ai_bitrate = v & 15; break;
    }
}

/* RDRAM about to be written by a DMA; what lies past its end is not (or wraps to its start). */
static void rdram_written(N64 *n, uint32_t from, uint32_t bytes)
{
    if (from >= N64_RDRAM) return;
    if (n->hle) hle_fetch(n, from, from + bytes);
    uint32_t fits = N64_RDRAM - from;
    vr4300_ram_written(&n->cpu, from, bytes < fits ? bytes : fits);
    if (bytes > fits) vr4300_ram_written(&n->cpu, 0, bytes - fits);
}

/* -- the PI and the cartridge ----------------------------------------- */

/* A 16-bit read on the cartridge bus. Nothing there: the bus keeps the
 * address's low half. */
static uint16_t cart_half(N64 *n, uint32_t a)
{
    if (a >= 0x10000000u && a < 0x1fc00000u) {
        uint32_t off = a - 0x10000000u;
        if (off + 1 < n->rom_size) return (uint16_t)get_be(n->rom + off, 2);
    }
    return (uint16_t)a;
}

/* The next half of a transfer, from address a. The bus is given an address
 * at its start and where a page of the bus's domain begins (PI_BSD_PGS);
 * in between a chip counts by itself, FlashRAM in its own way. */
static uint16_t cart_next(N64 *n, uint32_t a, bool start)
{
    uint16_t half = (uint16_t)a;
    if (!save_on_bus(n, a)) return cart_half(n, a);
    if (start) save_address(n, a);
    return save_read(n, &half) ? half : (uint16_t)a;
}

static uint32_t cart_word(N64 *n, uint32_t a)
{
    uint32_t high = cart_next(n, a, true);
    return high << 16 | cart_next(n, a + 2, false);
}

static uint32_t cart_page(const N64 *n) { return (1u << ((n->pi_bsd[6] & 15) + 2)) - 1; }  /* domain 2, where the save chips are */

/* Cartridge to RDRAM, in blocks as the PI moves them (ares's model: the
 * first block of a short transfer is copied byte for byte, the rest in
 * halves; each block ends on an 8-byte boundary of RDRAM). */
static void pi_to_rdram(N64 *n)
{
    uint8_t block[128];
    int32_t length = (int32_t)(n->pi_wr_len & 0xffffff) + 1, max = 128;
    uint32_t dram = n->pi_dram, cart = n->pi_cart;
    bool first = true;
    while (length > 0) {
        int32_t misalign = (int32_t)(dram & 7), to_row = 0x800 - (int32_t)(dram & 0x7ff);
        int32_t size = max - misalign < to_row ? max - misalign : to_row;
        if (length < size) size = length;
        for (int32_t i = 0; i < size; i += 2) {
            uint16_t h = cart_next(n, cart, cart == n->pi_cart || !(cart & cart_page(n)));
            block[i] = (uint8_t)(h >> 8);
            block[i + 1] = (uint8_t)h;
            cart += 2;
            length -= 2;
        }
        int32_t count = size - misalign;
        if (count > 0) rdram_written(n, dram & (N64_RDRAM - 1), (uint32_t)count + 1);  /* halves: one byte more */
        if (first && size < 127 - misalign) {
            for (int32_t i = 0; i < count; ++i) n->rdram[dram++ & (N64_RDRAM - 1)] = block[i];
        } else {
            for (int32_t i = 0; i < count; i += 2) {
                n->rdram[dram++ & (N64_RDRAM - 1)] = block[i];
                n->rdram[dram++ & (N64_RDRAM - 1)] = block[i + 1];
            }
        }
        dram = (dram + 7) & ~7u;
        n->pi_wr_len = size <= 8 ? (uint32_t)(127 - misalign) : 127;
        first = false;
        max = to_row < 8 ? 128 - misalign : 128;
    }
    n->pi_dram = dram & 0xfffffe;
    n->pi_cart = cart;
}

/* How long that takes, in CPU cycles (ares's rule): each page's address, each
 * half as the domain's registers say, and each 128-byte block on its way to or from RDRAM. */
uint64_t n64_pi_time(const N64 *n, uint32_t cart, uint32_t bytes)
{
    const uint32_t top = cart >> 24;
    const uint32_t *bsd = n->pi_bsd + (top == 5 || (top >= 8 && top < 16) ? 4 : 0);  /* latency, pulse, page, release */
    const uint32_t page = 1u << ((bsd[2] & 15) + 2), last = cart + bytes - 2;
    const uint64_t pages = last / page - cart / page + 1;
    uint32_t blocks = 0, rest = 0;                               /* rest: bytes outside whole pages */
    if (pages == 1) {
        if (bytes == 128) blocks = 1;
        else rest = bytes;
    } else {
        if (cart % page) rest += page - cart % page;
        else ++blocks;
        if ((last + 2) % page) rest += last % page + 2;
        else ++blocks;
        blocks += (uint32_t)((pages - 2) * page / 128);
    }
    return ((bsd[0] + 15) * pages + (uint64_t)(bsd[1] + bsd[3] + 2) * (bytes / 2) + blocks * 28 + rest) * 3 / 2;
}

static void pi_dma(N64 *n, bool to_rdram, uint32_t length)
{
    uint32_t bytes = (length | 1) + 1;
    n->pi_done = now(n) + n64_pi_time(n, n->pi_cart, bytes);
    if (to_rdram) {
        pi_to_rdram(n);
    } else {
        for (uint32_t i = 0; i < bytes && save_on_bus(n, n->pi_cart + i); i += 2) {
            uint32_t a = (n->pi_dram + i) & 0xfffffe;
            if (!i || !((n->pi_cart + i) & cart_page(n))) save_address(n, n->pi_cart + i);
            save_write(n, a < N64_RDRAM ? (uint16_t)get_be(n->rdram + a, 2) : 0);
        }
        n->pi_dram = (n->pi_dram + bytes) & 0xfffffe;
        n->pi_cart += bytes;
    }
    n->pi_status |= 1;                                           /* DMA busy */
}

static uint32_t pi_read(N64 *n, unsigned r)
{
    switch (r) {
    case 0: return n->pi_dram;
    case 1: return n->pi_cart;
    case 2: return n->pi_rd_len;
    case 3: return n->pi_wr_len;
    case 4: return n->pi_status | (n->pi_write_done > now(n) ? 2 : 0);  /* I/O busy: a CPU write in flight */
    case 13: case 14: return n->pi_latch;
    default: return r >= 5 && r <= 12 ? n->pi_bsd[r - 5] : 0;
    }
}

static void pi_write(N64 *n, unsigned r, uint32_t v)
{
    if (r != 4 && (n->pi_status & 3)) {                          /* busy: only the status may change */
        n->pi_status |= 4;
        return;
    }
    switch (r) {
    case 0: n->pi_dram = v & 0xfffffe; break;
    case 1: n->pi_cart = v & 0xfffffffe; break;
    case 2: n->pi_rd_len = v & 0xffffff; pi_dma(n, false, n->pi_rd_len); break;
    case 3: n->pi_wr_len = v & 0xffffff; pi_dma(n, true, n->pi_wr_len); break;
    case 4:
        if (v & 1) {                                             /* reset */
            n->pi_status &= ~5u;
            n->pi_done = NEVER;
        }
        if (v & 2) {                                             /* clear the interrupt */
            n->pi_status &= ~8u;
            mi_lower(n, MI_PI);
        }
        break;
    default:
        if (r >= 5 && r <= 12) n->pi_bsd[r - 5] = v & (r == 7 ? 15 : r == 8 ? 3 : 0xff);
        break;
    }
}

/* -- the SI and the PIF ------------------------------------------------ */

static void si_done(N64 *n)
{
    n->si_done = NEVER;
    if (n->si_to_rdram) {
        pif_read(n);
        rdram_written(n, n->si_dram & (N64_RDRAM - 1), 64);
        for (unsigned i = 0; i < 64; ++i) n->rdram[(n->si_dram + i) & (N64_RDRAM - 1)] = n->pif_ram[i];
    } else {
        for (unsigned i = 0; i < 64; ++i) n->pif_ram[i] = n->rdram[(n->si_dram + i) & (N64_RDRAM - 1)];
        pif_written(n);
    }
    n->si_status = 1u << 12;                                     /* not busy; the interrupt */
    mi_raise(n, MI_SI);
}

static uint32_t si_read(N64 *n, unsigned r)
{
    if (r == 0) return n->si_dram;
    if (r == 6) return n->si_status;
    return 0;
}

static void si_write(N64 *n, unsigned r, uint32_t v)
{
    switch (r) {
    case 0: n->si_dram = v & 0xfffff8; break;
    case 1: case 4:                                              /* PIF to RDRAM (64 bytes); RDRAM to PIF */
        n->si_to_rdram = r == 1;
        n->si_status |= 1;
        n->si_done = now(n) + (r == 1 ? 13600 : 4065) * 3 / 2;   /* ares's estimate for a pad, in CPU cycles */
        break;
    case 6:
        n->si_status &= ~(1u << 12);
        mi_lower(n, MI_SI);
        break;
    }
}

/* -- the SP's registers and DMA --------------------------------------- */

static void sp_dma_start(N64 *n)
{
    if (n->sp_now.direction != SP_IDLE || n->sp_queued.direction == SP_IDLE) return;
    n->sp_now = n->sp_queued;
    n->sp_queued.direction = SP_IDLE;
    n->sp_done = now(n) + ((n->sp_now.length + 8) / 8 * 3 + 1) / 2;  /* 8 bytes an RCP cycle */
}

/* A row has arrived: copy it, then the next row or the queued DMA. */
static void sp_dma_row(N64 *n)
{
    sp_dma *d = &n->sp_now;
    if (d->direction == SP_SAVE) rdram_written(n, d->dram, d->length + 8);
    else if (n->hle) hle_fetch(n, d->dram, d->dram + d->length + 8);
    if (d->direction == SP_LOAD && (d->mem & 0x1000)) rsp_code_changed(n);
    for (uint32_t i = 0; i < d->length + 8; ++i) {
        uint8_t *sp = &n->sp_mem[(d->mem & 0x1000) | ((d->mem + i) & 0xfff)];
        uint32_t a = (d->dram + i) & 0xffffff;                   /* past RDRAM: reads 0, writes nothing */
        if (d->direction == SP_LOAD) *sp = a < N64_RDRAM ? n->rdram[a] : 0;
        else if (a < N64_RDRAM) n->rdram[a] = *sp;
    }
    d->mem = (d->mem & 0x1000) | ((d->mem + d->length + 8) & 0xfff);
    d->dram = (d->dram + d->length + 8) & 0xffffff;
    n->sp_done = NEVER;
    if (d->count) {
        --d->count;
        d->dram = (d->dram + d->skip) & 0xffffff;
        n->sp_done = now(n) + ((d->length + 8) / 8 * 3 + 1) / 2;
    } else {
        d->direction = SP_IDLE;
        d->length = 0xff8;
        sp_dma_start(n);
    }
}

static uint32_t sp_read(N64 *n, unsigned r)
{
    uint32_t busy = n->sp_now.direction != SP_IDLE, full = n->sp_queued.direction != SP_IDLE;
    switch (r) {
    case 0: return n->sp_now.mem;
    case 1: return n->sp_now.dram;
    case 2: case 3: return n->sp_now.length | n->sp_now.count << 12 | n->sp_now.skip << 20;
    case 4: return n->sp_status | busy << 2 | full << 3;
    case 5: return full;
    case 6: return busy;
    default: {
        uint32_t v = n->sp_semaphore;
        n->sp_semaphore = 1;
        return v;
    }
    }
}

static void sp_write(N64 *n, unsigned r, uint32_t v)
{
    switch (r) {
    case 0: n->sp_queued.mem = v & 0x1ff8; break;
    case 1: n->sp_queued.dram = v & 0xfffff8; break;
    case 2: case 3:
        n->sp_queued.length = v & 0xff8;
        n->sp_queued.count = v >> 12 & 0xff;
        n->sp_queued.skip = v >> 20 & 0xff8;
        n->sp_queued.direction = r == 2 ? SP_LOAD : SP_SAVE;
        sp_dma_start(n);
        break;
    case 4: {
        /* each pair of bits clears or sets one; both at once change nothing */
        uint32_t s = n->sp_status;
#define SP_PAIR(clear, set, bit) do { if ((v & (clear)) && !(v & (set))) s &= ~(bit); \
                                      if ((v & (set)) && !(v & (clear))) s |= (bit); } while (0)
        SP_PAIR(1u, 2u, 1u);                                     /* halt */
        if (v & 4) s &= ~2u;                                     /* broke */
        if ((v & 8) && !(v & 16)) mi_lower(n, MI_SP);
        if ((v & 16) && !(v & 8)) mi_raise(n, MI_SP);
        SP_PAIR(32u, 64u, 32u);                                  /* single step */
        SP_PAIR(128u, 256u, 64u);                                /* interrupt on break */
        for (unsigned i = 0; i < 8; ++i) SP_PAIR(1u << (9 + 2 * i), 1u << (10 + 2 * i), 1u << (7 + i));  /* the signals */
#undef SP_PAIR
        const bool starts = (n->sp_status & 1) && !(s & 1);
        if (starts) {
            n->rsp.clock = now(n) * 2;
            n->rsp.at = 0;                                       /* its pipeline has emptied */
        }
        n->sp_status = s;
        if (n->hle_due != NEVER) n->hle_due = s & 1 ? NEVER : s & 0x80 ? now(n) : n->hle_due;  /* asked to yield (signal 0): done already */
        else if (starts && n->hle) hle_start(n);
        break;
    }
    case 7: n->sp_semaphore = 0; break;
    }
}

void n64_rsp_break(N64 *n)
{
    n->sp_status |= 3;                                           /* halted, broke */
    if (n->sp_status & 64) mi_raise(n, MI_SP);
}

void n64_rdp_sync(N64 *n)
{
    if (n->dp_done != NEVER) mi_raise(n, MI_DP);                 /* a second list before the first's interrupt */
    n->dp_done = (n->rdp.busy + 1) / 2;
}

/* -- the physical memory map ------------------------------------------- */

/* The RCP, the PIF and the cartridge bus are 32 bits wide. A narrow read
 * takes its lane of the word; a narrow write sends the whole register
 * shifted into its lane, and a 64-bit write only its high word (ares;
 * n64-systemtest's spmem, pifram and cart-writing tests). */
static uint32_t lane_write(uint32_t a, uint64_t v, unsigned size)
{
    return size == 8 ? (uint32_t)(v >> 32) : (uint32_t)(v << (8 * (4 - size - (a & 3))));
}

static uint64_t lane_read(uint32_t a, uint32_t word, unsigned size)
{
    return size >= 4 ? word : (word >> (8 * (4 - size - (a & 3)))) & ((1u << (8 * size)) - 1);
}

static uint32_t reg_read(N64 *n, uint32_t a)
{
    unsigned r = (a & 0xfffff) >> 2;
    switch (a >> 20) {
    case 0x03f: {                                                /* RDRAM's registers */
        unsigned i = (a & 0x3ff) >> 2;
        return i < 10 ? n->rdram_regs[i] : 0;
    }
    case 0x040: return a < 0x04040000 ? (uint32_t)get_be(n->sp_mem + (a & 0x1ffc), 4)
                     : a < 0x04080000 ? sp_read(n, r & 7)
                     : (a & 0xf) == 0 ? n->rsp.pc : 0;
    case 0x041: return dpc_read(n, r & 7);
    case 0x042: return n->dps[r & 3];
    case 0x043:
        switch (r & 3) {
        case 0: return n->mi_mode;
        case 1: return 0x02020102;                               /* MI_VERSION */
        case 2: return n->mi_intr;
        default: return n->mi_mask;
        }
    case 0x044: return vi_read(n, r & 15);
    case 0x045: return ai_read(n, r & 7);
    case 0x046: return pi_read(n, r & 15);
    case 0x047:
        /* IPL3's first question: is RDRAM set up? On a console it is not, and finding its chips' currents
         * takes 95 to 105 ms by ares's model of them. Games count on it: BattleTanx sets a timer before
         * libultra's timers are ready, which is harmless only when half a second has passed.
         * shortcut: the time alone, until something needs the chips' registers */
        if ((r & 7) == 3 && now(n) < 1000) vr4300_advance(&n->cpu, 9100000);
        return n->ri[r & 7];
    case 0x048: return si_read(n, r & 7);
    default: return 0;
    }
}

static void reg_write(N64 *n, uint32_t a, uint32_t v)
{
    unsigned r = (a & 0xfffff) >> 2;
    switch (a >> 20) {
    case 0x03f: {
        unsigned i = (a & 0x3ff) >> 2;
        if (i < 10) n->rdram_regs[i] = v;
        break;
    }
    case 0x040:
        if (a < 0x04040000) {
            put_be(n->sp_mem + (a & 0x1ffc), v, 4);
            rsp_code_changed(n);
        } else if (a < 0x04080000) sp_write(n, r & 7, v);
        else if ((a & 0xf) == 0) rsp_set_pc(&n->rsp, v);
        break;
    case 0x041: dpc_write(n, r & 7, v); break;
    case 0x042: n->dps[r & 3] = v; break;                        /* its self-test: only the registers */
    case 0x043:
        if ((r & 3) == 0) {
            n->mi_mode = (n->mi_mode & ~0x7fu) | (v & 0x7f);
            if (v & 0x80) n->mi_mode &= ~0x80u;
            if (v & 0x100) n->mi_mode |= 0x80;
            if (v & 0x200) n->mi_mode &= ~0x100u;
            if (v & 0x400) n->mi_mode |= 0x100;
            if (v & 0x800) mi_lower(n, MI_DP);
            if (v & 0x1000) n->mi_mode &= ~0x200u;
            if (v & 0x2000) n->mi_mode |= 0x200;
        } else if ((r & 3) == 3) {
            for (unsigned i = 0; i < 6; ++i) {
                if (v & (1u << (2 * i))) n->mi_mask &= ~(1u << i);
                if (v & (2u << (2 * i))) n->mi_mask |= 1u << i;
            }
            mi_update(n);
        }
        break;
    case 0x044: vi_write(n, r & 15, v); break;
    case 0x045: ai_write(n, r & 7, v); break;
    case 0x046: pi_write(n, r & 15, v); break;
    case 0x047: n->ri[r & 7] = v; break;
    case 0x048: si_write(n, r & 7, v); break;
    }
}

/* The RSP's COP0: the SP's registers, then the RDP's. */
uint32_t n64_rsp_cop0_read(N64 *n, unsigned r) { return reg_read(n, (r < 8 ? 0x04040000 : 0x04100000) + (r & 7) * 4); }
void n64_rsp_cop0_write(N64 *n, unsigned r, uint32_t v) { reg_write(n, (r < 8 ? 0x04040000 : 0x04100000) + (r & 7) * 4, v); }

static void isviewer_write(N64 *n, uint32_t a, uint64_t v, unsigned size)
{
    put_be(n->isv + (a & 0xffff), v, size);
    if ((a & 0xffff) != 0x14) return;                            /* its length register: print the buffer */
    uint32_t length = (uint32_t)v;
    if (length > sizeof n->isv - 0x20) length = sizeof n->isv - 0x20;
    if (n->text_length + length + 1 > n->text_cap) {
        size_t cap = (n->text_cap + length + 1) * 2;
        char *p = realloc(n->text, cap);
        if (!p) return;
        n->text = p;
        n->text_cap = cap;
    }
    memcpy(n->text + n->text_length, n->isv + 0x20, length);
    n->text_length += length;
    n->text[n->text_length] = 0;
}

/* The RSP runs up to the CPU's time, on its own clock: the SP's DMA and the
 * RDP's end happen in between when they are due. */
static void rcp_events(N64 *n)
{
    if (n->sp_done != NEVER && n->sp_done <= now(n)) sp_dma_row(n);
    if (n->hle_due != NEVER && n->hle_due <= now(n)) {
        n->hle_due = NEVER;
        n->sp_status |= 0x200;                                   /* signal 2: libultra's "task done" */
        n64_rsp_break(n);
    }
    if (n->dp_done != NEVER && n->dp_done <= now(n)) {
        n->dp_done = NEVER;
        n->rdp.status &= ~(uint32_t)DPC_BUSY;
        mi_raise(n, MI_DP);
    }
}

static void rsp_catch_up(N64 *n)
{
    uint64_t end = n->cpu.cycles * 2;
    if (n->hle_due != NEVER) return;                             /* it waits for rcp_events */
    n->rsp_running = true;
    while (!(n->sp_status & 1) && n->rsp.clock < end) {
        uint64_t to = end;
        if (n->sp_done != NEVER && n->sp_done * 2 < to) to = n->sp_done * 2;
        if (n->dp_done != NEVER && n->dp_done * 2 < to) to = n->dp_done * 2;
        if (to > n->rsp.clock) rsp_run(n, to);
        rcp_events(n);
    }
    n->rsp_running = false;
}

static uint64_t bus_read(void *context, uint32_t a, unsigned size)
{
    N64 *n = context;
    if (a < N64_RDRAM) {
        if (n->cpu.written[a >> 12] & VR4300_AWAY) hle_fetch(n, a & ~15u, (a | 15) + 1);  /* for the CPU's cache: a line */
        return get_be(n->rdram + a, size);
    }
    if (a < 0x04900000) {
        if (a < 0x03f00000) return 0;
        vr4300_advance(&n->cpu, 20);                             /* ares's */
        rsp_catch_up(n);
        n->cpu.until = 0;                                        /* an access may move the next event */
        uint32_t v = reg_read(n, a & ~3u);
        return size == 8 ? (uint64_t)v << 32 | reg_read(n, (a & ~3u) + 4) : lane_read(a, v, size);
    }
    if (a >= 0x13ff0000 && a < 0x14000000) return get_be(n->isv + (a & 0xffff), size);
    if (a >= 0x1fc007c0 && a < 0x1fc00800) {                     /* PIF RAM */
        pif_read(n);
        return lane_read(a, (uint32_t)get_be(n->pif_ram + (a & 0x3c), 4), size);
    }
    if (a >= 0x05000000 && a < 0x1fc00000) {                     /* the cartridge, through the PI */
        uint32_t word;
        if (n->pi_write_done > now(n)) {                         /* a write in flight: it finishes, the latch answers */
            vr4300_advance(&n->cpu, (unsigned)(n->pi_write_done - now(n)));
            n->pi_write_done = NEVER;
            word = n->pi_latch;
        } else {
            vr4300_advance(&n->cpu, 250);                        /* ares's */
            word = cart_word(n, a & ~1u);                        /* 32 bits from the address */
            n->pi_latch = word;
        }
        if (size == 8) return (uint64_t)word << 32 | cart_word(n, (a & ~1u) + 4);
        return lane_read(a, word, size);
    }
    return 0;
}

static void bus_write(void *context, uint32_t a, uint64_t v, unsigned size)
{
    N64 *n = context;
    if (a < N64_RDRAM) {
        if (n->cpu.written[a >> 12] & VR4300_AWAY) hle_fetch(n, a, a + size);
        put_be(n->rdram + a, v, size);
        vr4300_ram_written(&n->cpu, a, size);
    } else if (a >= 0x03f00000 && a < 0x04900000) {
        rsp_catch_up(n);
        n->cpu.until = 0;
        reg_write(n, a & ~3u, lane_write(a, v, size));
    } else if (a >= 0x13ff0000 && a < 0x14000000) {
        isviewer_write(n, a, v, size);
    } else if (a >= 0x1fc007c0 && a < 0x1fc00800) {
        put_be(n->pif_ram + (a & 0x3c), lane_write(a, v, size), 4);
        pif_written(n);
    } else if (a >= 0x05000000 && a < 0x1fc00000) {              /* the cartridge: the latch keeps it */
        if (n->pi_write_done > now(n)) return;
        n->pi_latch = lane_write(a, v, size);
        if (save_on_bus(n, a)) {
            save_address(n, a);
            save_write(n, (uint16_t)(n->pi_latch >> 16));
            save_write(n, (uint16_t)n->pi_latch);
        }
        n->pi_write_done = now(n) + 200;                         /* ares: 400 of its doubled clock */
    }
}

/* -- power-on and the run loop ----------------------------------------- */

/* The console as IPL2 leaves it for the game's IPL3: the cartridge's first
 * 4 KB in DMEM, the CIC's seed and the TV type in s6 and s4, RDRAM's
 * interface set up (RI_SELECT nonzero, so IPL3 keeps it), as Mupen64Plus's
 * boot without the PIF ROM does. */
static void boot(N64 *n)
{
    static const uint8_t seed[] = {0x3f, 0x3f, 0x78, 0x91, 0x85, 0x3f, 0x3f};
    vr4300_reset(&n->cpu, (vr4300_bus){bus_read, bus_write, n, n->rdram});
    memcpy(n->sp_mem, n->rom, 0x1000);
    /* IPL2 ran from IMEM, and its first words are still there. The 6105's IPL3
     * reads them; with others there Ocarina of Time's RSP boot code writes over
     * RAM now and then, a copy protection. */
    static const uint32_t ipl2[8] = {0x3c0dbfc0, 0x8da807fc, 0x25ad07c0, 0x31080080, 0x5500fffc, 0x3c0dbfc0, 0x8da80024, 0x3c0bb000};
    for (unsigned i = 0; i < 8; ++i) put_be(n->sp_mem + 0x1000 + i * 4, ipl2[i], 4);
    n->cpu.r[19] = 0;                                            /* s3: a cartridge */
    n->cpu.r[20] = n->pal ? 0 : 1;                               /* s4: the TV type */
    n->cpu.r[21] = 0;                                            /* s5: a cold boot */
    n->cpu.r[22] = seed[n->cic];                                 /* s6 */
    n->cpu.r[23] = 0;                                            /* s7: the console's version */
    n->cpu.r[11] = 0xffffffffa4000040ull;
    n->cpu.r[29] = 0xffffffffa4001ff0ull;
    n->cpu.r[31] = 0xffffffffa4001550ull;
    n->cpu.pc = 0xffffffffa4000040ull;
    n->cpu.next = n->cpu.pc + 4;
    n->pi_bsd[0] = n->rom[3];                                    /* how fast the cartridge is, from its header */
    n->pi_bsd[1] = n->rom[2];
    n->pi_bsd[2] = n->rom[1] & 15;
    n->pi_bsd[3] = n->rom[1] >> 4 & 3;
    n->ri[0] = 0x0e;                                             /* RI_MODE, RI_CONFIG, RI_SELECT, RI_REFRESH */
    n->ri[1] = 0x40;
    n->ri[3] = 0x14;
    n->ri[4] = 0x00063634;
    n->rdram_regs[0] = 0xb4190010;                               /* the device type and the delays IPL3 would set */
    n->rdram_regs[2] = 0x2b3b1a0b;
    /* the RAM's size, which IPL3 leaves for the game when it sets RDRAM up itself */
    put_be(n->rdram + (n->cic == CIC_6105 ? 0x3f0 : 0x318), N64_RDRAM, 4);
    n->sp_status = 1;                                            /* the RSP halted */
    rsp_code_changed(n);
    rsp_init();
    rsp_set_pc(&n->rsp, 0);
    rdp_init();
    save_power(n);
    n->vi_next = 1;
}

void n64_reset(N64 *n)
{
    static _Thread_local uint32_t written[VR4300_PAGES];
    vr4300_code *code = n->cpu.code;
    if (n->hle) hle_fetch(n, 0, N64_RDRAM);
    memcpy(written, n->cpu.written, sizeof written);
    memset(n, 0, offsetof(N64, rom));
    memset(n->rdram, 0, N64_RDRAM);
    memset(n->hidden, 3, N64_RDRAM / 2);
    n->sound_length = 0;
    n->ai_taken = 0;
    memset(n->ai_past, 0, sizeof n->ai_past);
    n->hle_due = NEVER;
    boot(n);
    n->cpu.code = code;                                          /* its code is checked again: every page was just written */
    for (unsigned i = 0; i < VR4300_PAGES; ++i) n->cpu.written[i] = written[i] + 2;
}

/* The header's region letter (ares and the others do the same); homebrew and betas have none: NTSC. */
bool n64_pal_region(uint8_t letter) { return letter && strchr("DFIPSUXYL", letter); }

int n64_load(N64 *n, const uint8_t *rom, size_t size, char *err, size_t errlen)
{
    memset(n, 0, sizeof *n);
    if (size < 0x1000 || size > (64u << 20)) {
        snprintf(err, errlen, "not a Nintendo 64 ROM: %zu bytes", size);
        return -1;
    }
    n->rom = malloc(size);
    n->rdram = calloc(1, N64_RDRAM);
    n->hidden = malloc(N64_RDRAM / 2);
    n->picture = calloc(640 * 288, sizeof *n->picture);
    if (!n->rom || !n->rdram || !n->hidden || !n->picture) {
        n64_free(n);
        snprintf(err, errlen, "out of memory");
        return -1;
    }
    memset(n->hidden, 3, N64_RDRAM / 2);
    memcpy(n->rom, rom, size);
    n->rom_size = (uint32_t)size;
    if (!n64_byteswap(n->rom, size)) {
        n64_free(n);
        snprintf(err, errlen, "not a Nintendo 64 ROM: its first word is no known byte order");
        return -1;
    }
    n->rom_hash = zip_crc32(n->rom, size);
    n->cic = n64_cic(n->rom);
    if (n->cic == CIC_UNKNOWN) {
        n64_free(n);
        snprintf(err, errlen, "unknown boot chip (CIC): the ROM's boot code is not one of the known six");
        return -1;
    }
    n->pal = n64_pal_region(n->rom[0x3e]) || n->cic == CIC_7102;
    save_detect(n);
    boot(n);
    if (!n64_use_code(n, true, false)) {
        n64_free(n);
        snprintf(err, errlen, "out of memory");
        return -1;
    }
    return 0;
}

bool n64_use_code(N64 *n, bool on, bool record)
{
    vr4300_code_free(n->cpu.code);
    n->cpu.code = NULL;
    const vr4300_program *program = on ? n64_recomp_program : NULL;
    if (program || record) n->cpu.code = vr4300_code_new(program, record);
    memset(&n->rsp_code, 0, sizeof n->rsp_code);
    n->rsp_code.program = on ? n64_recomp_rsp : NULL;
    n->rsp_code.record = n->cpu.code ? n->cpu.code->record : NULL;
    rsp_code_changed(n);
    return n->cpu.code || !(program || record);
}

void n64_free(N64 *n)
{
    hle_open(n, NULL, false);
    vr4300_code_free(n->cpu.code);
    free(n->rom);
    free(n->rdram);
    free(n->hidden);
    free(n->picture);
    n64_scale(n, 0);
    free(n->text);
    free(n->sound);
    memset(n, 0, sizeof *n);
}

static uint64_t next_event(const N64 *n)
{
    uint64_t t = UINT64_MAX;
    const uint64_t e[] = {n->pi_done, n->si_done, n->vi_next, n->ai_next, n->sp_done, n->dp_done, n->hle_due};
    for (unsigned i = 0; i < 7; ++i) if (e[i] != NEVER && e[i] < t) t = e[i];
    return t;
}

static void events(N64 *n)
{
    if (n->pi_done != NEVER && n->pi_done <= now(n)) {
        n->pi_done = NEVER;
        n->pi_status = (n->pi_status & ~1u) | 8;
        mi_raise(n, MI_PI);
    }
    if (n->si_done != NEVER && n->si_done <= now(n)) si_done(n);
    rcp_events(n);
    if (n->ai_next != NEVER && n->ai_next <= now(n)) ai_done(n);
    if (n->vi_next != NEVER && n->vi_next <= now(n)) vi_line(n);
}

void n64_run_frame(N64 *n)
{
    const uint64_t late = n->cpu.cycles + N64_CLOCK / 25;        /* two fields: a VI whose picture starts past its last line has none */
    n->frame_done = false;
    while (!n->frame_done && n->cpu.cycles < late) {
        uint64_t until = next_event(n);
        if (until > late) until = late;
        if (!(n->sp_status & 1) && n->hle_due == NEVER && until > now(n) + RSP_SLICE) until = now(n) + RSP_SLICE;
        n->cpu.until = until;
        vr4300_run(&n->cpu);
        rsp_catch_up(n);
        events(n);
    }
    rdp_flush(n);
    sound_run(n);
}
