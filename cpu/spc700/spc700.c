/* SPC700 instruction and bus sequences adapted from ares.
 * SPDX-License-Identifier: ISC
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
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
#include "spc700.h"

typedef struct {
    spc700_state *cpu;
    spc700_bus bus;
    void *context;
    bool flags[8];
} execution;

#define PC (run->cpu->pc)
#define A (run->cpu->a)
#define X (run->cpu->x)
#define Y (run->cpu->y)
#define S (run->cpu->sp)
#define CF (run->flags[0])
#define ZF (run->flags[1])
#define IF (run->flags[2])
#define HF (run->flags[3])
#define BF (run->flags[4])
#define PF (run->flags[5])
#define VF (run->flags[6])
#define NF (run->flags[7])

typedef uint8_t (*unary_alu)(execution *, uint8_t);
typedef uint8_t (*binary_alu)(execution *, uint8_t, uint8_t);
typedef uint16_t (*word_alu)(execution *, uint16_t, uint16_t);

static uint8_t pack(const execution *run)
{
    uint8_t value = 0;
    for (unsigned bit = 0; bit < 8; ++bit)
        value |= (uint8_t)((unsigned)run->flags[bit] << bit);
    return value;
}

static void unpack(execution *run, uint8_t value)
{
    for (unsigned bit = 0; bit < 8; ++bit)
        run->flags[bit] = ((value >> bit) & 1u) != 0;
}

static uint16_t ya(const execution *run)
{
    return (uint16_t)(A | ((unsigned)Y << 8));
}

static void set_ya(execution *run, uint16_t value)
{
    A = (uint8_t)value;
    Y = (uint8_t)(value >> 8);
}

static uint8_t read_bus(execution *run, uint16_t address)
{
    return run->bus(run->context, SPC700_READ, address, 0);
}

static void write_bus(execution *run, uint16_t address, uint8_t value)
{
    run->bus(run->context, SPC700_WRITE, address, value);
}

static void idle(execution *run)
{
    run->bus(run->context, SPC700_IDLE, 0, 0);
}

static uint8_t fetch(execution *run) { return read_bus(run, PC++); }
static uint8_t load(execution *run, uint8_t address)
{
    return read_bus(run, (uint16_t)((PF ? 0x100u : 0u) | address));
}

static void store(execution *run, uint8_t address, uint8_t value)
{
    write_bus(run, (uint16_t)((PF ? 0x100u : 0u) | address), value);
}

static uint8_t pull(execution *run) { return read_bus(run, (uint16_t)(0x100 | ++S)); }
static void push(execution *run, uint8_t value)
{
    write_bus(run, (uint16_t)(0x100 | S--), value);
}


typedef enum {
    IMMEDIATE, DIRECT, DIRECT_INDEXED, ABSOLUTE, ABSOLUTE_INDEXED,
    INDIRECT_X, INDIRECT_DP_X, INDIRECT_DP_Y
} address_mode;

static uint16_t direct_page(const execution *run, uint8_t offset)
{
    return (uint16_t)((PF ? 0x100u : 0u) | offset);
}

static uint16_t fetch_word(execution *run)
{
    uint8_t low = fetch(run);
    return (uint16_t)(low | ((unsigned)fetch(run) << 8));
}

static uint16_t effective_address(execution *run, address_mode mode,
                                  uint8_t index, bool writing)
{
    uint8_t offset, low;
    uint16_t address;
    switch (mode) {
    case DIRECT:
        return direct_page(run, fetch(run));
    case DIRECT_INDEXED:
        offset = fetch(run);
        idle(run);
        return direct_page(run, (uint8_t)(offset + index));
    case ABSOLUTE:
        return fetch_word(run);
    case ABSOLUTE_INDEXED:
        address = fetch_word(run);
        idle(run);
        return (uint16_t)(address + index);
    case INDIRECT_X:
        read_bus(run, PC);
        return direct_page(run, X);
    case INDIRECT_DP_X:
        offset = (uint8_t)(fetch(run) + index);
        idle(run);
        low = load(run, offset);
        return (uint16_t)(low | ((unsigned)load(run, (uint8_t)(offset + 1)) << 8));
    case INDIRECT_DP_Y:
        offset = fetch(run);
        if (!writing)
            idle(run);
        low = load(run, offset);
        address = (uint16_t)(low | ((unsigned)load(run, (uint8_t)(offset + 1)) << 8));
        if (writing)
            idle(run);
        return (uint16_t)(address + index);
    case IMMEDIATE:
        break;
    }
    return 0;
}

static void read_operand(execution *run, binary_alu op, uint8_t *target,
                         address_mode mode, uint8_t index)
{
    uint8_t value = mode == IMMEDIATE ? fetch(run)
        : read_bus(run, effective_address(run, mode, index, false));
    *target = op(run, *target, value);
}

static void write_operand(execution *run, uint8_t value, address_mode mode, uint8_t index)
{
    uint16_t address = effective_address(run, mode, index, true);
    read_bus(run, address);
    write_bus(run, address, value);
}

static void modify_operand(execution *run, unary_alu op, address_mode mode, uint8_t index)
{
    uint16_t address = effective_address(run, mode, index, true);
    uint8_t value = read_bus(run, address);
    write_bus(run, address, op(run, value));
}

static uint8_t alu_adc(execution *run, uint8_t x, uint8_t y)
{
    int z = x + y + CF;
    CF = z > 0xff;
    ZF = (uint8_t)z == 0;
    HF = (x ^ y ^ z) & 0x10;
    VF = ~(x ^ y) & (x ^ z) & 0x80;
    NF = z & 0x80;
    return (uint8_t)z;
}

static uint8_t alu_and(execution *run, uint8_t x, uint8_t y)
{
    x &= y;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_asl(execution *run, uint8_t x)
{
    CF = x & 0x80;
    x <<= 1;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_cmp(execution *run, uint8_t x, uint8_t y)
{
    int z = x - y;
    CF = z >= 0;
    ZF = (uint8_t)z == 0;
    NF = z & 0x80;
    return x;
}

static uint8_t alu_dec(execution *run, uint8_t x)
{
    x--;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_eor(execution *run, uint8_t x, uint8_t y)
{
    x ^= y;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_inc(execution *run, uint8_t x)
{
    x++;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_ld(execution *run, uint8_t x, uint8_t y)
{
    (void)x;
    ZF = y == 0;
    NF = y & 0x80;
    return y;
}

static uint8_t alu_lsr(execution *run, uint8_t x)
{
    CF = x & 0x01;
    x >>= 1;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_or(execution *run, uint8_t x, uint8_t y)
{
    x |= y;
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_rol(execution *run, uint8_t x)
{
    bool carry = CF;
    CF = x & 0x80;
    x = (uint8_t)((x << 1) | carry);
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_ror(execution *run, uint8_t x)
{
    bool carry = CF;
    CF = x & 0x01;
    x = (uint8_t)((carry << 7) | (x >> 1));
    ZF = x == 0;
    NF = x & 0x80;
    return x;
}

static uint8_t alu_sbc(execution *run, uint8_t x, uint8_t y)
{
    return alu_adc(run, x, (uint8_t)~y);
}

static uint16_t alu_adw(execution *run, uint16_t x, uint16_t y)
{
    uint16_t z;
    CF = 0;
    z = alu_adc(run, (uint8_t)x, (uint8_t)y);
    z |= alu_adc(run, x >> 8, y >> 8) << 8;
    ZF = z == 0;
    return z;
}

static uint16_t alu_cpw(execution *run, uint16_t x, uint16_t y)
{
    int z = x - y;
    CF = z >= 0;
    ZF = (uint16_t)z == 0;
    NF = z & 0x8000;
    return x;
}

static uint16_t alu_ldw(execution *run, uint16_t x, uint16_t y)
{
    (void)x;
    ZF = y == 0;
    NF = y & 0x8000;
    return y;
}

static uint16_t alu_sbw(execution *run, uint16_t x, uint16_t y)
{
    uint16_t z;
    CF = 1;
    z = alu_sbc(run, (uint8_t)x, (uint8_t)y);
    z |= alu_sbc(run, x >> 8, y >> 8) << 8;
    ZF = z == 0;
    return z;
}

static void absolute_bit_modify(execution *run, uint8_t mode)
{
    uint16_t address = fetch(run);
    address |= fetch(run) << 8;
    uint8_t bit = address >> 13;
    address &= 0x1fff;
    uint8_t data = read_bus(run, address);
    switch (mode) {
    case 0:  /* or addr:bit */
        idle(run);
        CF |= ((data >> bit) & 1u);
        break;
    case 1:  /* or !addr:bit */
        idle(run);
        CF |= !((data >> bit) & 1u);
        break;
    case 2:  /* and addr:bit */
        CF &= ((data >> bit) & 1u);
        break;
    case 3:  /* and !addr:bit */
        CF &= !((data >> bit) & 1u);
        break;
    case 4:  /* eor addr:bit */
        idle(run);
        CF ^= ((data >> bit) & 1u);
        break;
    case 5:  /* ld addr:bit */
        CF = ((data >> bit) & 1u);
        break;
    case 6:  /* st addr:bit */
        idle(run);
        data = (uint8_t)((data & ~(1u << bit)) | ((unsigned)CF << bit));
        write_bus(run, address, data);
        break;
    case 7:  /* not addr:bit */
        data ^= (uint8_t)(1u << bit);
        write_bus(run, address, data);
        break;
    }
}

