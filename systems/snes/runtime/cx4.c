/* The Cx4 (Hitachi HG51B169) adapted from ares:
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

static const uint32_t data_rom[1024] = {
#include "cx4_rom.inc"
};

enum { MASK = 0xffffff, SIGN = 0x800000 };

static bool busy(const snes_cx4 *c) { return c->preload || c->dma || c->bus_clocks; }

static void halt(snes_machine *s)
{
    snes_cx4 *c = &s->cx4;
    c->halted = true;
    if (!c->irq_off) {
        c->irq_flag = 1;
        c->irq = true;
        snes_update_irq(s);
    }
}

/* ---- memory ---- */

static bool is_rom(uint32_t address) { return (address & 0x408000) == 0x8000 || (address & 0xc00000) == 0xc00000; }
static bool is_ram(uint32_t address) { return (address & 0xf88000) == 0x700000; }
static bool is_data(uint32_t address) { return (address & 0x40e000) == 0x6000 && (address & 0xc00) != 0xc00; }
static bool is_io(uint32_t address) { return (address & 0x40ec00) == 0x6c00; }

static uint8_t rom_read(const snes_machine *s, uint32_t address)
{
    return s->rom[snes_mirror(((address & 0x3f0000) >> 1 | (address & 0x7fff)) & 0x1fffff, s->rom_size)];
}

static uint8_t *save_ram(snes_machine *s, uint32_t address)
{
    return s->sram_size ? &s->sram[((address & 0x70000) >> 1 | (address & 0x7fff)) & (s->sram_size - 1)] : NULL;
}

static uint8_t byte_of(uint32_t value, unsigned n) { return (uint8_t)(value >> n * 8); }

static void set_byte(uint32_t *value, unsigned n, uint8_t data)
{
    *value = (*value & ~((uint32_t)255 << n * 8)) | (uint32_t)data << n * 8;
}

static uint8_t io_read(const snes_cx4 *c, unsigned address)
{
    address &= 0x3ff;
    if (address >= 0x360 && address < 0x380) return c->vector[address & 31];
    if (address >= 0x380 && (address & 0x3f) < 0x30) return byte_of(c->gpr[(address & 63) / 3], (address & 63) % 3);
    switch (address) {
    case 0x340: case 0x341: case 0x342: return byte_of(c->dma_from, address - 0x340);
    case 0x343: case 0x344: return byte_of(c->dma_length, address - 0x343);
    case 0x345: case 0x346: case 0x347: return byte_of(c->dma_to, address - 0x345);
    case 0x348: return c->page;
    case 0x349: case 0x34a: case 0x34b: return byte_of(c->program_base, address - 0x349);
    case 0x34c: return (uint8_t)(c->page_locked[0] | c->page_locked[1] << 1);
    case 0x34d: case 0x34e: return byte_of(c->start_bank, address - 0x34d);
    case 0x34f: return c->start_pc;
    case 0x350: return (uint8_t)(c->ram_wait | c->rom_wait << 4);
    case 0x351: return c->irq_off;
    case 0x352: return c->one_rom;
    case 0x353: case 0x354: case 0x355: case 0x356: case 0x357:
    case 0x359: case 0x35b: case 0x35c: case 0x35d: case 0x35e: case 0x35f:
        return (uint8_t)((c->suspended ? 1 : 0) | (c->irq_flag ? 2 : 0) |
                         (busy(c) || !c->halted ? 64 : 0) | (busy(c) ? 128 : 0));
    }
    return 0;
}

