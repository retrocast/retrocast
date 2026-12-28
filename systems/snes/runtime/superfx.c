/* The Super FX (MARIO CHIP 1, GSU-1 and GSU-2) adapted from ares:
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

enum { R_PLOT_X = 1, R_PLOT_Y = 2, R_LMULT = 4, R_FACTOR = 6, R_MERGE = 7, R_LINK = 11,
       R_COUNT = 12, R_LOOP = 13, R_ROM = 14, R_PC = 15 };
enum { MODE_RAM = 0x08, MODE_ROM = 0x10 };                  /* $303a: the chip may use the memory */
enum { PLOT_ZERO = 1, PLOT_DITHER = 2, PLOT_HIGH = 4, PLOT_FREEZE = 8, PLOT_OBJ = 16 };
enum { CONFIG_FAST_MULTIPLY = 0x20, CONFIG_NO_IRQ = 0x80 };

static unsigned memory_clocks(const snes_superfx *g) { return g->fast ? 5 : 6; }

static void set(snes_superfx *g, unsigned n, unsigned value)
{
    g->r[n] = (uint16_t)value;
    g->written |= (uint16_t)(1u << n);
}

/* The S-CPU owns the memory: the instruction does nothing more, and starts again later. */
static bool blocked(snes_superfx *g, unsigned permission)
{
    if (!g->blocked && (g->screen_mode & permission)) return false;
    if (!g->blocked) {
        g->blocked = true;
        g->stall = g->spent;
    }
    return true;
}

static uint8_t read(snes_machine *s, unsigned bank, unsigned address)
{
    snes_superfx *g = &s->superfx;
    if (bank < 0x60) {
        if (blocked(g, MODE_ROM)) return 0;
        unsigned at = bank < 0x40 ? bank << 15 | (address & 0x7fff) : (bank & 0x1f) << 16 | address;
        return s->rom[snes_mirror(at, s->rom_size)];
    }
    if ((bank & 0xfe) != 0x70 || blocked(g, MODE_RAM)) return 0;
    return s->sram[((bank & 1) << 16 | address) & (s->sram_size - 1)];
}

static void write(snes_machine *s, unsigned address, uint8_t data)
{
    if (address < 0x20000 && !blocked(&s->superfx, MODE_RAM))
        s->sram[address & (s->sram_size - 1)] = data;
}

/* Time passes, and the two buffers' transfers end in it. */
static void step(snes_machine *s, unsigned clocks)
{
    snes_superfx *g = &s->superfx;
    g->spent += clocks;
    if (g->rom_wait) {
        g->rom_wait = (uint8_t)(g->rom_wait > clocks ? g->rom_wait - clocks : 0);
        if (!g->rom_wait) {
            g->rom_busy = 0;
            g->rom_data = read(s, g->rom_bank, g->r[R_ROM]);
        }
    }
    if (g->ram_wait) {
        g->ram_wait = (uint8_t)(g->ram_wait > clocks ? g->ram_wait - clocks : 0);
        if (!g->ram_wait) write(s, (unsigned)g->ram_bank << 16 | g->buffer_address, g->ram_data);
    }
}

static void rom_ready(snes_machine *s)
{
    if (s->superfx.rom_wait) step(s, s->superfx.rom_wait);
}

static void ram_ready(snes_machine *s)
{
    if (s->superfx.ram_wait) step(s, s->superfx.ram_wait);
}

static void rom_fetch(snes_superfx *g)
{
    g->rom_busy = 1;
    g->rom_wait = (uint8_t)memory_clocks(g);
}

static uint8_t rom_byte(snes_machine *s)
{
    rom_ready(s);
    return s->superfx.rom_data;
}

static uint8_t ram_byte(snes_machine *s, unsigned address)
{
    ram_ready(s);
    return read(s, 0x70u | s->superfx.ram_bank, address & 0xffff);
}