static void absolute_bit_set(execution *run, uint8_t bit, bool value)
{
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    data = (uint8_t)((data & ~(1u << bit)) | ((unsigned)value << bit));
    store(run, address, data);
}

static void finish_branch(execution *run, uint8_t displacement, bool taken)
{
    if (taken) {
        idle(run);
        idle(run);
        PC = (uint16_t)(PC + (int)(displacement ^ 0x80u) - 0x80);
    }
}

static void branch(execution *run, bool take)
{
    finish_branch(run, fetch(run), take);
}

static void branch_bit(execution *run, uint8_t bit, bool match)
{
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    idle(run);
    uint8_t displacement = fetch(run);
    finish_branch(run, displacement, ((data >> bit) & 1u) == match);
}

static void branch_not_direct(execution *run)
{
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    idle(run);
    uint8_t displacement = fetch(run);
    finish_branch(run, displacement, A != data);
}

static void branch_not_direct_decrement(execution *run)
{
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    store(run, address, --data);
    uint8_t displacement = fetch(run);
    finish_branch(run, displacement, data != 0);
}

static void branch_not_direct_indexed(execution *run, uint8_t *index)
{
    uint8_t address = fetch(run);
    idle(run);
    uint8_t data = load(run, address + *index);
    idle(run);
    uint8_t displacement = fetch(run);
    finish_branch(run, displacement, A != data);
}