static void io_write(snes_machine *s, unsigned address, uint8_t data)
{
    snes_cx4 *c = &s->cx4;
    address &= 0x3ff;
    if (address >= 0x360 && address < 0x380) {
        c->vector[address & 31] = data;
        return;
    }
    if (address >= 0x380) {
        if ((address & 0x3f) < 0x30) set_byte(&c->gpr[(address & 63) / 3], (address & 63) % 3, data);
        return;
    }
    switch (address) {
    case 0x340: case 0x341: case 0x342: set_byte(&c->dma_from, address - 0x340, data); break;
    case 0x343: c->dma_length = (uint16_t)((c->dma_length & 0xff00) | data); break;
    case 0x344: c->dma_length = (uint16_t)((c->dma_length & 255) | data << 8); break;
    case 0x345: case 0x346: set_byte(&c->dma_to, address - 0x345, data); break;
    case 0x347:
        set_byte(&c->dma_to, 2, data);
        if (c->halted && !c->dma) {
            c->dma = true;
            c->dma_done = 0;
        }
        break;
    case 0x348:
        c->page = data & 1;
        if (c->halted) {
            c->bank = c->start_bank;
            c->preload = c->preloading = true;
        }
        break;
    case 0x349: case 0x34a: case 0x34b: set_byte(&c->program_base, address - 0x349, data); break;
    case 0x34c:
        c->page_locked[0] = data & 1;
        c->page_locked[1] = data >> 1 & 1;
        break;
    case 0x34d: c->start_bank = (uint16_t)((c->start_bank & 0x7f00) | data); break;
    case 0x34e: c->start_bank = (uint16_t)((c->start_bank & 255) | (data & 127) << 8); break;
    case 0x34f:
        c->start_pc = data;
        if (c->halted) {
            c->halted = false;
            c->bank = c->start_bank;
            c->pc = data;
        }
        break;
    case 0x350:
        c->ram_wait = data & 7;
        c->rom_wait = data >> 4 & 7;
        break;
    case 0x351:
        c->irq_off = data & 1;
        if (c->irq_off) {
            c->irq_flag = 0;
            c->irq = false;
            snes_update_irq(s);
        }
        break;
    case 0x352: c->one_rom = data & 1; break;
    case 0x353:
        c->locked = false;
        c->halted = true;
        break;
    case 0x355: case 0x356: case 0x357: case 0x358: case 0x359: case 0x35a: case 0x35b: case 0x35c:
        c->suspended = true;
        c->suspend_clocks = (uint8_t)((address - 0x355) * 32);
        break;
    case 0x35d: c->suspended = false; break;
    case 0x35e: c->irq_flag = 0; break;  /* the S-CPU's line stays */
    }
}

static uint8_t read(snes_machine *s, uint32_t address)
{
    if (is_rom(address)) return rom_read(s, address);
    if (is_ram(address)) return s->sram_size ? *save_ram(s, address) : 0;
    if (is_data(address)) return s->cx4.ram[address & 0xfff];
    if (is_io(address)) return io_read(&s->cx4, address);
    return 0;
}

static void write(snes_machine *s, uint32_t address, uint8_t data)
{
    if (is_ram(address) && s->sram_size) *save_ram(s, address) = data;
    else if (is_data(address)) s->cx4.ram[address & 0xfff] = data;
    else if (is_io(address)) io_write(s, address, data);
}

static unsigned wait(const snes_cx4 *c, uint32_t address)
{
    return is_rom(address) ? 1u + c->rom_wait : is_ram(address) ? 1u + c->ram_wait : 0;
}

/* Time passes, and an access that the program started ends in it. */
static void step(snes_machine *s, unsigned clocks)
{
    snes_cx4 *c = &s->cx4;
    c->credit -= (int)clocks;
    if (!c->bus) return;
    if (c->bus_clocks > clocks) {
        c->bus_clocks = (uint8_t)(c->bus_clocks - clocks);
        return;
    }
    c->bus = false;
    c->bus_clocks = 0;
    if (c->bus_read) c->mdr = read(s, c->bus_address);
    if (c->bus_write) write(s, c->bus_address, (uint8_t)c->mdr);
    c->bus_read = c->bus_write = false;
}

/* ---- the program cache ---- */

/* Whether the page of the program is there. If not, it is on its way after this, or cannot come. */
static bool cached(snes_cx4 *c)
{
    uint32_t address = (c->program_base + c->bank * 512u) & MASK;
    if (!c->preloading) {
        for (unsigned i = 0; i < 2; ++i) {
            if (c->page_address[c->page] == address) return true;
            c->page ^= 1;
        }
        c->page ^= 1;                           /* load into the other one, */
        if (c->page_locked[c->page]) c->page ^= 1;
        if (c->page_locked[c->page]) return false;
    }
    c->preloading = false;
    c->page_address[c->page] = address;
    c->filled = 0;
    c->filling = true;
    return false;
}