static unsigned ram_word(snes_machine *s, unsigned address)
{
    unsigned low = ram_byte(s, address);
    return low | (unsigned)ram_byte(s, address ^ 1) << 8;
}

static void ram_store(snes_machine *s, unsigned address, unsigned data)
{
    snes_superfx *g = &s->superfx;
    ram_ready(s);
    g->ram_wait = (uint8_t)memory_clocks(g);
    g->buffer_address = (uint16_t)address;
    g->ram_data = (uint8_t)data;
}

static void ram_store_word(snes_machine *s, unsigned address, unsigned data)
{
    ram_store(s, address, data);
    ram_store(s, address ^ 1, data >> 8);
}

static uint8_t fetch(snes_machine *s, unsigned address)
{
    snes_superfx *g = &s->superfx;
    unsigned offset = (address - g->cache_base) & 0xffff;
    if (offset < 512) {
        uint32_t line = 1u << (offset >> 4);
        if (g->cache_valid & line) {
            step(s, g->fast ? 1 : 2);
        } else {
            unsigned to = offset & 0x1f0, from = (g->cache_base + to) & 0xfff0;
            for (unsigned i = 0; i < 16; ++i) {
                step(s, memory_clocks(g));
                g->cache[to + i] = read(s, g->program_bank, from + i);
            }
            g->cache_valid |= line;
        }
        return g->cache[offset];
    }
    if (g->program_bank < 0x60) rom_ready(s);
    else ram_ready(s);
    step(s, memory_clocks(g));
    return read(s, g->program_bank, address);
}

/* The next byte of the program; the one after it is fetched meanwhile. */
static uint8_t operand(snes_machine *s)
{
    snes_superfx *g = &s->superfx;
    uint8_t data = g->pipeline;
    g->pipeline = fetch(s, ++g->r[R_PC]);
    g->written &= (uint16_t)~(1u << R_PC);
    return data;
}

static uint8_t plot_color(const snes_superfx *g, uint8_t data)
{
    if (g->plot_mode & PLOT_HIGH) return (uint8_t)((g->color & 0xf0) | data >> 4);
    if (g->plot_mode & PLOT_FREEZE) return (uint8_t)((g->color & 0xf0) | (data & 15));
    return data;
}

static unsigned plot_depth(const snes_superfx *g)
{
    unsigned mode = g->screen_mode & 3;
    return 2u << (mode - (mode >> 1));  /* 2, 4, 4 or 8 bits a pixel */
}

/* Where in RAM a pixel's row of its tile is. */
static unsigned plot_address(const snes_superfx *g, unsigned x, unsigned y)
{
    unsigned column = x >> 3, row = y >> 3, tile;
    unsigned height = (g->screen_mode >> 4 & 2) | (g->screen_mode >> 2 & 1);
    if (height == 3 || (g->plot_mode & PLOT_OBJ))
        tile = (y & 0x80) << 2 | (x & 0x80) << 1 | (row & 15) << 4 | (column & 15);
    else
        tile = column * (16 + 4 * height) + row;  /* 128, 160 or 192 lines */
    return tile * plot_depth(g) * 8 + ((unsigned)g->screen_base << 10) + (y & 7) * 2;
}

static unsigned plane_offset(unsigned plane) { return (plane >> 1) << 4 | (plane & 1); }

static void flush_pixels(snes_machine *s, snes_superfx_pixels *p)
{
    snes_superfx *g = &s->superfx;
    if (!p->pending) return;
    unsigned at = plot_address(g, (p->offset & 31u) << 3, p->offset >> 5 & 255);
    for (unsigned plane = 0; plane < plot_depth(g); ++plane) {
        unsigned data = 0, address = at + plane_offset(plane);
        for (unsigned x = 0; x < 8; ++x) data |= (p->data[x] >> plane & 1u) << x;
        if (p->pending != 255) {
            step(s, memory_clocks(g));
            data &= p->pending;
            data |= read(s, 0x70 + (address >> 16), address & 0xffff) & ~(unsigned)p->pending;
        }
        step(s, memory_clocks(g));
        write(s, address, (uint8_t)data);
    }
    p->pending = 0;
}