static void branch_not_ydecrement(execution *run)
{
    read_bus(run, PC);
    idle(run);
    uint8_t displacement = fetch(run);
    finish_branch(run, displacement, --Y != 0);
}

static void software_interrupt(execution *run)
{
    read_bus(run, PC);
    push(run, PC >> 8);
    push(run, (uint8_t)PC);
    push(run, pack(run));
    idle(run);
    uint16_t address = read_bus(run, 0xffde + 0);
    address |= read_bus(run, 0xffde + 1) << 8;
    PC = address;
    IF = 0;
    BF = 1;
}

static void call_absolute(execution *run)
{
    uint16_t address = fetch(run);
    address |= fetch(run) << 8;
    idle(run);
    push(run, PC >> 8);
    push(run, (uint8_t)PC);
    idle(run);
    idle(run);
    PC = address;
}

static void call_page(execution *run)
{
    uint8_t address = fetch(run);
    idle(run);
    push(run, PC >> 8);
    push(run, (uint8_t)PC);
    idle(run);
    PC = 0xff00 | address;
}

static void call_table(execution *run, uint8_t vector)
{
    read_bus(run, PC);
    idle(run);
    push(run, PC >> 8);
    push(run, (uint8_t)PC);
    idle(run);
    uint16_t address = (uint16_t)(0xffde - 2 * vector);
    uint16_t pc = read_bus(run, address + 0);
    pc |= read_bus(run, address + 1) << 8;
    PC = pc;
}