/* A byte at a time, so that the S-CPU runs beside it. */
static void fill(snes_machine *s)
{
    snes_cx4 *c = &s->cx4;
    uint32_t address = (c->page_address[c->page] + c->filled) & MASK;
    step(s, wait(c, address));
    uint16_t *word = &c->program[c->page][c->filled >> 1];
    uint8_t data = read(s, address);
    *word = (uint16_t)(c->filled & 1 ? (*word & 255) | data << 8 : (*word & 0xff00) | data);
    if (++c->filled < 512) return;
    c->filling = c->preload = false;
}

static void dma(snes_machine *s)
{
    snes_cx4 *c = &s->cx4;
    if (c->dma_done >= c->dma_length) {
        c->dma = false;
        return;
    }
    uint32_t from = (c->dma_from + c->dma_done) & MASK, to = (c->dma_to + c->dma_done) & MASK;
    if ((is_rom(from) && is_rom(to)) || (is_ram(from) && is_ram(to))) {
        c->locked = true;
        return;
    }
    ++c->dma_done;
    step(s, wait(c, from));
    uint8_t data = read(s, from);
    step(s, wait(c, to));
    write(s, to, data);
}

/* ---- instructions ---- */

static void access(snes_cx4 *c, bool store, unsigned clocks)
{
    c->bus = true;
    if (store) c->bus_write = true;
    else c->bus_read = true;
    c->bus_clocks = (uint8_t)clocks;
    c->bus_address = c->mar;
}

static uint32_t get(snes_cx4 *c, unsigned n)
{
    static const uint32_t constants[16] = {
        0x000000, 0xffffff, 0x00ff00, 0xff0000, 0x00ffff, 0xffff00, 0x800000, 0x7fffff,
        0x008000, 0x007fff, 0xff7fff, 0xffff7f, 0x010000, 0xfeffff, 0x000100, 0x00feff,
    };
    if (n >= 0x60) return c->gpr[n & 15];
    if (n >= 0x50) return constants[n & 15];
    switch (n) {
    case 0x01: return (uint32_t)(c->product >> 24) & MASK;
    case 0x02: return (uint32_t)c->product & MASK;
    case 0x03: return c->mdr;
    case 0x08: return c->rom;
    case 0x0c: return c->ram_data;
    case 0x13: return c->mar;
    case 0x1c: return c->dpr;
    case 0x20: return c->pc;
    case 0x28: return c->page_register;
    case 0x2e: access(c, false, c->rom_wait); break;
    case 0x2f: access(c, false, c->ram_wait); break;
    }
    return 0;
}

static void put(snes_cx4 *c, unsigned n, uint32_t value)
{
    if (n >= 0x60) {
        c->gpr[n & 15] = value;
        return;
    }
    switch (n) {
    case 0x01: c->product = (c->product & MASK) | (uint64_t)value << 24; break;
    case 0x02: c->product = (c->product & ~(uint64_t)MASK) | value; break;
    case 0x03: c->mdr = value; break;
    case 0x08: c->rom = value; break;
    case 0x0c: c->ram_data = value; break;
    case 0x13: c->mar = value; break;
    case 0x1c: c->dpr = value; break;
    case 0x20: c->pc = (uint8_t)value; break;
    case 0x28: c->page_register = value & 0x7fff; break;
    case 0x2e: access(c, true, c->rom_wait); break;
    case 0x2f: access(c, true, c->ram_wait); break;
    }
}

static uint32_t flags(snes_cx4 *c, uint32_t value)
{
    value &= MASK;
    c->negative = (uint8_t)(value >> 23);
    c->zero = !value;
    return value;
}

static uint32_t add(snes_cx4 *c, uint32_t x, uint32_t y)
{
    uint32_t sum = x + y;
    c->carry = sum > MASK;
    c->overflow = (~(x ^ y) & (x ^ sum) & SIGN) != 0;
    return flags(c, sum);
}

static uint32_t subtract(snes_cx4 *c, uint32_t x, uint32_t y)
{
    uint32_t difference = x - y;
    c->carry = x >= y;
    c->overflow = (~(x ^ y) & (x ^ difference) & SIGN) != 0;
    return flags(c, difference);
}

static int32_t extend(uint32_t value) { return (int32_t)((value ^ SIGN) & MASK) - SIGN; }