static void next_pixels(snes_machine *s)
{
    snes_superfx *g = &s->superfx;
    flush_pixels(s, &g->pixels[1]);
    g->pixels[1] = g->pixels[0];
    g->pixels[0].pending = 0;
}

static void plot(snes_machine *s, unsigned x, unsigned y)
{
    snes_superfx *g = &s->superfx;
    bool deep = (g->screen_mode & 3) == 3;
    if (!(g->plot_mode & PLOT_ZERO) &&
        !(g->color & (deep && !(g->plot_mode & PLOT_FREEZE) ? 255 : 15)))
        return;
    uint8_t color = g->color;
    if ((g->plot_mode & PLOT_DITHER) && !deep)
        color = (uint8_t)((x ^ y) & 1 ? color >> 4 : color & 15);
    uint16_t offset = (uint16_t)(y << 5 | x >> 3);
    if (offset != g->pixels[0].offset) {
        next_pixels(s);
        g->pixels[0].offset = offset;
    }
    x = (x & 7) ^ 7;
    g->pixels[0].data[x] = color;
    g->pixels[0].pending |= (uint8_t)(1u << x);
    if (g->pixels[0].pending == 255) next_pixels(s);
}

static uint8_t read_pixel(snes_machine *s, unsigned x, unsigned y)
{
    snes_superfx *g = &s->superfx;
    flush_pixels(s, &g->pixels[1]);
    flush_pixels(s, &g->pixels[0]);
    unsigned at = plot_address(g, x, y), data = 0;
    for (unsigned plane = 0; plane < plot_depth(g); ++plane) {
        unsigned address = at + plane_offset(plane);
        step(s, memory_clocks(g));
        data |= (read(s, 0x70 + (address >> 16), address & 0xffff) >> (~x & 7) & 1u) << plane;
    }
    return (uint8_t)data;
}

/* An instruction's prefixes end with it. */
static void done(snes_superfx *g)
{
    g->with = g->alt1 = g->alt2 = 0;
    g->source = g->target = 0;
}

static void flags(snes_superfx *g, unsigned value)
{
    g->sign = value >> 15 & 1;
    g->zero = !(value & 0xffff);
}

static void result(snes_superfx *g, unsigned value)
{
    set(g, g->target, value);
    flags(g, value);
    done(g);
}

static void set_cache_base(snes_superfx *g)
{
    g->cache_base = g->r[R_PC] & 0xfff0;
    g->cache_valid = 0;
}

static void branch(snes_machine *s, bool taken)
{
    int8_t distance = (int8_t)operand(s);
    if (taken) set(&s->superfx, R_PC, s->superfx.r[R_PC] + (unsigned)distance);
}