static void complement_carry(execution *run)
{
    read_bus(run, PC);
    idle(run);
    CF = !CF;
}

static void decimal_adjust_add(execution *run)
{
    read_bus(run, PC);
    idle(run);
    if (CF || A > 0x99) {
        A += 0x60;
        CF = 1;
    }
    if (HF || (A & 15) > 0x09) {
        A += 0x06;
    }
    ZF = A == 0;
    NF = A & 0x80;
}

static void decimal_adjust_sub(execution *run)
{
    read_bus(run, PC);
    idle(run);
    if (!CF || A > 0x99) {
        A -= 0x60;
        CF = 0;
    }
    if (!HF || (A & 15) > 0x09) {
        A -= 0x06;
    }
    ZF = A == 0;
    NF = A & 0x80;
}

static void direct_direct_compare(execution *run, binary_alu op)
{
    uint8_t source = fetch(run);
    uint8_t rhs = load(run, source);
    uint8_t target = fetch(run);
    uint8_t lhs = load(run, target);
    lhs = op(run, lhs, rhs);
    idle(run);
}

static void direct_direct_modify(execution *run, binary_alu op)
{
    uint8_t source = fetch(run);
    uint8_t rhs = load(run, source);
    uint8_t target = fetch(run);
    uint8_t lhs = load(run, target);
    lhs = op(run, lhs, rhs);
    store(run, target, lhs);
}

static void direct_direct_write(execution *run)
{
    uint8_t source = fetch(run);
    uint8_t data = load(run, source);
    uint8_t target = fetch(run);
    store(run, target, data);
}

static void direct_immediate_compare(execution *run, binary_alu op)
{
    uint8_t immediate = fetch(run);
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    data = op(run, data, immediate);
    idle(run);
}

static void direct_immediate_modify(execution *run, binary_alu op)
{
    uint8_t immediate = fetch(run);
    uint8_t address = fetch(run);
    uint8_t data = load(run, address);
    data = op(run, data, immediate);
    store(run, address, data);
}

static void direct_immediate_write(execution *run)
{
    uint8_t immediate = fetch(run);
    uint8_t address = fetch(run);
    load(run, address);
    store(run, address, immediate);
}

static void direct_compare_word(execution *run, word_alu op)
{
    uint8_t address = fetch(run);
    uint16_t data = load(run, address + 0);
    data |= load(run, address + 1) << 8;
    set_ya(run, op(run, ya(run), data));
}

static void direct_read_word(execution *run, word_alu op)
{
    uint8_t address = fetch(run);
    uint16_t data = load(run, address + 0);
    idle(run);
    data |= load(run, address + 1) << 8;
    set_ya(run, op(run, ya(run), data));
}

static void direct_modify_word(execution *run, int adjust)
{
    uint8_t address = fetch(run);
    uint16_t data = (uint16_t)(load(run, address) + adjust);
    store(run, address, (uint8_t)data);
    data += load(run, address + 1) << 8;
    store(run, address + 1, data >> 8);
    ZF = data == 0;
    NF = data & 0x8000;
}

static void direct_write_word(execution *run)
{
    uint8_t address = fetch(run);
    load(run, address + 0);
    store(run, address + 0, A);
    store(run, address + 1, Y);
}

static void divide(execution *run)
{
    read_bus(run, PC);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    uint16_t dividend = ya(run);
    /* Overflow indicates a quotient of at least 256. */
    HF = (Y & 15) >= (X & 15);
    VF = Y >= X;
    if (Y < (X << 1)) {
        /* The normal path can produce a nine-bit quotient. */
        A = (uint8_t)(dividend / X);
        Y = (uint8_t)(dividend % X);
    } else {
        /* The SPC700 uses a different quotient and remainder rule in this range. */
        A = (uint8_t)(255 - (dividend - (X << 9)) / (256 - X));
        Y = (uint8_t)(X + (dividend - (X << 9)) % (256 - X));
    }
    /* N and Z follow the quotient byte. */
    ZF = A == 0;
    NF = A & 0x80;
}

static void exchange_nibble(execution *run)
{
    read_bus(run, PC);
    idle(run);
    idle(run);
    idle(run);
    A = (uint8_t)((A >> 4) | (A << 4));
    ZF = A == 0;
    NF = A & 0x80;
}