/* The next instruction. At a page's end the next page may have to come first. */
static void advance(snes_machine *s)
{
    snes_cx4 *c = &s->cx4;
    if (++c->pc) return;
    if (c->page) {
        halt(s);
        return;
    }
    c->page = 1;
    if (c->page_locked[1]) {
        halt(s);
        return;
    }
    c->bank = c->page_register;
    if (!cached(c) && !c->filling) halt(s);
}

static void jump(snes_machine *s, unsigned opcode, bool taken, bool call)
{
    snes_cx4 *c = &s->cx4;
    if (!taken) return;
    if (call) {
        memmove(c->stack + 1, c->stack, sizeof c->stack - sizeof *c->stack);
        c->stack[0] = (uint32_t)c->bank << 8 | c->pc;
    }
    if (opcode & 0x200) c->bank = c->page_register;
    c->pc = (uint8_t)opcode;
    step(s, 2);
}

static uint8_t *ram_at(snes_cx4 *c, unsigned opcode)
{
    unsigned address = (opcode & 0x400 ? c->dpr + (opcode & 255) : c->a) & 0xfff;
    return &c->ram[address >= 0xc00 ? address - 0x400 : address];
}

static void instruction(snes_machine *s, unsigned opcode)
{
    static const uint8_t shifts[4] = {0, 1, 8, 16};
    snes_cx4 *c = &s->cx4;
    bool immediate = opcode & 0x400;
    unsigned select = opcode >> 8 & 3;
    uint32_t a = c->a << shifts[select] & MASK, value;
    switch (opcode >> 11) {
    case 0x01: jump(s, opcode, immediate ? c->zero : true, false); break;
    case 0x02: jump(s, opcode, immediate ? c->negative : c->carry, false); break;
    case 0x03:
        if (!immediate) jump(s, opcode, c->overflow, false);
        else if (c->bus) step(s, c->bus_clocks);                                    /* WAIT */
        break;
    case 0x04:                                                                      /* SKIP */
        if (immediate && (select == 0 ? c->overflow : select == 1 ? c->carry : select == 2 ? c->zero : c->negative)
                         == (opcode & 1)) {
            advance(s);
            step(s, 1);
        }
        break;
    case 0x05: jump(s, opcode, immediate ? c->zero : true, true); break;
    case 0x06: jump(s, opcode, immediate ? c->negative : c->carry, true); break;
    case 0x07:
        if (!immediate) {
            jump(s, opcode, c->overflow, true);
            break;
        }
        c->bank = c->stack[0] >> 8 & 0x7fff;                                        /* RTS */
        c->pc = (uint8_t)c->stack[0];
        memmove(c->stack, c->stack + 1, sizeof c->stack - sizeof *c->stack);
        c->stack[7] = 0;
        step(s, 2);
        break;
    case 0x08: if (!immediate) c->mar = (c->mar + 1) & MASK; break;
    case 0x09: value = immediate ? opcode & 255 : get(c, opcode & 127); subtract(c, value, a); break;
    case 0x0a: value = immediate ? opcode & 255 : get(c, opcode & 127); subtract(c, a, value); break;
    case 0x0b:
        if (immediate) break;
        if (select == 1) c->a = flags(c, (uint32_t)(int8_t)c->a);
        if (select == 2) c->a = flags(c, (uint32_t)(int16_t)c->a);
        break;
    case 0x0c:
        value = immediate ? opcode & 255 : select == 3 ? c->gpr[opcode & 15] : get(c, opcode & 127);
        if (select == 0) c->a = value;
        else if (select == 1) c->mdr = value;
        else if (select == 2) c->mar = value;
        else c->page_register = value & 0x7fff;
        break;
    case 0x0d: if (select < 3) set_byte(&c->ram_data, select, *ram_at(c, opcode)); break;
    case 0x0e: c->rom = data_rom[(immediate ? opcode : c->a) & 1023]; break;
    case 0x0f:
        if (!immediate || select > 1) break;
        c->page_register = (uint16_t)(select ? (c->page_register & 255) | (opcode & 127) << 8
                                             : (c->page_register & 0x7f00) | (opcode & 255));
        break;
    case 0x10: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = add(c, a, value); break;
    case 0x11: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = subtract(c, value, a); break;
    case 0x12: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = subtract(c, a, value); break;
    case 0x13:
        value = immediate ? opcode & 255 : get(c, opcode & 127);
        c->product = (uint64_t)((int64_t)extend(c->a) * extend(value)) & 0xffffffffffff;
        break;
    case 0x14: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = flags(c, ~a ^ value); break;
    case 0x15: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = flags(c, a ^ value); break;
    case 0x16: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = flags(c, a & value); break;
    case 0x17: value = immediate ? opcode & 255 : get(c, opcode & 127); c->a = flags(c, a | value); break;
    case 0x18: case 0x19: case 0x1a: case 0x1b:
        value = (immediate ? opcode : get(c, opcode & 127)) & 31;
        if (value > 24) value = 0;
        switch (opcode >> 11 & 3) {
        case 0: c->a = flags(c, c->a >> value); break;
        case 1: c->a = flags(c, (uint32_t)(extend(c->a) >> value)); break;
        case 2: c->a = flags(c, c->a >> value | c->a << (24 - value)); break;
        case 3: c->a = flags(c, c->a << value); break;
        }
        break;
    case 0x1c: if (!immediate && select < 2) put(c, opcode & 127, select ? c->mdr : c->a); break;
    case 0x1d: if (select < 3) *ram_at(c, opcode) = byte_of(c->ram_data, select); break;
    case 0x1e:
        if (immediate) break;
        value = c->a;                                                               /* SWAP */
        c->a = c->gpr[opcode & 15];
        c->gpr[opcode & 15] = value;
        break;
    case 0x1f:
        if (immediate) halt(s);
        else c->a = c->page_register = 0, c->ram_data = c->dpr = 0;                 /* CLEAR */
        break;
    }
}

