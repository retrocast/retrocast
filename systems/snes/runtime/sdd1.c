/* The S-DD1 adapted from ares:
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
#include "snes.h"

#include <string.h>

/* $C0-$FF: four megabytes, each anywhere in the ROM */
static uint8_t rom_read(const snes_machine *s, uint32_t address)
{
    size_t at = (size_t)(s->sdd1.bank[address >> 20 & 3] & 15) << 20 | (address & 0xfffff);
    return s->rom[snes_mirror(at, s->rom_size)];
}

/* ---- decompression: context-modelled bits, in Golomb codes of eight lengths ---- */

static uint8_t code_word(snes_machine *s, unsigned length)
{
    snes_sdd1 *d = &s->sdd1;
    unsigned word = (unsigned)rom_read(s, d->offset) << d->bit & 255, bit = d->bit + 1u;
    if (word & 0x80) {
        word |= rom_read(s, d->offset + 1) >> (9 - bit);
        bit += length;
    }
    if (bit & 8) ++d->offset;
    d->bit = bit & 7;
    return (uint8_t)word;
}

/* A bit of a run of 2^length zeros, or of fewer and a one. */
static unsigned run_bit(snes_machine *s, unsigned length, bool *ended)
{
    snes_sdd1 *d = &s->sdd1;
    if (!d->zeros[length] && !d->one[length]) {
        unsigned word = code_word(s, length);
        if (word & 0x80) {
            /* the number of zeros: the word's next bits, reversed and inverted */
            unsigned zeros = 0;
            for (unsigned i = 0; i < length; ++i) zeros |= (~word >> (6 - i) & 1) << i;
            d->zeros[length] = (uint8_t)zeros;
            d->one[length] = 1;
        } else
            d->zeros[length] = (uint8_t)(1u << length);
    }
    unsigned bit = !d->zeros[length];
    if (bit) d->one[length] = 0;
    else --d->zeros[length];
    *ended = !d->zeros[length] && !d->one[length];
    return bit;
}

static unsigned context_bit(snes_machine *s, unsigned context)
{
    static const struct { uint8_t length, after_run, after_one; } states[33] = {
        {0, 25, 25}, {0,  2,  1}, {0,  3,  1}, {0,  4,  2}, {0,  5,  3}, {1,  6,  4}, {1,  7,  5},
        {1,  8,  6}, {1,  9,  7}, {2, 10,  8}, {2, 11,  9}, {2, 12, 10}, {2, 13, 11}, {3, 14, 12},
        {3, 15, 13}, {3, 16, 14}, {3, 17, 15}, {4, 18, 16}, {4, 19, 17}, {5, 20, 18}, {5, 21, 19},
        {6, 22, 20}, {6, 23, 21}, {7, 24, 22}, {7, 24, 23}, {0, 26,  1}, {1, 27,  2}, {2, 28,  4},
        {3, 29,  8}, {4, 30, 12}, {5, 31, 16}, {6, 32, 18}, {7, 24, 22},
    };
    snes_sdd1 *d = &s->sdd1;
    unsigned status = d->status[context], likely = d->likely[context];
    bool ended;
    unsigned bit = run_bit(s, states[status].length, &ended);
    if (ended) {
        if (bit && status < 2) d->likely[context] ^= 1;
        d->status[context] = bit ? states[status].after_one : states[status].after_run;
    }
    return bit ^ likely;
}

static unsigned plane_bit(snes_machine *s)
{
    snes_sdd1 *d = &s->sdd1;
    if (d->planes == 3) d->plane = d->count & 7;
    else {
        d->plane ^= 1;
        if (!(d->count & 127)) {
            if (d->planes == 1) d->plane = (d->plane + 2) & 7;
            if (d->planes == 2) d->plane ^= 2;
        }
    }
    unsigned last = d->previous[d->plane], context = (d->plane & 1u) << 4;
    switch (d->context_kind) {
    case 0: context |= (last & 0x1c0) >> 5 | (last & 1); break;
    case 1: context |= (last & 0x180) >> 5 | (last & 1); break;
    case 2: context |= (last & 0x0c0) >> 5 | (last & 1); break;
    case 3: context |= (last & 0x180) >> 5 | (last & 3); break;
    }
    unsigned bit = context_bit(s, context);
    d->previous[d->plane] = (uint16_t)(last << 1 | bit);
    ++d->count;
    return bit;
}

static void start(snes_machine *s, uint32_t address)
{
    static const uint8_t first_plane[4] = {1, 7, 3, 0};
    snes_sdd1 *d = &s->sdd1;
    unsigned kind = rom_read(s, address);
    d->started = true;
    d->offset = address;
    d->bit = 4;                     /* the first four bits tell the kind */
    d->planes = kind >> 6 & 3;
    d->context_kind = kind >> 4 & 3;
    d->plane = first_plane[d->planes];
    d->count = 0;
    d->second_ready = false;
    memset(d->zeros, 0, sizeof d->zeros);
    memset(d->one, 0, sizeof d->one);
    memset(d->status, 0, sizeof d->status);
    memset(d->likely, 0, sizeof d->likely);
    memset(d->previous, 0, sizeof d->previous);
}