static void flag_set(execution *run, bool *flag, bool value)
{
    read_bus(run, PC);
    if (flag == &IF) idle(run);
    *flag = value;
}

static void implied_modify(execution *run, unary_alu op, uint8_t *target)
{
    read_bus(run, PC);
    *target = op(run, *target);
}

static void read_x_and_increment(execution *run, uint8_t *data)
{
    read_bus(run, PC);
    *data = load(run, X++);
    idle(run);  /* MOV A,(X)+ has a trailing idle cycle. */
    ZF = *data == 0;
    NF = *data & 0x80;
}

static void write_x_and_increment(execution *run, uint8_t data)
{
    read_bus(run, PC);
    idle(run);  /* MOV (X)+,A idles without reading the destination. */
    store(run, X++, data);
}

static void compare_indirect_xy(execution *run, binary_alu op)
{
    read_bus(run, PC);
    uint8_t rhs = load(run, Y);
    uint8_t lhs = load(run, X);
    lhs = op(run, lhs, rhs);
    idle(run);
}

static void modify_indirect_xy(execution *run, binary_alu op)
{
    read_bus(run, PC);
    uint8_t rhs = load(run, Y);
    uint8_t lhs = load(run, X);
    lhs = op(run, lhs, rhs);
    store(run, X, lhs);
}

static void jump_absolute(execution *run)
{
    uint16_t address = fetch(run);
    address |= fetch(run) << 8;
    PC = address;
}

static void jump_indirect_x(execution *run)
{
    uint16_t address = fetch(run);
    address |= fetch(run) << 8;
    idle(run);
    uint16_t pc = read_bus(run, address + X + 0);
    pc |= read_bus(run, address + X + 1) << 8;
    PC = pc;
}

static void multiply(execution *run)
{
    read_bus(run, PC);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    idle(run);
    uint16_t ya = Y * A;
    A = (uint8_t)ya;
    Y = ya >> 8;
    /* N and Z follow the high byte of the product. */
    ZF = Y == 0;
    NF = Y & 0x80;
}

static void overflow_clear(execution *run)
{
    read_bus(run, PC);
    HF = 0;
    VF = 0;
}

static void pull_register(execution *run, uint8_t *data)
{
    read_bus(run, PC);
    idle(run);
    *data = pull(run);
}

static void pull_p(execution *run)
{
    read_bus(run, PC);
    idle(run);
    unpack(run, pull(run));
}

static void push_register(execution *run, uint8_t data)
{
    read_bus(run, PC);
    push(run, data);
    idle(run);
}

static void return_interrupt(execution *run)
{
    read_bus(run, PC);
    idle(run);
    unpack(run, pull(run));
    uint16_t address = pull(run);
    address |= pull(run) << 8;
    PC = address;
}

static void return_subroutine(execution *run)
{
    read_bus(run, PC);
    idle(run);
    uint16_t address = pull(run);
    address |= pull(run) << 8;
    PC = address;
}

static void stop(execution *run)
{
    run->cpu->stopped = true;
    read_bus(run, PC);
    idle(run);
}

static void test_set_bits_absolute(execution *run, bool set)
{
    uint16_t address = fetch(run);
    address |= fetch(run) << 8;
    uint8_t data = read_bus(run, address);
    ZF = (A - data) == 0;
    NF = (A - data) & 0x80;
    read_bus(run, address);
    write_bus(run, address, set ? data | A : data & ~A);
}

static void transfer(execution *run, uint8_t *from, uint8_t *to)
{
    read_bus(run, PC);
    *to = *from;
    if (to == &S) return;
    ZF = *to == 0;
    NF = *to & 0x80;
}

static void wait(execution *run)
{
    run->cpu->sleeping = true;
    read_bus(run, PC);
    idle(run);
}

/* The first six accumulator ALU rows share an encoding. CMP uses the
 * same read cycles as the other row operations with an idle instead of
 * writing a memory destination. */