static void instruction(snes_machine *s)
{
    snes_superfx *g = &s->superfx;
    uint8_t opcode = g->pipeline;
    g->pipeline = fetch(s, g->r[R_PC]);
    g->written &= 1u << R_ROM;  /* the S-CPU may have written it */

    unsigned n = opcode & 15;
    unsigned a = g->r[g->source];
    unsigned b = g->alt2 ? n : g->r[n];  /* the second operand: a register, or the number itself */
    switch (opcode >> 4) {
    case 0x0:
        switch (n) {
        case 0x0:  /* STOP: its effects wait until its time has passed */
            g->stopping = true;
            g->pipeline = 1;
            done(g);
            break;
        case 0x1: done(g); break;                                                   /* NOP */
        case 0x2: if (g->cache_base != (g->r[R_PC] & 0xfff0)) set_cache_base(g);    /* CACHE */
                  done(g); break;
        case 0x3: g->carry = a & 1; result(g, a >> 1); break;                       /* LSR */
        case 0x4: b = a << 1 | g->carry; g->carry = a >> 15 & 1; result(g, b); break;  /* ROL */
        case 0x5: branch(s, true); break;
        case 0x6: branch(s, g->sign == g->overflow); break;                         /* BGE */
        case 0x7: branch(s, g->sign != g->overflow); break;                         /* BLT */
        case 0x8: branch(s, !g->zero); break;
        case 0x9: branch(s, g->zero); break;
        case 0xa: branch(s, !g->sign); break;
        case 0xb: branch(s, g->sign); break;
        case 0xc: branch(s, !g->carry); break;
        case 0xd: branch(s, g->carry); break;
        case 0xe: branch(s, !g->overflow); break;
        case 0xf: branch(s, g->overflow); break;
        }
        break;
    case 0x1:  /* TO, or MOVE after WITH */
        if (!g->with) { g->target = (uint8_t)n; break; }
        set(g, n, a);
        done(g);
        break;
    case 0x2:  /* WITH */
        g->source = g->target = (uint8_t)n;
        g->with = 1;
        break;
    case 0x3:
        if (n < 12) {  /* STW, STB */
            g->ram_address = g->r[n];
            if (g->alt1) ram_store(s, g->ram_address, a);
            else ram_store_word(s, g->ram_address, a);
            done(g);
        } else if (n == 12) {  /* LOOP */
            set(g, R_COUNT, g->r[R_COUNT] - 1u);
            flags(g, g->r[R_COUNT]);
            if (!g->zero) set(g, R_PC, g->r[R_LOOP]);
            done(g);
        } else {  /* ALT1, ALT2, ALT3 */
            g->with = 0;
            g->alt1 |= n & 1;
            g->alt2 |= n >> 1 & 1;
        }
        break;
    case 0x4:
        if (n < 12) {  /* LDW, LDB */
            g->ram_address = g->r[n];
            set(g, g->target, g->alt1 ? ram_byte(s, g->ram_address) : ram_word(s, g->ram_address));
            done(g);
        } else if (n == 12 && !g->alt1) {
            plot(s, g->r[R_PLOT_X] & 255, g->r[R_PLOT_Y] & 255);
            set(g, R_PLOT_X, g->r[R_PLOT_X] + 1u);
            done(g);
        } else if (n == 12) {
            result(g, read_pixel(s, g->r[R_PLOT_X] & 255, g->r[R_PLOT_Y] & 255));
        } else if (n == 13) {  /* SWAP */
            result(g, (a >> 8 | a << 8) & 0xffff);
        } else if (n == 14) {  /* COLOR, CMODE */
            if (g->alt1) g->plot_mode = a & 31;
            else g->color = plot_color(g, (uint8_t)a);
            done(g);
        } else {
            result(g, ~a);
        }
        break;
    case 0x5: {  /* ADD, ADC */
        unsigned sum = a + b + (g->alt1 ? g->carry : 0);
        g->overflow = (~(a ^ b) & (b ^ sum)) >> 15 & 1;
        g->carry = sum >> 16 & 1;
        result(g, sum);
        break;
    }
    case 0x6: {  /* SUB, SBC, CMP: the last takes a register */
        bool compare = g->alt1 && g->alt2;
        if (compare) b = g->r[n];
        unsigned rest = a - b - (g->alt1 && !g->alt2 ? !g->carry : 0);
        g->overflow = ((a ^ b) & (a ^ rest)) >> 15 & 1;
        g->carry = !(rest >> 31);
        flags(g, rest);
        if (!compare) set(g, g->target, rest);
        done(g);
        break;
    }
    case 0x7:
        if (n) {  /* AND, BIC */
            result(g, a & (g->alt1 ? ~b : b));
        } else {  /* MERGE has flags of its own */
            unsigned value = (g->r[R_MERGE] & 0xff00u) | g->r[R_MERGE + 1] >> 8;
            set(g, g->target, value);
            g->overflow = (value & 0xc0c0) != 0;
            g->sign = (value & 0x8080) != 0;
            g->carry = (value & 0xe0e0) != 0;
            g->zero = (value & 0xf0f0) != 0;
            done(g);
        }
        break;
    case 0x8:  /* MULT, UMULT */
        result(g, g->alt1 ? (a & 255) * (b & 255) : (unsigned)((int8_t)a * (int8_t)b) & 0xffff);
        if (!(g->config & CONFIG_FAST_MULTIPLY)) step(s, g->fast ? 1 : 2);
        break;
    case 0x9:
        switch (n) {
        case 0x0: ram_store_word(s, g->ram_address, a); done(g); break;             /* SBK */
        case 0x1: case 0x2: case 0x3: case 0x4:
            set(g, R_LINK, g->r[R_PC] + n);
            done(g);
            break;
        case 0x5: result(g, (unsigned)(int8_t)a & 0xffff); break;                   /* SEX */
        case 0x6:  /* ASR, and DIV2, which rounds -1 to 0 */
            g->carry = a & 1;
            result(g, g->alt1 && a == 0xffff ? 0 : a >> 1 | (a & 0x8000));
            break;
        case 0x7: b = (unsigned)g->carry << 15 | a >> 1; g->carry = a & 1; result(g, b); break;  /* ROR */
        case 0xe: result(g, a & 255); g->sign = a >> 7 & 1; break;                  /* LOB */
        case 0xf: {  /* FMULT, LMULT */
            uint32_t product = (uint32_t)((int16_t)a * (int16_t)g->r[R_FACTOR]);
            if (g->alt1) set(g, R_LMULT, product);
            g->carry = product >> 15 & 1;
            result(g, product >> 16);
            step(s, (g->config & CONFIG_FAST_MULTIPLY ? 3 : 7) * (g->fast ? 1 : 2));
            break;
        }
        default:  /* JMP, LJMP */
            if (g->alt1) {
                g->program_bank = g->r[n] & 0x7f;
                set(g, R_PC, a);
                set_cache_base(g);
            } else {
                set(g, R_PC, g->r[n]);
            }
            done(g);
        }
        break;
    case 0xa: case 0xf: {  /* IBT, LMS, SMS and IWT, LM, SM: a byte or a word in the program */
        bool word = opcode >= 0xf0;
        if (g->alt1 || g->alt2) {
            unsigned address = operand(s);
            address = word ? address | (unsigned)operand(s) << 8 : address << 1;
            g->ram_address = (uint16_t)address;
            if (g->alt1) set(g, n, ram_word(s, address));
            else ram_store_word(s, address, g->r[n]);
        } else {
            unsigned value = operand(s);
            set(g, n, word ? value | (unsigned)operand(s) << 8 : (unsigned)(int8_t)value);
        }
        done(g);
        break;
    }
    case 0xb:  /* FROM, or MOVES after WITH */
        if (!g->with) { g->source = (uint8_t)n; break; }
        g->overflow = g->r[n] >> 7 & 1;
        result(g, g->r[n]);
        break;
    case 0xc:
        if (n) result(g, g->alt1 ? a ^ b : a | b);
        else { result(g, a >> 8); g->sign = a >> 15 & 1; }                          /* HIB */
        break;
    case 0xd:
        if (n < 15) {
            set(g, n, g->r[n] + 1u);
            flags(g, g->r[n]);
        } else if (!g->alt2) {  /* GETC, RAMB, ROMB */
            g->color = plot_color(g, rom_byte(s));
        } else if (!g->alt1) {
            ram_ready(s);
            g->ram_bank = a & 1;
        } else {
            rom_ready(s);
            g->rom_bank = a & 0x7f;
        }
        done(g);
        break;
    case 0xe:
        if (n < 15) {
            set(g, n, g->r[n] - 1u);
            flags(g, g->r[n]);
        } else {  /* GETB, GETBH, GETBL, GETBS */
            unsigned data = rom_byte(s);
            set(g, g->target, !g->alt2 ? (g->alt1 ? data << 8 | (a & 255) : data)
                                       : g->alt1 ? (unsigned)(int8_t)data : (a & 0xff00) | data);
        }
        done(g);
        break;
    }

    if (g->written & 1u << R_ROM) {
        g->written = (uint16_t)(g->written & ~(1u << R_ROM));
        rom_fetch(g);
    }
    if (!(g->written & 1u << R_PC)) ++g->r[R_PC];
}

