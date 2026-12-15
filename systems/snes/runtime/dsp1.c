/* uPD7725 ALU flag rules and instruction encoding verified against ares.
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
#include "dsp1.h"

#include <string.h>

enum { REQUEST = 0x8000, HIGH_BYTE = 0x1000, BYTE_MODE = 0x0400 };

void snes_dsp1_power(snes_dsp1 *d, const uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE])
{
    memset(d, 0, sizeof(*d));
    for (unsigned i = 0; i < 2048; ++i)
        d->program[i] = firmware[i * 3] | (uint32_t)firmware[i * 3 + 1] << 8 |
            (uint32_t)firmware[i * 3 + 2] << 16;
    for (unsigned i = 0; i < 1024; ++i)
        d->data[i] = (uint16_t)(firmware[6144 + i * 2] | (unsigned)firmware[6145 + i * 2] << 8);
}

/* In word mode the host acknowledges only after transferring the high byte.
 * Both reads and writes share the same byte selector. */
static unsigned host_shift(snes_dsp1 *d)
{
    if (d->sr & BYTE_MODE) {
        d->sr &= (uint16_t)~REQUEST;
        return 0;
    }
    if (d->sr & HIGH_BYTE) {
        d->sr &= (uint16_t)~(REQUEST | HIGH_BYTE);
        return 8;
    }
    d->sr |= HIGH_BYTE;
    return 0;
}

uint8_t snes_dsp1_read(snes_dsp1 *d, bool status)
{
    if (status) return (uint8_t)(d->sr >> 8);
    unsigned shift = host_shift(d);
    return (uint8_t)(d->dr >> shift);
}

void snes_dsp1_write(snes_dsp1 *d, bool status, uint8_t value)
{
    if (status) return;
    unsigned shift = host_shift(d);
    d->dr = (uint16_t)((d->dr & ~(0xffu << shift)) | (unsigned)value << shift);
}

static uint16_t source(snes_dsp1 *d, unsigned select)
{
    switch (select) {
    case 0: return d->trb;
    case 1: case 2: return d->accumulator[select - 1];
    case 3: return d->tr;
    case 4: return d->dp;
    case 5: return d->rp;
    case 6: return d->data[d->rp];
    case 7: return (uint16_t)(0x8000 - d->flags[0].saved_sign);
    case 8: d->sr |= REQUEST; return d->dr;
    case 9: return d->dr;
    case 10: return d->sr;
    case 13: return d->k;
    case 14: return d->l;
    case 15: return d->ram[d->dp];
    default: return 0; /* The serial input is unused on DSP-1 cartridges. */
    }
}

static void destination(snes_dsp1 *d, unsigned select, uint16_t value)
{
    switch (select) {
    case 1: case 2: d->accumulator[select - 1] = value; break;
    case 3: d->tr = value; break;
    case 4: d->dp = (uint8_t)value; break;
    case 5: d->rp = value & 1023; break;
    case 6: d->dr = value; d->sr |= REQUEST; break;
    case 7: d->sr = (uint16_t)((d->sr & 0x907c) | (value & 0x6f83)); break;
    case 8: case 9: d->serial_out = value; break;
    case 10: d->k = value; break;
    case 11: d->k = value; d->l = d->data[d->rp]; break;
    case 12: d->l = value; d->k = d->ram[d->dp | 0x40]; break;
    case 13: d->l = value; break;
    case 14: d->trb = value; break;
    case 15: d->ram[d->dp] = value; break;
    }
}

static void alu(snes_dsp1 *d, unsigned op, unsigned acc, unsigned p)
{
    snes_dsp1_flags *flags = &d->flags[acc];
    unsigned q = d->accumulator[acc];
    unsigned carry = d->flags[acc ^ 1].carry;
    unsigned result = 0;
    switch (op) {
    case 1: result = q | p; break;
    case 2: result = q & p; break;
    case 3: result = q ^ p; break;
    case 4: result = q - p; break;
    case 5: result = q + p; break;
    case 6: result = q - p - carry; break;
    case 7: result = q + p + carry; break;
    case 8: p = 1; result = q - p; break;
    case 9: p = 1; result = q + p; break;
    case 10: result = ~q; break;
    case 11: result = (q >> 1) | (q & 0x8000); break;
    case 12: result = (q << 1) | carry; break;
    case 13: result = (q << 2) | 3; break;
    case 14: result = (q << 4) | 15; break;
    case 15: result = (q << 8) | (q >> 8); break;
    }
    result &= 0xffff;
    flags->zero = result == 0;
    flags->sign = (result & 0x8000) != 0;
    if (!flags->sticky_overflow) flags->saved_sign = flags->sign;
    if (op >= 4 && op <= 9) {
        unsigned overflow = (q ^ result) & (p ^ ((op & 1) ? result : q));
        flags->overflow = (overflow & 0x8000) != 0;
        flags->carry = ((q ^ p ^ result ^ overflow) & 0x8000) != 0;
        if (flags->overflow)
            flags->sticky_overflow = !flags->sticky_overflow || flags->sign == flags->saved_sign;
    } else {
        flags->overflow = flags->sticky_overflow = false;
        flags->carry = (op == 11 && (q & 1)) || (op == 12 && (q & 0x8000));
    }
    d->accumulator[acc] = (uint16_t)result;
}