static bool alu_family(execution *run, uint8_t opcode)
{
    static const binary_alu alu[] = {alu_or, alu_and, alu_eor, alu_cmp, alu_adc, alu_sbc};
    unsigned family = opcode >> 5;
    if (family >= sizeof(alu) / sizeof(*alu))
        return false;
    binary_alu op = alu[family];
    bool compare = op == alu_cmp;
    switch (opcode & 31u) {
    case 0x04: read_operand(run, op, &A, DIRECT, 0); break;
    case 0x05: read_operand(run, op, &A, ABSOLUTE, 0); break;
    case 0x06: read_operand(run, op, &A, INDIRECT_X, 0); break;
    case 0x07: read_operand(run, op, &A, INDIRECT_DP_X, X); break;
    case 0x08: read_operand(run, op, &A, IMMEDIATE, 0); break;
    case 0x14: read_operand(run, op, &A, DIRECT_INDEXED, X); break;
    case 0x15: read_operand(run, op, &A, ABSOLUTE_INDEXED, X); break;
    case 0x16: read_operand(run, op, &A, ABSOLUTE_INDEXED, Y); break;
    case 0x17: read_operand(run, op, &A, INDIRECT_DP_Y, Y); break;
    case 0x09:
        if (compare)
            direct_direct_compare(run, op);
        else
            direct_direct_modify(run, op);
        break;
    case 0x18:
        if (compare)
            direct_immediate_compare(run, op);
        else
            direct_immediate_modify(run, op);
        break;
    case 0x19:
        if (compare)
            compare_indirect_xy(run, op);
        else
            modify_indirect_xy(run, op);
        break;
    default: return false;
    }
    return true;
}