/* Whole instructions, as the SA-1's: the chip can be up to one ahead of the S-CPU. One that needs
 * memory the S-CPU has taken starts again from its beginning, its clocks so far counted once. */
void snes_superfx_run(snes_machine *s, unsigned clocks)
{
    snes_superfx *g = &s->superfx;
    if (s->superfx_oscillator) {
        uint64_t phase = g->phase + (uint64_t)clocks * SNES_SUPERFX_CLOCK;
        clocks = (unsigned)(s->pal ? phase / 21281370u : phase / 21477272u);
        g->phase = (unsigned)(phase - (uint64_t)clocks * (s->pal ? 21281370u : 21477272u));
    }
    g->credit += (int)clocks;
    while (g->credit > 0) {
        if (g->stopping) {
            g->stopping = false;
            if (g->go && !(g->config & CONFIG_NO_IRQ)) {
                g->irq_flag = 1;
                g->irq = true;
                snes_update_irq(s);
            }
            g->go = 0;
        }
        if (!g->go) {
            int idle = (g->credit + 5) / 6 * 6;  /* a start is seen every six clocks */
            if (g->rom_wait || g->ram_wait) {    /* the program's last transfers end after it */
                snes_superfx before = *g;
                step(s, (unsigned)idle);
                if (g->blocked) *g = before;
            }
            g->credit -= idle;
            return;
        }
        g->spent = 0;
        if ((g->screen_mode & (MODE_ROM | MODE_RAM)) == (MODE_ROM | MODE_RAM)) {
            instruction(s);
        } else {
            snes_superfx before = *g;
            instruction(s);
            if (g->blocked) {
                unsigned stall = g->stall;
                *g = before;
                g->credit -= stall > g->paid ? (int)(stall - g->paid) : 6;
                if (stall > g->paid) g->paid = stall;
                continue;
            }
        }
        if (g->spent > g->paid) g->credit -= (int)(g->spent - g->paid);
        g->paid = 0;
    }
}

