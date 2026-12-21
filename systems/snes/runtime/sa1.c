/* The SA-1's registers, memory map, bus conflicts and DMA adapted from ares:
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

/* Request bits: $2300/$2201/$2202 on the S-CPU's side, $2301/$220a/$220b on the SA-1's. */
enum { IRQ_MESSAGE = 0x80, IRQ_TIMER = 0x40, IRQ_DMA = 0x20, NMI_MESSAGE = 0x10 };
enum { REG_SOURCE = 0x32, REG_TARGET = 0x35, REG_BITS = 0x59 };
/* $2230: enable, character conversion, its type 1, destination BW-RAM */
enum { DMA_ENABLE = 0x80, DMA_CONVERT = 0x20, DMA_TYPE1 = 0x10, DMA_TO_BWRAM = 4 };

static unsigned get16(const snes_sa1 *a, unsigned reg)
{
    return a->reg[reg] | (unsigned)a->reg[reg + 1] << 8;
}

static unsigned get24(const snes_sa1 *a, unsigned reg)
{
    return get16(a, reg) | (unsigned)a->reg[reg + 2] << 16;
}

static void set24(snes_sa1 *a, unsigned reg, unsigned value)
{
    a->reg[reg] = (uint8_t)value;
    a->reg[reg + 1] = (uint8_t)(value >> 8);
    a->reg[reg + 2] = (uint8_t)(value >> 16);
}

bool snes_sa1_cpu_irq(const snes_sa1 *a)
{
    return (a->cpu_flags & a->reg[0x01] & (IRQ_MESSAGE | IRQ_DMA)) != 0;
}