void spc700_step(spc700_state *cpu, spc700_bus bus, void *context)
{
    execution storage = {.cpu = cpu, .bus = bus, .context = context};
    execution *run = &storage;
    if (cpu->stopped || cpu->sleeping) {
        read_bus(run, PC);
        idle(run);
        return;
    }
    unpack(run, cpu->psw);
    uint8_t opcode = fetch(run);
    unsigned low = opcode & 15u;
    if (low == 1) {
        call_table(run, opcode >> 4);
    } else if (low == 2 || low == 3) {
        bool set = (opcode & 0x10) == 0;
        if (low == 2)
            absolute_bit_set(run, opcode >> 5, set);
        else
            branch_bit(run, opcode >> 5, set);
    } else if (!alu_family(run, opcode)) {
        switch (opcode) {
        case 0x00: read_bus(run, PC); break;
        case 0x0a: absolute_bit_modify(run, 0); break;
        case 0x0b: modify_operand(run, alu_asl, DIRECT, 0); break;
        case 0x0c: modify_operand(run, alu_asl, ABSOLUTE, 0); break;
        case 0x0d: push_register(run, pack(run)); break;
        case 0x0e: test_set_bits_absolute(run, true); break;
        case 0x0f: software_interrupt(run); break;
        case 0x10: branch(run, NF == 0); break;
        case 0x1a: direct_modify_word(run, -1); break;
        case 0x1b: modify_operand(run, alu_asl, DIRECT_INDEXED, X); break;
        case 0x1c: implied_modify(run, alu_asl, &A); break;
        case 0x1d: implied_modify(run, alu_dec, &X); break;
        case 0x1e: read_operand(run, alu_cmp, &X, ABSOLUTE, 0); break;
        case 0x1f: jump_indirect_x(run); break;
        case 0x20: flag_set(run, &PF, false); break;
        case 0x2a: absolute_bit_modify(run, 1); break;
        case 0x2b: modify_operand(run, alu_rol, DIRECT, 0); break;
        case 0x2c: modify_operand(run, alu_rol, ABSOLUTE, 0); break;
        case 0x2d: push_register(run, A); break;
        case 0x2e: branch_not_direct(run); break;
        case 0x2f: branch(run, true); break;
        case 0x30: branch(run, NF == 1); break;
        case 0x3a: direct_modify_word(run, +1); break;
        case 0x3b: modify_operand(run, alu_rol, DIRECT_INDEXED, X); break;
        case 0x3c: implied_modify(run, alu_rol, &A); break;
        case 0x3d: implied_modify(run, alu_inc, &X); break;
        case 0x3e: read_operand(run, alu_cmp, &X, DIRECT, 0); break;
        case 0x3f: call_absolute(run); break;
        case 0x40: flag_set(run, &PF, true); break;
        case 0x4a: absolute_bit_modify(run, 2); break;
        case 0x4b: modify_operand(run, alu_lsr, DIRECT, 0); break;
        case 0x4c: modify_operand(run, alu_lsr, ABSOLUTE, 0); break;
        case 0x4d: push_register(run, X); break;
        case 0x4e: test_set_bits_absolute(run, false); break;
        case 0x4f: call_page(run); break;
        case 0x50: branch(run, VF == 0); break;
        case 0x5a: direct_compare_word(run, alu_cpw); break;
        case 0x5b: modify_operand(run, alu_lsr, DIRECT_INDEXED, X); break;
        case 0x5c: implied_modify(run, alu_lsr, &A); break;
        case 0x5d: transfer(run, &A, &X); break;
        case 0x5e: read_operand(run, alu_cmp, &Y, ABSOLUTE, 0); break;
        case 0x5f: jump_absolute(run); break;
        case 0x60: flag_set(run, &CF, false); break;
        case 0x6a: absolute_bit_modify(run, 3); break;
        case 0x6b: modify_operand(run, alu_ror, DIRECT, 0); break;
        case 0x6c: modify_operand(run, alu_ror, ABSOLUTE, 0); break;
        case 0x6d: push_register(run, Y); break;
        case 0x6e: branch_not_direct_decrement(run); break;
        case 0x6f: return_subroutine(run); break;
        case 0x70: branch(run, VF == 1); break;
        case 0x7a: direct_read_word(run, alu_adw); break;
        case 0x7b: modify_operand(run, alu_ror, DIRECT_INDEXED, X); break;
        case 0x7c: implied_modify(run, alu_ror, &A); break;
        case 0x7d: transfer(run, &X, &A); break;
        case 0x7e: read_operand(run, alu_cmp, &Y, DIRECT, 0); break;
        case 0x7f: return_interrupt(run); break;
        case 0x80: flag_set(run, &CF, true); break;
        case 0x8a: absolute_bit_modify(run, 4); break;
        case 0x8b: modify_operand(run, alu_dec, DIRECT, 0); break;
        case 0x8c: modify_operand(run, alu_dec, ABSOLUTE, 0); break;
        case 0x8d: read_operand(run, alu_ld, &Y, IMMEDIATE, 0); break;
        case 0x8e: pull_p(run); break;
        case 0x8f: direct_immediate_write(run); break;
        case 0x90: branch(run, CF == 0); break;
        case 0x9a: direct_read_word(run, alu_sbw); break;
        case 0x9b: modify_operand(run, alu_dec, DIRECT_INDEXED, X); break;
        case 0x9c: implied_modify(run, alu_dec, &A); break;
        case 0x9d: transfer(run, &S, &X); break;
        case 0x9e: divide(run); break;
        case 0x9f: exchange_nibble(run); break;
        case 0xa0: flag_set(run, &IF, true); break;
        case 0xaa: absolute_bit_modify(run, 5); break;
        case 0xab: modify_operand(run, alu_inc, DIRECT, 0); break;
        case 0xac: modify_operand(run, alu_inc, ABSOLUTE, 0); break;
        case 0xad: read_operand(run, alu_cmp, &Y, IMMEDIATE, 0); break;
        case 0xae: pull_register(run, &A); break;
        case 0xaf: write_x_and_increment(run, A); break;
        case 0xb0: branch(run, CF == 1); break;
        case 0xba: direct_read_word(run, alu_ldw); break;
        case 0xbb: modify_operand(run, alu_inc, DIRECT_INDEXED, X); break;
        case 0xbc: implied_modify(run, alu_inc, &A); break;
        case 0xbd: transfer(run, &X, &S); break;
        case 0xbe: decimal_adjust_sub(run); break;
        case 0xbf: read_x_and_increment(run, &A); break;
        case 0xc0: flag_set(run, &IF, false); break;
        case 0xc4: write_operand(run, A, DIRECT, 0); break;
        case 0xc5: write_operand(run, A, ABSOLUTE, 0); break;
        case 0xc6: write_operand(run, A, INDIRECT_X, 0); break;
        case 0xc7: write_operand(run, A, INDIRECT_DP_X, X); break;
        case 0xc8: read_operand(run, alu_cmp, &X, IMMEDIATE, 0); break;
        case 0xc9: write_operand(run, X, ABSOLUTE, 0); break;
        case 0xca: absolute_bit_modify(run, 6); break;
        case 0xcb: write_operand(run, Y, DIRECT, 0); break;
        case 0xcc: write_operand(run, Y, ABSOLUTE, 0); break;
        case 0xcd: read_operand(run, alu_ld, &X, IMMEDIATE, 0); break;
        case 0xce: pull_register(run, &X); break;
        case 0xcf: multiply(run); break;
        case 0xd0: branch(run, ZF == 0); break;
        case 0xd4: write_operand(run, A, DIRECT_INDEXED, X); break;
        case 0xd5: write_operand(run, A, ABSOLUTE_INDEXED, X); break;
        case 0xd6: write_operand(run, A, ABSOLUTE_INDEXED, Y); break;
        case 0xd7: write_operand(run, A, INDIRECT_DP_Y, Y); break;
        case 0xd8: write_operand(run, X, DIRECT, 0); break;
        case 0xd9: write_operand(run, X, DIRECT_INDEXED, Y); break;
        case 0xda: direct_write_word(run); break;
        case 0xdb: write_operand(run, Y, DIRECT_INDEXED, X); break;
        case 0xdc: implied_modify(run, alu_dec, &Y); break;
        case 0xdd: transfer(run, &Y, &A); break;
        case 0xde: branch_not_direct_indexed(run, &X); break;
        case 0xdf: decimal_adjust_add(run); break;
        case 0xe0: overflow_clear(run); break;
        case 0xe4: read_operand(run, alu_ld, &A, DIRECT, 0); break;
        case 0xe5: read_operand(run, alu_ld, &A, ABSOLUTE, 0); break;
        case 0xe6: read_operand(run, alu_ld, &A, INDIRECT_X, 0); break;
        case 0xe7: read_operand(run, alu_ld, &A, INDIRECT_DP_X, X); break;
        case 0xe8: read_operand(run, alu_ld, &A, IMMEDIATE, 0); break;
        case 0xe9: read_operand(run, alu_ld, &X, ABSOLUTE, 0); break;
        case 0xea: absolute_bit_modify(run, 7); break;
        case 0xeb: read_operand(run, alu_ld, &Y, DIRECT, 0); break;
        case 0xec: read_operand(run, alu_ld, &Y, ABSOLUTE, 0); break;
        case 0xed: complement_carry(run); break;
        case 0xee: pull_register(run, &Y); break;
        case 0xef: wait(run); break;
        case 0xf0: branch(run, ZF == 1); break;
        case 0xf4: read_operand(run, alu_ld, &A, DIRECT_INDEXED, X); break;
        case 0xf5: read_operand(run, alu_ld, &A, ABSOLUTE_INDEXED, X); break;
        case 0xf6: read_operand(run, alu_ld, &A, ABSOLUTE_INDEXED, Y); break;
        case 0xf7: read_operand(run, alu_ld, &A, INDIRECT_DP_Y, Y); break;
        case 0xf8: read_operand(run, alu_ld, &X, DIRECT, 0); break;
        case 0xf9: read_operand(run, alu_ld, &X, DIRECT_INDEXED, Y); break;
        case 0xfa: direct_direct_write(run); break;
        case 0xfb: read_operand(run, alu_ld, &Y, DIRECT_INDEXED, X); break;
        case 0xfc: implied_modify(run, alu_inc, &Y); break;
        case 0xfd: transfer(run, &A, &Y); break;
        case 0xfe: branch_not_ydecrement(run); break;
        case 0xff: stop(run); break;
        }
    }
    cpu->psw = pack(run);
}

void spc700_reset(spc700_state *cpu, uint16_t entry)
{
    *cpu = (spc700_state){.pc = entry, .sp = 0xef, .psw = 0x02};
}