void snes_superfx_power(snes_machine *s)
{
    snes_superfx *g = &s->superfx;
    g->pipeline = 1;
    g->pixels[0].offset = g->pixels[1].offset = 0xffff;
}

static uint8_t register_read(snes_machine *s, unsigned address)
{
    snes_superfx *g = &s->superfx;
    address &= 0x3ff;
    if (address >= 0x100 && address < 0x300) return g->cache[(address - 0x100 + g->cache_base) & 511];
    if (address < 0x20) return (uint8_t)(g->r[address >> 1] >> (address & 1) * 8);
    switch (address) {
    case 0x30:
        return (uint8_t)((g->zero ? 2 : 0) | (g->carry ? 4 : 0) | (g->sign ? 8 : 0) |
                         (g->overflow ? 16 : 0) | (g->go ? 32 : 0) | (g->rom_busy ? 64 : 0));
    case 0x31: {
        uint8_t data = (uint8_t)((g->other_flags >> 8) | (g->alt1 ? 1 : 0) | (g->alt2 ? 2 : 0) |
                                 (g->with ? 16 : 0) | (g->irq_flag ? 128 : 0));
        g->irq_flag = 0;
        g->irq = false;
        snes_update_irq(s);
        return data;
    }
    case 0x34: return g->program_bank;
    case 0x36: return g->rom_bank;
    case 0x3b: return 4;  /* the chip's version */
    case 0x3c: return g->ram_bank;
    case 0x3e: return (uint8_t)g->cache_base;
    case 0x3f: return (uint8_t)(g->cache_base >> 8);
    }
    return 0;
}