static void operate(snes_dsp1 *d, uint32_t opcode)
{
    const uint16_t bus = source(d, (opcode >> 4) & 15);
    unsigned op = (opcode >> 16) & 15;
    if (op) {
        const uint16_t inputs[4] = {d->ram[d->dp], bus, d->product_high, d->product_low};
        alu(d, op, (opcode >> 15) & 1, inputs[(opcode >> 20) & 3]);
    }
    unsigned dst = opcode & 15;
    destination(d, dst, bus);
    if (dst != 4) {
        unsigned adjust = (opcode >> 13) & 3;
        unsigned low = d->dp & 15;
        if (adjust == 1) ++low;
        if (adjust == 2) --low;
        if (adjust == 3) low = 0;
        unsigned high = (d->dp & 0xf0) ^ ((opcode >> 5) & 0xf0);
        d->dp = (uint8_t)(high | (low & 15));
    }
    if (dst != 5 && (opcode & 0x100)) d->rp = (d->rp - 1u) & 1023;
}

static bool branch_condition(const snes_dsp1 *d, unsigned condition)
{
    if (condition >= 0x80 && condition <= 0xae && !(condition & 1)) {
        const snes_dsp1_flags *flags = &d->flags[(condition >> 2) & 1];
        const bool values[] = {flags->carry, flags->zero, flags->overflow,
                               flags->sticky_overflow, flags->sign, flags->saved_sign};
        return values[(condition - 0x80) >> 3] == ((condition & 2) != 0);
    }
    switch (condition) {
    case 0xb0: return (d->dp & 15) == 0;
    case 0xb1: return (d->dp & 15) != 0;
    case 0xb2: return (d->dp & 15) == 15;
    case 0xb3: return (d->dp & 15) != 15;
    case 0xb4: case 0xb8: return true; /* Serial acknowledge inputs are disconnected. */
    case 0xbc: return !(d->sr & REQUEST);
    case 0xbe: return (d->sr & REQUEST) != 0;
    case 0x100: case 0x101: case 0x140: case 0x141: return true;
    default: return false;
    }
}

static int32_t signed_word(uint16_t word)
{
    return (int32_t)word - (word & 0x8000 ? 65536 : 0);
}

void snes_dsp1_run(snes_dsp1 *d, unsigned ticks)
{
    while (ticks--) {
        unsigned address = d->pc;
        uint32_t opcode = d->program[address];
        unsigned kind = opcode >> 22;
        d->pc = (d->pc + 1u) & 2047;
        if (kind < 2) {
            operate(d, opcode);
            if (kind == 1) {
                d->sp = (d->sp - 1u) & 15;
                d->pc = d->stack[d->sp];
            }
        } else if (kind == 2) {
            unsigned condition = (opcode >> 13) & 511;
            if (!condition) d->pc = d->serial_out & 2047;
            else if (branch_condition(d, condition)) {
                if (condition == 0x140 || condition == 0x141) {
                    d->stack[d->sp] = d->pc;
                    d->sp = (d->sp + 1u) & 15;
                }
                d->pc = (opcode >> 2) & 2047;
            }
            /* Nothing can change the condition before the next host access. */
            if (d->pc == address && condition != 0x140 && condition != 0x141) return;
            continue;
        } else {
            destination(d, opcode & 15, (uint16_t)(opcode >> 6));
        }
        /* Present the new signed product to the following instruction. */
        uint32_t product = (uint32_t)(signed_word(d->k) * signed_word(d->l));
        d->product_high = (uint16_t)(product >> 15);
        d->product_low = (uint16_t)(product << 1);
    }
}