/* ---- the S-CPU's side ---- */

void snes_cx4_run(snes_machine *s, unsigned clocks)
{
    snes_cx4 *c = &s->cx4;
    unsigned master = s->pal ? 21281370u : 21477272u;
    uint64_t phase = c->phase + (uint64_t)clocks * SNES_CX4_CLOCK;
    clocks = (unsigned)(phase / master);
    c->phase = (unsigned)(phase - (uint64_t)clocks * master);
    c->credit += (int)clocks;
    while (c->credit > 0) {
        if (c->filling) fill(s);
        else if (c->waiting) {
            c->waiting = false;
            step(s, 1);
            instruction(s, c->opcode);
        } else if (c->locked) step(s, (unsigned)c->credit);
        else if (c->suspended) {
            if (!c->suspend_clocks) {
                step(s, (unsigned)c->credit);
                continue;
            }
            step(s, c->suspend_clocks);
            c->suspended = false;
        } else if (c->preload) {
            if (!cached(c)) c->preload = c->filling;
            else c->preload = false;
        } else if (c->dma) dma(s);
        else if (c->halted) step(s, (unsigned)c->credit);
        else if (cached(c)) {
            c->opcode = c->program[c->page][c->pc];
            advance(s);
            c->waiting = c->filling;
            if (c->waiting) continue;
            step(s, 1);
            instruction(s, c->opcode);
        } else if (!c->filling) halt(s);
    }
}

void snes_cx4_power(snes_machine *s)
{
    snes_cx4 *c = &s->cx4;
    memset(c, 0, sizeof *c);
    c->halted = true;
    c->one_rom = 1;
    c->rom_wait = c->ram_wait = 3;
}

uint8_t snes_cx4_cpu_read(snes_machine *s, unsigned bank, unsigned address)
{
    snes_cx4 *c = &s->cx4;
    uint32_t full = bank << 16 | address;
    if ((full & 0x408000) == 0x8000) {
        if (!busy(c)) return rom_read(s, full);
        /* The chip has the ROM: the S-CPU finds only the vectors, in the chip's registers. */
        return (full & 0x3fffc0) == 0xffc0 ? io_read(c, 0x340 | (address & 63)) : s->mdr;
    }
    if (is_ram(full)) return s->sram_size ? *save_ram(s, full) : 0;
    if (is_data(full)) return c->ram[address & 0xfff];
    if (is_io(full)) return io_read(c, address);
    return s->mdr;
}

void snes_cx4_cpu_write(snes_machine *s, unsigned bank, unsigned address, uint8_t data)
{
    write(s, bank << 16 | address, data);
}