static void register_write(snes_machine *s, unsigned address, uint8_t data)
{
    snes_superfx *g = &s->superfx;
    address &= 0x3ff;
    if (address >= 0x100 && address < 0x300) {
        unsigned at = (address - 0x100 + g->cache_base) & 511;
        g->cache[at] = data;
        if ((at & 15) == 15) g->cache_valid |= 1u << (at >> 4);
        return;
    }
    if (address < 0x20) {
        unsigned n = address >> 1;
        set(g, n, address & 1 ? (g->r[n] & 255u) | (unsigned)data << 8 : (g->r[n] & 0xff00u) | data);
        if (n == R_ROM) rom_fetch(g);
        if (address == 0x1f) g->go = 1;
        return;
    }
    switch (address) {
    case 0x30:
        if (g->go && !(data & 32)) {
            g->cache_base = 0;
            g->cache_valid = 0;
        }
        g->zero = data >> 1 & 1;
        g->carry = data >> 2 & 1;
        g->sign = data >> 3 & 1;
        g->overflow = data >> 4 & 1;
        g->go = data >> 5 & 1;
        g->rom_busy = data >> 6 & 1;
        break;
    case 0x31:
        g->alt1 = data & 1;
        g->alt2 = data >> 1 & 1;
        g->with = data >> 4 & 1;
        g->irq_flag = data >> 7;
        g->other_flags = (uint16_t)((data & 0x0c) << 8);
        break;
    case 0x34: g->program_bank = data & 0x7f; g->cache_valid = 0; break;
    case 0x37: g->config = data; break;
    case 0x38: g->screen_base = data; break;
    case 0x39: g->fast = data & 1; break;
    case 0x3a: g->screen_mode = data; break;
    }
}

/* The S-CPU's side: the RAM's offset, or -1 */
static int cpu_ram(const snes_machine *s, unsigned bank, unsigned address)
{
    if (!(bank & 0x40) && address >= 0x6000 && address < 0x8000) return (int)(address & 0x1fff);
    if ((bank & 0x7e) == 0x70) return (int)(((bank & 1) << 16 | address) & (s->sram_size - 1));
    return -1;
}

uint8_t snes_superfx_cpu_read(snes_machine *s, unsigned bank, unsigned address)
{
    snes_superfx *g = &s->superfx;
    if (!(bank & 0x40) && address >= 0x3000 && address < 0x3500) return register_read(s, address);
    int ram = cpu_ram(s, bank, address);
    if (ram >= 0) return g->go && (g->screen_mode & MODE_RAM) ? s->mdr : s->sram[ram];
    unsigned at;
    if (!(bank & 0x40) && address >= 0x8000) at = (bank & 0x3f) << 15 | (address & 0x7fff);
    else if ((bank & 0x60) == 0x40) at = (bank & 0x1f) << 16 | address;
    else return s->mdr;
    /* The chip has the ROM: the S-CPU finds only vectors, to its RAM at $0100-$010C. */
    if (g->go && (g->screen_mode & MODE_ROM))
        return address & 1 ? 1 : (address & 15) == 4 ? 4 : (address & 15) == 10 ? 8 : (address & 15) == 14 ? 12 : 0;
    return s->rom[snes_mirror(at, s->rom_size)];
}

void snes_superfx_cpu_write(snes_machine *s, unsigned bank, unsigned address, uint8_t data)
{
    if (!(bank & 0x40) && address >= 0x3000 && address < 0x3500) {
        register_write(s, address, data);
        return;
    }
    int ram = cpu_ram(s, bank, address);
    if (ram >= 0) s->sram[ram] = data;
}