static uint8_t decompressed(snes_machine *s)
{
    snes_sdd1 *d = &s->sdd1;
    unsigned byte = 0, second = 0;
    if (d->planes == 3) {
        for (unsigned i = 0; i < 8; ++i) byte |= plane_bit(s) << i;
        return (uint8_t)byte;
    }
    d->second_ready = !d->second_ready;
    if (!d->second_ready) return d->second;
    for (unsigned i = 0; i < 8; ++i) {
        byte = byte << 1 | plane_bit(s);
        second = second << 1 | plane_bit(s);
    }
    d->second = (uint8_t)second;
    return (uint8_t)byte;
}

/* ---- the S-CPU's side ---- */

static bool is_register(unsigned address) { return address >= 0x4800 && address < 0x4810; }

/* The cartridge's RAM, or NULL */
static uint8_t *save_ram(snes_machine *s, unsigned bank, unsigned address)
{
    if (!s->sram_size) return NULL;
    if (!(bank & 0x40) && address >= 0x6000 && address < 0x8000)
        return &s->sram[((bank & 0x3f) << 13 | (address & 0x1fff)) & (s->sram_size - 1)];
    if ((bank & 0xfc) == 0x70)
        return &s->sram[((bank & 3) << 15 | (address & 0x7fff)) & (s->sram_size - 1)];
    return NULL;
}

void snes_sdd1_power(snes_machine *s)
{
    snes_sdd1 *d = &s->sdd1;
    memset(d, 0, sizeof *d);
    for (unsigned i = 0; i < 4; ++i) d->bank[i] = (uint8_t)i;
}

/* The chip watches the writes to the DMA registers: $4300-$437F. */
void snes_sdd1_dma_write(snes_machine *s, unsigned address, uint8_t data)
{
    snes_sdd1 *d = &s->sdd1;
    unsigned channel = address >> 4 & 7, n = address & 15;
    if (n >= 2 && n <= 4) {
        unsigned shift = (n - 2) * 8;
        d->dma_address[channel] = (d->dma_address[channel] & ~((uint32_t)255 << shift)) | (uint32_t)data << shift;
    }
    if (n == 5) d->dma_size[channel] = (uint16_t)((d->dma_size[channel] & 0xff00) | data);
    if (n == 6) d->dma_size[channel] = (uint16_t)((d->dma_size[channel] & 255) | data << 8);
}

uint8_t snes_sdd1_cpu_read(snes_machine *s, unsigned bank, unsigned address)
{
    snes_sdd1 *d = &s->sdd1;
    if (!(bank & 0x40) && is_register(address)) {
        unsigned n = address & 15;
        if (n < 2) return n ? d->enabled : d->allowed;
        if (n >= 4 && n < 8) return d->bank[n - 4];
        return s->rom[address];
    }
    if (!(bank & 0x40) && address >= 0x8000) {
        if ((bank & 0x20) && (d->bank[bank & 0x80 ? 3 : 1] & 0x80)) bank &= ~0x20u;
        return s->rom[snes_mirror((bank & 0x3f) << 15 | (address & 0x7fff), s->rom_size)];
    }
    if (bank < 0xc0) {
        const uint8_t *ram = save_ram(s, bank, address);
        return ram ? *ram : s->mdr;
    }
    uint32_t full = (uint32_t)bank << 16 | address;
    unsigned channels = d->allowed & d->enabled;
    for (unsigned i = 0; i < 8 && channels >> i; ++i) {
        if (!(channels >> i & 1) || full != d->dma_address[i]) continue;
        /* a fixed DMA reads the same address again and again, and gets the decompressed bytes */
        if (!d->started) start(s, full);
        uint8_t data = decompressed(s);
        if (!--d->dma_size[i]) {
            d->started = false;
            d->enabled &= (uint8_t)~(1u << i);
        }
        return data;
    }
    return rom_read(s, full);
}

void snes_sdd1_cpu_write(snes_machine *s, unsigned bank, unsigned address, uint8_t data)
{
    snes_sdd1 *d = &s->sdd1;
    if (!(bank & 0x40) && is_register(address)) {
        unsigned n = address & 15;
        if (n == 0) d->allowed = data;
        if (n == 1) d->enabled = data;
        if (n >= 4 && n < 8) d->bank[n - 4] = data & 0x8f;
        return;
    }
    uint8_t *ram = save_ram(s, bank, address);
    if (ram) *ram = data;
}