static void update_interrupts(snes_machine *s)
{
    snes_sa1 *a = &s->sa1;
    unsigned active = a->sa1_flags & a->reg[0x0a];
    cpu65816_set_irq(&a->cpu, (active & (IRQ_MESSAGE | IRQ_TIMER | IRQ_DMA)) != 0);
    cpu65816_set_nmi(&a->cpu, (active & NMI_MESSAGE) != 0);
    snes_update_irq(s);
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
static void timer_cycles(snes_machine *s, unsigned cycles)
{
    snes_sa1 *a = &s->sa1;
    while (cycles--) {
        a->hcounter += 2;
        if (a->reg[0x10] & 0x80) {
            a->vcounter = (uint16_t)((a->vcounter + (a->hcounter >> 11)) & 511);
            a->hcounter &= 2047;
        } else if (a->hcounter >= 1364) {
            a->hcounter = 0;
            if (++a->vcounter >= (s->pal ? 312 : 262)) a->vcounter = 0;
        }
        unsigned mode = a->reg[0x10] & 3;
        if (mode && a->hcounter == (mode & 1 ? get16(a, 0x12) << 2 : 0) &&
            (!(mode & 2) || a->vcounter == get16(a, 0x14))) {
            a->sa1_flags |= IRQ_TIMER;
            update_interrupts(s);
        }
    }
}

/* One SA-1 cycle is two master clocks. With compares disabled, only a
 * line wrap or mode change needs the per-cycle counter logic. */
static inline void tick(snes_machine *s, unsigned cycles)
{
    snes_sa1 *a = &s->sa1;
    a->credit -= (int)cycles * 2;
    unsigned end = a->hcounter + 2 * cycles;
    if (!(a->reg[0x10] & 3) && end < 1364)
        a->hcounter = (uint16_t)end;
    else
        timer_cycles(s, cycles);
}

/* The S-CPU has priority: the SA-1 waits when both want the same memory. */
static bool rom_conflict(const snes_machine *s)
{
    return (s->bus_address & 0x408000) == 0x008000 || (s->bus_address & 0xc00000) == 0xc00000;
}

static bool bwram_conflict(const snes_machine *s)
{
    return (s->bus_address & 0x40e000) == 0x006000 || (s->bus_address & 0xf00000) == 0x400000;
}

static bool iram_conflict(const snes_machine *s)
{
    return (s->bus_address & 0x40f800) == 0x003000;
}

static uint8_t rom_read(const snes_machine *s, unsigned bank, unsigned address)
{
    const snes_sa1 *a = &s->sa1;
    if (!bank) {
        if ((address & ~1u) == 0xffea && (a->reg[0x09] & 0x10)) return a->reg[0x0c + (address & 1)];
        if ((address & ~1u) == 0xffee && (a->reg[0x09] & 0x40)) return a->reg[0x0e + (address & 1)];
    }
    bool low = bank < 0xc0;
    unsigned at = low ? (bank & 0x80) << 14 | (bank & 0x3f) << 15 | (address & 0x7fff)
                      : (bank & 0x3f) << 16 | address;
    unsigned select = a->reg[0x20 + (at >> 20)];
    if (!low || (select & 0x80)) at = (select & 7) << 20 | (at & 0xfffff);
    return s->rom[at < s->rom_size ? at : snes_mirror(at, s->rom_size)];
}

static uint8_t bwram_read(const snes_machine *s, unsigned address)
{
    return s->sram_size ? s->sram[address & (s->sram_size - 1)] : s->sa1.mdr;
}

static void bwram_write(snes_machine *s, unsigned address, uint8_t data)
{
    if (s->sram_size) s->sram[address & (s->sram_size - 1)] = data;
}

/* The protected area opens when either CPU enables writes: Kirby's Dream Land 3 needs it. */
static bool bwram_protected(const snes_sa1 *a, unsigned address)
{
    return !((a->reg[0x26] | a->reg[0x27]) & 0x80) &&
        (address & 0x3ffff) < 0x100u << (a->reg[0x28] & 15);
}

/* The bitmap view: one 4- or 2-bit pixel per address. */
static uint8_t bitmap_read(const snes_machine *s, unsigned address)
{
    unsigned wide = s->sa1.reg[0x3f] & 0x80 ? 2 : 1;  /* log2 of the pixels in a byte */
    unsigned shift = (address & ((1u << wide) - 1)) * (8u >> wide);
    return (uint8_t)(bwram_read(s, address >> wide) >> shift & ((1u << (8u >> wide)) - 1));
}

static void bitmap_write(snes_machine *s, unsigned address, uint8_t data)
{
    unsigned wide = s->sa1.reg[0x3f] & 0x80 ? 2 : 1;
    unsigned shift = (address & ((1u << wide) - 1)) * (8u >> wide);
    unsigned mask = ((1u << (8u >> wide)) - 1) << shift;
    address >>= wide;
    bwram_write(s, address, (uint8_t)((bwram_read(s, address) & ~mask) | ((unsigned)data << shift & mask)));
}

/* Eight rows of planar bytes at an I-RAM tile, two planes to each 16 bytes. */
static unsigned plane_offset(unsigned row, unsigned plane)
{
    return row * 2 + ((plane & 6) << 3) + (plane & 1);
}

/* $2231's colour depth, as 8, 4 or 2 bits per pixel. */
static unsigned convert_depth(const snes_sa1 *a)
{
    unsigned code = a->reg[0x31] & 3;
    return 8u >> (code > 2 ? 2 : code);
}

/* Type 1: the S-CPU's DMA reads BW-RAM's packed bitmap as planar tiles. The first byte
 * of each tile converts it into I-RAM, which then answers. */
static uint8_t convert_read(snes_machine *s, unsigned address)
{
    snes_sa1 *a = &s->sa1;
    unsigned depth = convert_depth(a), tile_bytes = depth * 8;
    unsigned source = get24(a, REG_SOURCE), target = get16(a, REG_TARGET);
    if (!(address & (tile_bytes - 1))) {
        unsigned across = a->reg[0x31] >> 2 & 7;  /* log2 of the tiles in a row */
        if (across > 5) across = 5;
        unsigned tile = ((address - source) & (unsigned)(s->sram_size - 1)) / tile_bytes;
        unsigned row_bytes = depth << across;
        unsigned from = source + (tile >> across) * 8 * row_bytes + (tile & ((1u << across) - 1)) * depth;
        for (unsigned row = 0; row < 8; ++row, from += row_bytes) {
            uint8_t planes[8] = {0};
            for (unsigned x = 0; x < 8; ++x) {
                unsigned at = x * depth;
                unsigned pixel = bwram_read(s, from + at / 8) >> (at & 7);
                for (unsigned p = 0; p < depth; ++p) planes[p] |= (uint8_t)((pixel >> p & 1) << (7 - x));
            }
            for (unsigned p = 0; p < depth; ++p)
                a->iram[(target + plane_offset(row, p)) & 2047] = planes[p];
        }
    }
    return a->iram[(target + (address & (tile_bytes - 1))) & 2047];
}

/* Type 2: eight pixels from the register file become one row of a tile in I-RAM. */
static void convert_registers(snes_sa1 *a)
{
    const uint8_t *pixels = a->reg + 0x40 + (a->convert_line & 1) * 8;
    unsigned depth = convert_depth(a);
    unsigned target = (get16(a, REG_TARGET) & 2047 & ~(depth * 16 - 1)) + (a->convert_line & 8) * depth;
    for (unsigned p = 0; p < depth; ++p) {
        unsigned plane = 0;
        for (unsigned x = 0; x < 8; ++x) plane |= (pixels[x] >> p & 1u) << (7 - x);
        a->iram[(target + plane_offset(a->convert_line & 7, p)) & 2047] = (uint8_t)plane;
    }
    a->convert_line = (a->convert_line + 1) & 15;
}

/* Normal DMA stops the SA-1's CPU and moves a byte at a time. */
static void dma_byte(snes_machine *s)
{
    snes_sa1 *a = &s->sa1;
    unsigned count = get16(a, 0x38);
    if (!count) {
        a->dma = false;
        a->sa1_flags |= IRQ_DMA;
        update_interrupts(s);
        return;
    }
    unsigned from = get24(a, REG_SOURCE), to = get24(a, REG_TARGET), device = a->reg[0x30] & 3;
    bool to_bwram = (a->reg[0x30] & DMA_TO_BWRAM) != 0;
    uint8_t data = a->mdr;
    if (device == 0 && !to_bwram)
        tick(s, 1u + (iram_conflict(s) || rom_conflict(s)) + iram_conflict(s));
    else if (device == 0)
        tick(s, 2u + 2 * bwram_conflict(s));
    else
        tick(s, 2u + (bwram_conflict(s) || iram_conflict(s)) + bwram_conflict(s));
    if (device == 0) {
        unsigned bank = from >> 16;
        if (bank >= 0xc0 || (from & 0x408000) == 0x8000) data = rom_read(s, bank, from & 65535);
    } else if (device == 1) data = bwram_read(s, from);
    else if (device == 2) data = a->iram[from & 2047];
    if (to_bwram ? device == 0 || device == 2 : device < 2) {  /* the other pairs move nothing */
        if (to_bwram) bwram_write(s, to, data);
        else a->iram[to & 2047] = data;
    }
    set24(a, REG_SOURCE, from + 1);
    set24(a, REG_TARGET, to + 1);
    --count;
    a->reg[0x38] = (uint8_t)count;
    a->reg[0x39] = (uint8_t)(count >> 8);
}

/* Variable-length reads reach only memory, never the registers. */
static uint8_t bits_read(const snes_machine *s, unsigned full)
{
    unsigned bank = full >> 16 & 255, address = full & 65535;
    if (bank >= 0xc0 || (full & 0x408000) == 0x8000) return rom_read(s, bank, address);
    if ((full & 0x40e000) == 0x6000 || (full & 0xf00000) == 0x400000) return bwram_read(s, full);
    if ((full & 0x40f800) == 0 || (full & 0x40f800) == 0x3000) return s->sa1.iram[full & 2047];
    return 255;
}

static unsigned bits_word(const snes_machine *s)
{
    unsigned at = get24(&s->sa1, REG_BITS);
    return (bits_read(s, at) | (unsigned)bits_read(s, at + 1) << 8 |
            (unsigned)bits_read(s, at + 2) << 16) >> s->sa1.bit;
}

static void bits_advance(snes_sa1 *a)
{
    unsigned length = a->reg[0x58] & 15;
    unsigned bit = a->bit + (length ? length : 16);
    set24(a, REG_BITS, get24(a, REG_BITS) + bit / 8);
    a->bit = bit & 7;
}

static uint8_t register_read(snes_machine *s, unsigned address)
{
    snes_sa1 *a = &s->sa1;
    switch (address) {
    case 0x2301: return a->sa1_flags | (a->reg[0x00] & 15);
    case 0x2302:
        a->hlatch = a->hcounter >> 2;
        a->vlatch = a->vcounter;
        return (uint8_t)a->hlatch;
    case 0x2303: return (uint8_t)(a->hlatch >> 8);
    case 0x2304: return (uint8_t)a->vlatch;
    case 0x2305: return (uint8_t)(a->vlatch >> 8);
    case 0x2306: case 0x2307: case 0x2308: case 0x2309: case 0x230a:
        return (uint8_t)(a->result >> (address - 0x2306) * 8);
    case 0x230b: return a->overflow ? 128 : 0;
    case 0x230c: return (uint8_t)bits_word(s);
    case 0x230d: {
        uint8_t data = (uint8_t)(bits_word(s) >> 8);
        if (a->reg[0x58] & 128) bits_advance(a);
        return data;
    }
    }
    return 255;
}

static void arithmetic(snes_sa1 *a)
{
    int32_t left = (int16_t)get16(a, 0x51);
    unsigned right = get16(a, 0x53);
    if (a->reg[0x50] & 2) {
        a->result += (uint64_t)(int64_t)(left * (int16_t)right);
        a->overflow = a->result >> 40 != 0;
        a->result &= UINT64_C(0xffffffffff);
    } else if (!(a->reg[0x50] & 1)) {
        a->result = (uint32_t)(left * (int16_t)right);
    } else {
        /* Signed by unsigned, rounded down: the remainder is never negative. */
        int32_t divisor = (int32_t)right, rest = divisor ? left % divisor : 0;
        if (rest < 0) rest += divisor;
        a->result = divisor ? (uint32_t)rest << 16 | (uint16_t)((left - rest) / divisor) : 0;
        a->reg[0x51] = a->reg[0x52] = 0;
    }
    a->reg[0x53] = a->reg[0x54] = 0;
}

static uint8_t sa1_cycle(void *context, cpu65816_cycle kind, uint32_t full, uint8_t data);

static void register_write(snes_machine *s, unsigned address, uint8_t data, bool from_sa1)
{
    snes_sa1 *a = &s->sa1;
    unsigned r = address - 0x2200;
    bool shared = r >= 0x31 && r <= 0x37;
    bool sa1_side = (r >= 0x09 && r <= 0x15) || r == 0x25 || r == 0x27 || r >= 0x2a;
    if (r >= sizeof a->reg || (!shared && sa1_side != from_sa1)) return;
    uint8_t old = a->reg[r];
    a->reg[r] = data;
    switch (r) {
    case 0x00:
        if (data & 0x80) a->sa1_flags |= IRQ_MESSAGE;
        if (data & 0x10) {
            a->sa1_flags |= NMI_MESSAGE;
            cpu65816_set_nmi(&a->cpu, false);  /* a new edge, even if the last message was not cleared */
        }
        if ((old & 0x20) && !(data & 0x20)) {
            a->reg[0x2a] = 0;
            cpu65816_reset(&a->cpu, sa1_cycle, s);
        }
        break;
    case 0x02: a->cpu_flags &= (uint8_t)~data; break;
    case 0x09: if (data & 0x80) a->cpu_flags |= IRQ_MESSAGE; break;
    case 0x0b: a->sa1_flags &= (uint8_t)~data; break;
    case 0x11: a->hcounter = a->vcounter = 0; break;
    case 0x30: if (!(data & DMA_ENABLE)) a->convert_line = 0; break;
    case 0x31: if (data & 0x80) a->convert_dma = false; break;
    case 0x36: case 0x37: {
        unsigned control = a->reg[0x30];
        if (!(control & DMA_ENABLE)) break;
        if (!(control & DMA_CONVERT)) {
            if ((r == 0x37) == ((control & DMA_TO_BWRAM) != 0)) a->dma = true;
        } else if (r == 0x36 && (control & DMA_TYPE1)) {
            a->convert_dma = true;
            a->cpu_flags |= IRQ_DMA;
        }
        break;
    }
    case 0x47: case 0x4f:
        if ((a->reg[0x30] & (DMA_ENABLE | DMA_CONVERT | DMA_TYPE1)) == (DMA_ENABLE | DMA_CONVERT))
            convert_registers(a);
        break;
    case 0x50: if (data & 2) a->result = 0; break;
    case 0x54: arithmetic(a); break;
    case 0x58: if (!(data & 128)) bits_advance(a); break;
    case 0x5b: a->bit = 0; break;
    }
    update_interrupts(s);
}

static uint8_t sa1_cycle(void *context, cpu65816_cycle kind, uint32_t full, uint8_t data)
{
    snes_machine *s = context;
    snes_sa1 *a = &s->sa1;
    unsigned bank = full >> 16, address = full & 65535;
    bool write = kind == CPU65816_WRITE || kind == CPU65816_LOCK_WRITE;
    switch (kind) {
    case CPU65816_IDLE: case CPU65816_LOCK_IDLE: case CPU65816_DUMMY_WRITE: case CPU65816_HALT:
        tick(s, 1);
        return a->mdr;
    case CPU65816_VECTOR: {
        /* Reset, NMI and IRQ vectors are registers. shortcut: BRK in emulation mode shares the
         * IRQ's vector and reads the register too, until a game runs one there. */
        unsigned vector = address & 0xfffe;
        unsigned reg = vector == 0xfffc ? 0x03 : vector == 0xffea || vector == 0xfffa ? 0x05 :
                       vector == 0xffee || vector == 0xfffe ? 0x07 : 0;
        if (!reg) break;
        tick(s, 1);
        return a->mdr = a->reg[reg + (address & 1)];
    }
    default: break;
    }
    if (write) a->mdr = data;
    if (bank >= 0xc0 || (full & 0x408000) == 0x8000) {
        tick(s, 1u + rom_conflict(s));
        if (!write) a->mdr = rom_read(s, bank, address);
    } else if ((full & 0x40e000) == 0x6000 || (bank >= 0x40 && bank < 0x70)) {
        tick(s, 2u + 2 * bwram_conflict(s));
        bool bitmap = bank >= 0x60;
        unsigned at = full & 0xfffff;
        if (!(bank & 0x40)) {
            unsigned window = a->reg[0x25];
            bitmap = (window & 0x80) != 0;
            at = (window & (bitmap ? 0x7f : 0x1f)) << 13 | (address & 0x1fff);
        }
        if (bitmap && write) bitmap_write(s, at, data);
        else if (bitmap) a->mdr = bitmap_read(s, at);
        else if (!write) a->mdr = bwram_read(s, at);
        else if (!bwram_protected(a, at)) bwram_write(s, at, data);
    } else if ((full & 0x40f800) == 0 || (full & 0x40f800) == 0x3000) {
        tick(s, 1u + 2 * iram_conflict(s));
        if (!write) a->mdr = a->iram[address & 2047];
        else if (a->reg[0x2a] >> (address >> 8 & 7) & 1) a->iram[address & 2047] = data;
    } else {
        tick(s, 1);
        if ((full & 0x40fe00) == 0x2200) {
            if (write) register_write(s, address, data, true);
            else a->mdr = register_read(s, address);
        }
    }
    /* A pending interrupt turns some later idle cycles into opcode reads: keep the first. */
    if (kind == CPU65816_OPCODE && !a->opcode) a->opcode = a->mdr;
    return a->mdr;
}

/* ROM is 16 bits wide: a jump, or a branch to an odd address, fetches again. */
static bool refetches(const snes_sa1 *a, uint16_t start)
{
    if (a->cpu.pbr < 0xc0 && ((a->cpu.pbr & 0x40) || a->cpu.pc < 0x8000)) return false;
    switch (a->opcode) {
    case 0x20: case 0x22: case 0x40: case 0x4c: case 0x5c: case 0x60:
    case 0x6b: case 0x6c: case 0x7c: case 0xdc: case 0xfc:
        return true;
    case 0x10: case 0x30: case 0x50: case 0x70: case 0x80: case 0x90: case 0xb0: case 0xd0: case 0xf0:
        return (a->cpu.pc & 1) && a->cpu.pc != (uint16_t)(start + 2);
    case 0x82: return (a->cpu.pc & 1) != 0;
    }
    return false;
}

/* shortcut: whole instructions, so the SA-1 can run some 50 master clocks past the S-CPU;
 * finer interleaving needs a 65816 core that can stop inside an instruction. */
void snes_sa1_run(snes_machine *s, unsigned clocks)
{
    snes_sa1 *a = &s->sa1;
    a->credit += (int)clocks;
    while (a->credit > 0) {
        if (a->dma) dma_byte(s);
        else if (a->reg[0x00] & 0x60) tick(s, 1);  /* held in reset, or told to wait */
        else {
            uint16_t start = a->cpu.pc;
            bool entry = a->cpu.irq_latched || a->cpu.nmi_latched;
            a->opcode = 0;
            cpu65816_step(&a->cpu, sa1_cycle, s);
            if (!entry && refetches(a, start)) tick(s, 1u + rom_conflict(s));
        }
    }
}

void snes_sa1_power(snes_machine *s)
{
    snes_sa1 *a = &s->sa1;
    a->reg[0x00] = 0x20;  /* held in reset */
    a->reg[0x21] = 1;
    a->reg[0x22] = 2;
    a->reg[0x23] = 3;
    a->reg[0x28] = 15;
    a->cpu.wrap_indirect_x = true;
}

bool snes_sa1_maps(unsigned bank, unsigned address)
{
    if (bank & 0x40) return bank != 0x7e && bank != 0x7f;
    return address >= 0x6000 || (address >= 0x2200 && address < 0x2400) ||
        (address >= 0x3000 && address < 0x3800);
}

static unsigned cpu_window(const snes_sa1 *a, unsigned bank, unsigned address)
{
    return bank & 0x40 ? (bank & 15) << 16 | address : (a->reg[0x24] & 31u) << 13 | (address & 0x1fff);
}

uint8_t snes_sa1_cpu_read(snes_machine *s, unsigned bank, unsigned address)
{
    snes_sa1 *a = &s->sa1;
    bool system = !(bank & 0x40);
    if (bank >= 0xc0 || (system && address >= 0x8000)) return rom_read(s, bank, address);
    if ((system && address >= 0x6000) || (bank & 0xf0) == 0x40) {
        if (!s->sram_size) return s->mdr;
        unsigned at = cpu_window(a, bank, address);
        return a->convert_dma ? convert_read(s, at) : bwram_read(s, at);
    }
    if (system && address >= 0x3000) return a->iram[address & 2047];
    if (system && address == 0x2300) return a->cpu_flags | (a->reg[0x09] & 0x5f);
    return s->mdr;
}

void snes_sa1_cpu_write(snes_machine *s, unsigned bank, unsigned address, uint8_t data)
{
    snes_sa1 *a = &s->sa1;
    bool system = !(bank & 0x40);
    if (bank >= 0xc0 || (system && address >= 0x8000)) return;
    if ((system && address >= 0x6000) || (bank & 0xf0) == 0x40) {
        unsigned at = cpu_window(a, bank, address);
        if (!bwram_protected(a, at)) bwram_write(s, at, data);
    } else if (system && address >= 0x3000) {
        if (a->reg[0x29] >> (address >> 8 & 7) & 1) a->iram[address & 2047] = data;
    } else if (system) register_write(s, address, data, false);
}
