/* Addressing and cycle rules adapted from ares's WDC65816 core:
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
#include "cpu65816.h"

typedef struct {
    cpu65816_state *cpu;
    cpu65816_bus bus;
    void *context;
    uint32_t address;
    unsigned signals_previous, signals_current;
    bool irq_enabled;
} execution;

enum { SIGNAL_IRQ = 1, SIGNAL_NMI = 2 };

static unsigned interrupt_signals(const execution *run)
{
    return (run->cpu->irq && run->irq_enabled ? SIGNAL_IRQ : 0u) |
           (run->cpu->nmi_edge ? SIGNAL_NMI : 0u);
}

static uint8_t cycle(execution *run, cpu65816_cycle kind, uint32_t address, uint8_t data)
{
    run->address = address & 0xffffffu;
    uint8_t result = run->bus(run->context, kind, run->address, data);
    run->signals_previous = run->signals_current;
    run->signals_current = interrupt_signals(run);
    return result;
}

static uint32_t program_address(const cpu65816_state *cpu)
{
    return ((uint32_t)cpu->pbr << 16) | cpu->pc;
}

static void program_idle(execution *run)
{
    cycle(run, CPU65816_IDLE, program_address(run->cpu), 0);
}

static void implied_cycle(execution *run)
{
    cpu65816_cycle kind = run->signals_current ? CPU65816_OPCODE : CPU65816_IDLE;
    cycle(run, kind, program_address(run->cpu), 0);
}

static uint8_t fetch(execution *run, cpu65816_cycle kind)
{
    cpu65816_state *cpu = run->cpu;
    uint32_t address = program_address(cpu);
    ++cpu->pc;
    return cycle(run, kind, address, 0);
}

static uint8_t operand(execution *run)
{
    return fetch(run, CPU65816_OPERAND);
}

static uint16_t word_operand(execution *run)
{
    uint8_t lo = operand(run);
    return (uint16_t)(lo | ((unsigned)operand(run) << 8));
}

static uint8_t read_data(execution *run, uint32_t address)
{
    return cycle(run, CPU65816_READ, address, 0);
}

static void idle(execution *run)
{
    cycle(run, CPU65816_IDLE, run->address, 0);
}

static uint16_t direct(const cpu65816_state *cpu, unsigned offset)
{
    if (cpu->e && (uint8_t)cpu->d == 0)
        return cpu->d | (uint8_t)offset;
    return (uint16_t)(cpu->d + offset);
}

static uint16_t read_pointer(execution *run, uint16_t lo_address, uint16_t hi_address)
{
    uint8_t lo = read_data(run, lo_address);
    return (uint16_t)(lo | ((unsigned)read_data(run, hi_address) << 8));
}

static void index_cycle(execution *run, uint16_t base, uint16_t index, bool writing)
{
    if (writing || !(run->cpu->p & CPU65816_X) ||
        (base >> 8) != ((uint16_t)(base + index) >> 8)) {
        /* The low-byte sum appears before the CPU adds the high byte and carry. */
        uint32_t bank = (uint32_t)run->cpu->dbr << 16;
        uint32_t partial = (base & 0xff00u) | (uint8_t)(base + index);
        cycle(run, CPU65816_IDLE, bank | partial, 0);
    }
}

enum address_mode {
    IMMEDIATE, INDIRECT_X, STACK, DIRECT, INDIRECT_LONG, ABSOLUTE, LONG,
    INDIRECT_Y, INDIRECT, STACK_Y, DIRECT_X, INDIRECT_LONG_Y,
    ABSOLUTE_Y, ABSOLUTE_X, LONG_X, DIRECT_Y, ACCUMULATOR
};

typedef struct {
    uint32_t lo, hi;
} byte_addresses;

static byte_addresses data_addresses(execution *run, enum address_mode mode, bool writing)
{
    const cpu65816_state *cpu = run->cpu;
    uint32_t bank = (uint32_t)cpu->dbr << 16;
    uint32_t address;
    uint16_t base;

    switch (mode) {
    case ABSOLUTE:
    case ABSOLUTE_X:
    case ABSOLUTE_Y: {
        base = word_operand(run);
        uint16_t index = mode == ABSOLUTE_X ? cpu->x : cpu->y;
        if (mode == ABSOLUTE)
            index = 0;
        else
            index_cycle(run, base, index, writing);
        address = bank + base + index;
        break;
    }
    case LONG:
    case LONG_X:
        address = word_operand(run);
        address |= (uint32_t)operand(run) << 16;
        if (mode == LONG_X)
            address += cpu->x;
        break;
    case STACK:
    case STACK_Y:
        base = (uint16_t)(cpu->s + operand(run));
        idle(run);
        if (mode == STACK)
            return (byte_addresses){base, (uint16_t)(base + 1)};
        base = read_pointer(run, base, (uint16_t)(base + 1));
        idle(run);
        address = bank + base + cpu->y;
        break;
    default: {
        unsigned offset = operand(run);
        if ((uint8_t)cpu->d)
            idle(run);
        if (mode == DIRECT_X || mode == DIRECT_Y || mode == INDIRECT_X) {
            idle(run);
            offset += mode == DIRECT_Y ? cpu->y : cpu->x;
        }
        if (mode == DIRECT || mode == DIRECT_X || mode == DIRECT_Y)
            return (byte_addresses){direct(cpu, offset), direct(cpu, offset + 1)};
        if (mode == INDIRECT_LONG || mode == INDIRECT_LONG_Y) {
            base = (uint16_t)(cpu->d + offset);
            address = read_pointer(run, base, (uint16_t)(base + 1));
            address |= (uint32_t)read_data(run, (uint16_t)(base + 2)) << 16;
            if (mode == INDIRECT_LONG_Y)
                address += cpu->y;
            break;
        }
        uint16_t pointer = direct(cpu, offset);
        uint16_t next = direct(cpu, offset + 1);
        if (mode == INDIRECT_X && cpu->e && cpu->wrap_indirect_x)
            next = (uint16_t)((pointer & 0xff00u) | (uint8_t)(pointer + 1));
        base = read_pointer(run, pointer, next);
        address = bank + base;
        if (mode == INDIRECT_Y) {
            index_cycle(run, base, cpu->y, writing);
            address += cpu->y;
        }
        break;
    }
    }
    return (byte_addresses){address, address + 1};
}

enum operation {
    SPECIAL, ORA, AND, EOR, ADC, STA, LDA, CMP, SBC, BIT,
    STX, STY, STZ, LDX, LDY, CPX, CPY,
    ASL, ROL, LSR, ROR, INC, DEC, TSB, TRB
};

typedef struct {
    uint8_t operation, mode;
} instruction;

/* Operand shape and ALU action are independent. The regular accumulator
 * rows share an encoding; the irregular rows describe each operand once. */
#define OP(code, op, mode) [code] = {op, mode}
#define FAMILY(base, op) \
    OP(base+0x01, op, INDIRECT_X), OP(base+0x03, op, STACK), \
    OP(base+0x05, op, DIRECT), OP(base+0x07, op, INDIRECT_LONG), \
    OP(base+0x0d, op, ABSOLUTE), OP(base+0x0f, op, LONG), \
    OP(base+0x11, op, INDIRECT_Y), OP(base+0x12, op, INDIRECT), \
    OP(base+0x13, op, STACK_Y), OP(base+0x15, op, DIRECT_X), \
    OP(base+0x17, op, INDIRECT_LONG_Y), OP(base+0x19, op, ABSOLUTE_Y), \
    OP(base+0x1d, op, ABSOLUTE_X), OP(base+0x1f, op, LONG_X)
#define SHIFT(base, op) \
    OP(base+0x06, op, DIRECT), OP(base+0x0a, op, ACCUMULATOR), \
    OP(base+0x0e, op, ABSOLUTE), OP(base+0x16, op, DIRECT_X), \
    OP(base+0x1e, op, ABSOLUTE_X)

static const instruction instructions[256] = {
    FAMILY(0x00, ORA), OP(0x09, ORA, IMMEDIATE),
    FAMILY(0x20, AND), OP(0x29, AND, IMMEDIATE),
    FAMILY(0x40, EOR), OP(0x49, EOR, IMMEDIATE),
    FAMILY(0x60, ADC), OP(0x69, ADC, IMMEDIATE),
    FAMILY(0x80, STA),
    FAMILY(0xa0, LDA), OP(0xa9, LDA, IMMEDIATE),
    FAMILY(0xc0, CMP), OP(0xc9, CMP, IMMEDIATE),
    FAMILY(0xe0, SBC), OP(0xe9, SBC, IMMEDIATE),

    SHIFT(0x00, ASL), SHIFT(0x20, ROL), SHIFT(0x40, LSR), SHIFT(0x60, ROR),
    OP(0x1a, INC, ACCUMULATOR), OP(0x3a, DEC, ACCUMULATOR),
    OP(0xc6, DEC, DIRECT), OP(0xce, DEC, ABSOLUTE),
    OP(0xd6, DEC, DIRECT_X), OP(0xde, DEC, ABSOLUTE_X),
    OP(0xe6, INC, DIRECT), OP(0xee, INC, ABSOLUTE),
    OP(0xf6, INC, DIRECT_X), OP(0xfe, INC, ABSOLUTE_X),

    OP(0x04, TSB, DIRECT), OP(0x0c, TSB, ABSOLUTE),
    OP(0x14, TRB, DIRECT), OP(0x1c, TRB, ABSOLUTE),
    OP(0x24, BIT, DIRECT), OP(0x2c, BIT, ABSOLUTE),
    OP(0x34, BIT, DIRECT_X), OP(0x3c, BIT, ABSOLUTE_X), OP(0x89, BIT, IMMEDIATE),

    OP(0x64, STZ, DIRECT), OP(0x74, STZ, DIRECT_X),
    OP(0x9c, STZ, ABSOLUTE), OP(0x9e, STZ, ABSOLUTE_X),
    OP(0x84, STY, DIRECT), OP(0x8c, STY, ABSOLUTE), OP(0x94, STY, DIRECT_X),
    OP(0x86, STX, DIRECT), OP(0x8e, STX, ABSOLUTE), OP(0x96, STX, DIRECT_Y),
    OP(0xa0, LDY, IMMEDIATE), OP(0xa4, LDY, DIRECT), OP(0xac, LDY, ABSOLUTE),
    OP(0xb4, LDY, DIRECT_X), OP(0xbc, LDY, ABSOLUTE_X),
    OP(0xa2, LDX, IMMEDIATE), OP(0xa6, LDX, DIRECT), OP(0xae, LDX, ABSOLUTE),
    OP(0xb6, LDX, DIRECT_Y), OP(0xbe, LDX, ABSOLUTE_Y),
    OP(0xc0, CPY, IMMEDIATE), OP(0xc4, CPY, DIRECT), OP(0xcc, CPY, ABSOLUTE),
    OP(0xe0, CPX, IMMEDIATE), OP(0xe4, CPX, DIRECT), OP(0xec, CPX, ABSOLUTE)
};

#undef SHIFT
#undef FAMILY
#undef OP

static void set_flag(cpu65816_state *cpu, uint8_t flag, bool set)
{
    cpu->p = set ? (uint8_t)(cpu->p | flag) : (uint8_t)(cpu->p & ~flag);
}

static void nz(cpu65816_state *cpu, unsigned value, unsigned mask)
{
    set_flag(cpu, CPU65816_N, (value & ((mask + 1) >> 1)) != 0);
    set_flag(cpu, CPU65816_Z, (value & mask) == 0);
}

static void put_accumulator(cpu65816_state *cpu, unsigned value, unsigned mask)
{
    cpu->a = (uint16_t)((cpu->a & ~mask) | (value & mask));
}

static unsigned add_sub(cpu65816_state *cpu, unsigned lhs, unsigned rhs,
                        unsigned mask, bool subtract)
{
    unsigned sign = (mask + 1) >> 1;
    unsigned carry = (cpu->p & CPU65816_C) != 0;
    unsigned input = subtract ? rhs ^ mask : rhs;
    unsigned result = lhs + input + carry;
    unsigned overflow_sum = result;
    if (cpu->p & CPU65816_D) {
        result = 0;
        /* The correction carries one bit into the next digit. Compute V
         * from the high digit before correcting it, with decimal carry in. */
        for (unsigned shift = 0; (mask >> shift) != 0; shift += 4) {
            unsigned sum = ((lhs >> shift) & 15u) + ((input >> shift) & 15u) + carry;
            overflow_sum = sum << shift;
            if (subtract && sum < 16)
                sum -= 6;
            if (!subtract && sum > 9)
                sum += 6;
            carry = subtract ? overflow_sum >= (16u << shift) : sum >= 16;
            result |= (sum & 15u) << shift;
        }
    } else {
        carry = result > mask;
    }
    set_flag(cpu, CPU65816_V, ((lhs ^ overflow_sum) & ~(lhs ^ input) & sign) != 0);
    set_flag(cpu, CPU65816_C, carry != 0);
    return result & mask;
}

static unsigned modify(cpu65816_state *cpu, enum operation op, unsigned value, unsigned mask)
{
    unsigned carry = (cpu->p & CPU65816_C) != 0;
    switch (op) {
    case ASL: case ROL:
        set_flag(cpu, CPU65816_C, (value & ((mask + 1) >> 1)) != 0);
        value = (value << 1) | (op == ROL ? carry : 0);
        break;
    case LSR: case ROR:
        set_flag(cpu, CPU65816_C, (value & 1u) != 0);
        value = (value >> 1) | (op == ROR ? carry * ((mask + 1) >> 1) : 0);
        break;
    case INC: ++value; break;
    case DEC: --value; break;
    case TSB: case TRB:
        set_flag(cpu, CPU65816_Z, (cpu->a & value & mask) == 0);
        return (op == TSB ? value | cpu->a : value & ~(unsigned)cpu->a) & mask;
    default:
        break;
    }
    nz(cpu, value, mask);
    return value & mask;
}

static inline void execute_data(execution *run, instruction ins, unsigned width_flags)
{
    cpu65816_state *cpu = run->cpu;
    enum operation op = (enum operation)ins.operation;
    enum address_mode mode = (enum address_mode)ins.mode;
    bool index = op >= STX && op <= CPY && op != STZ;
    bool byte = (width_flags & (index ? CPU65816_X : CPU65816_M)) != 0;
    unsigned mask = byte ? 0xffu : 0xffffu;
    unsigned acc = cpu->a & mask;
    if (mode == ACCUMULATOR) {
        implied_cycle(run);
        put_accumulator(cpu, modify(cpu, op, acc, mask), mask);
        return;
    }

    bool store = op == STA || op == STX || op == STY || op == STZ;
    bool rmw = op >= ASL;
    byte_addresses data = {0, 0};
    unsigned value;
    if (mode == IMMEDIATE) {
        value = byte ? operand(run) : word_operand(run);
    } else {
        data = data_addresses(run, mode, store || rmw);
        if (store) {
            value = op == STA ? acc : op == STX ? cpu->x : op == STY ? cpu->y : 0;
            cycle(run, CPU65816_WRITE, data.lo, (uint8_t)value);
            if (!byte)
                cycle(run, CPU65816_WRITE, data.hi, (uint8_t)(value >> 8));
            return;
        }
        cpu65816_cycle access = rmw ? CPU65816_LOCK_READ : CPU65816_READ;
        value = cycle(run, access, data.lo, 0);
        if (!byte)
            value |= (unsigned)cycle(run, access, data.hi, 0) << 8;
    }

    if (rmw) {
        if (cpu->e)
            cycle(run, CPU65816_DUMMY_WRITE, data.lo, (uint8_t)value);
        else
            cycle(run, CPU65816_LOCK_IDLE, run->address, 0);
        value = modify(cpu, op, value, mask);
        if (!byte)
            cycle(run, CPU65816_LOCK_WRITE, data.hi, (uint8_t)(value >> 8));
        cycle(run, CPU65816_LOCK_WRITE, data.lo, (uint8_t)value);
        return;
    }

    switch (op) {
    case ORA: value |= acc; break;
    case AND: value &= acc; break;
    case EOR: value ^= acc; break;
    case ADC: case SBC: value = add_sub(cpu, acc, value, mask, op == SBC); break;
    case LDA: break;
    case LDX: case LDY:
        if (op == LDX)
            cpu->x = (uint16_t)value;
        else
            cpu->y = (uint16_t)value;
        nz(cpu, value, mask);
        return;
    case CMP: case CPX: case CPY: {
        unsigned lhs = op == CPX ? cpu->x : op == CPY ? cpu->y : acc;
        set_flag(cpu, CPU65816_C, lhs >= value);
        nz(cpu, lhs - value, mask);
        return;
    }
    case BIT:
        set_flag(cpu, CPU65816_Z, (acc & value) == 0);
        if (mode != IMMEDIATE) {
            set_flag(cpu, CPU65816_N, (value & ((mask + 1) >> 1)) != 0);
            set_flag(cpu, CPU65816_V, (value & ((mask + 1) >> 2)) != 0);
        }
        return;
    default:
        return;
    }
    put_accumulator(cpu, value, mask);
    nz(cpu, value, mask);
}
static uint16_t stack_offset(const cpu65816_state *cpu, int delta, bool full)
{
    /* Some 65816 stack operations carry across the page even in emulation
     * mode. Their callers restore page one after the last stack access. */
    uint16_t next = (uint16_t)(cpu->s + delta);
    return cpu->e && !full ? (uint16_t)(0x100u | (uint8_t)next) : next;
}

static void push(execution *run, uint8_t value, bool full)
{
    cycle(run, CPU65816_WRITE, run->cpu->s, value);
    run->cpu->s = stack_offset(run->cpu, -1, full);
}

static uint8_t pull(execution *run, bool full)
{
    run->cpu->s = stack_offset(run->cpu, 1, full);
    return read_data(run, run->cpu->s);
}

static void push_word(execution *run, uint16_t value, bool full)
{
    push(run, (uint8_t)(value >> 8), full);
    push(run, (uint8_t)value, full);
}

static uint16_t pull_word(execution *run, bool full)
{
    uint8_t lo = pull(run, full);
    return (uint16_t)(lo | ((unsigned)pull(run, full) << 8));
}

static void stack_page(cpu65816_state *cpu)
{
    if (cpu->e)
        cpu->s = (uint16_t)(0x100u | (uint8_t)cpu->s);
}

static void widths(cpu65816_state *cpu)
{
    if (cpu->e)
        cpu->p |= CPU65816_X | CPU65816_M;
    if (cpu->p & CPU65816_X) {
        cpu->x = (uint8_t)cpu->x;
        cpu->y = (uint8_t)cpu->y;
    }
    stack_page(cpu);
}

static void load_vector(execution *run, uint16_t vector)
{
    uint8_t lo = cycle(run, CPU65816_VECTOR, vector, 0);
    uint8_t hi = cycle(run, CPU65816_VECTOR, vector + 1u, 0);
    run->cpu->pc = (uint16_t)(lo | ((unsigned)hi << 8));
    run->cpu->pbr = 0;
}

static void interrupt_entry(execution *run, uint16_t native, uint16_t emulation, bool software)
{
    cpu65816_state *cpu = run->cpu;
    if (software) {
        operand(run);
    } else {
        cycle(run, CPU65816_OPCODE, program_address(cpu), 0);
        program_idle(run);
    }
    if (!cpu->e)
        push(run, cpu->pbr, false);
    push_word(run, cpu->pc, false);
    uint8_t status = cpu->p;
    if (cpu->e && !software)
        status &= (uint8_t)~CPU65816_X;
    push(run, status, false);
    cpu->p = (uint8_t)((cpu->p | CPU65816_I) & ~CPU65816_D);
    run->irq_enabled = false;
    load_vector(run, cpu->e ? emulation : native);
}

static void branch(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    static const uint8_t flags[] = {CPU65816_N, CPU65816_V, CPU65816_C, CPU65816_Z};
    int displacement = (int)(operand(run) ^ 0x80u) - 0x80;
    bool taken = opcode == 0x80 ||
                 ((cpu->p & flags[opcode >> 6]) != 0) == ((opcode & 0x20) != 0);
    if (taken) {
        uint16_t target = (uint16_t)(cpu->pc + displacement);
        idle(run);
        if (cpu->e && (target >> 8) != (cpu->pc >> 8))
            idle(run);
        cpu->pc = target;
    }
}

static void transfer(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    unsigned xmask = cpu->p & CPU65816_X ? 0xffu : 0xffffu;
    unsigned amask = cpu->p & CPU65816_M ? 0xffu : 0xffffu;
    implied_cycle(run);
    switch (opcode) {
    case 0x1b: cpu->s = cpu->a; stack_page(cpu); break;     /* TCS */
    case 0x3b: cpu->a = cpu->s; nz(cpu, cpu->a, 0xffffu); break;
    case 0x5b: cpu->d = cpu->a; nz(cpu, cpu->d, 0xffffu); break;
    case 0x7b: cpu->a = cpu->d; nz(cpu, cpu->a, 0xffffu); break;
    case 0x8a: put_accumulator(cpu, cpu->x, amask); nz(cpu, cpu->a, amask); break;
    case 0x98: put_accumulator(cpu, cpu->y, amask); nz(cpu, cpu->a, amask); break;
    case 0x9a:                                            /* TXS */
        cpu->s = cpu->x;
        stack_page(cpu);
        break;
    case 0x9b: cpu->y = cpu->x; nz(cpu, cpu->y, xmask); break;
    case 0xa8: cpu->y = (uint16_t)(cpu->a & xmask); nz(cpu, cpu->y, xmask); break;
    case 0xaa: cpu->x = (uint16_t)(cpu->a & xmask); nz(cpu, cpu->x, xmask); break;
    case 0xba: cpu->x = (uint16_t)(cpu->s & xmask); nz(cpu, cpu->x, xmask); break;
    case 0xbb: cpu->x = cpu->y; nz(cpu, cpu->x, xmask); break;
    }
}

static void stack_register(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    bool index = opcode == 0x5a || opcode == 0x7a || opcode == 0xda || opcode == 0xfa;
    bool byte = (cpu->p & (index ? CPU65816_X : CPU65816_M)) != 0;
    unsigned mask = byte ? 0xffu : 0xffffu;
    program_idle(run);
    switch (opcode) {
    case 0x08: push(run, cpu->p, false); break;
    case 0x0b: push_word(run, cpu->d, true); stack_page(cpu); break;
    case 0x4b: push(run, cpu->pbr, false); break;
    case 0x8b: push(run, cpu->dbr, true); stack_page(cpu); break;
    case 0x48: case 0x5a: case 0xda: {
        uint16_t value = opcode == 0x48 ? cpu->a : opcode == 0x5a ? cpu->y : cpu->x;
        if (byte)
            push(run, (uint8_t)value, false);
        else
            push_word(run, value, false);
        break;
    }
    default:
        idle(run);
        switch (opcode) {
        case 0x28: cpu->p = pull(run, false); widths(cpu); break;
        case 0x2b:
            cpu->d = pull_word(run, true);
            stack_page(cpu);
            nz(cpu, cpu->d, 0xffffu);
            break;
        case 0xab:
            cpu->dbr = pull(run, true);
            stack_page(cpu);
            nz(cpu, cpu->dbr, 0xffu);
            break;
        default: {
            unsigned value = byte ? pull(run, false) : pull_word(run, false);
            if (opcode == 0x68)
                put_accumulator(cpu, value, mask);
            else if (opcode == 0x7a)
                cpu->y = (uint16_t)value;
            else
                cpu->x = (uint16_t)value;
            nz(cpu, value, mask);
            break;
        }
        }
        break;
    }
}


static uint16_t jump_pointer(execution *run, uint16_t address, uint32_t bank)
{
    uint8_t lo = read_data(run, bank | address);
    uint8_t hi = read_data(run, bank | (uint16_t)(address + 1));
    return (uint16_t)(lo | ((unsigned)hi << 8));
}

static void jump(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    uint16_t target;

    if (opcode == 0xfc) {                         /* JSR (abs,X) */
        uint8_t lo = operand(run);
        push_word(run, cpu->pc, true);
        target = (uint16_t)(lo | ((unsigned)operand(run) << 8));
        stack_page(cpu);
    } else {
        target = word_operand(run);
    }

    switch (opcode) {
    case 0x20:                                    /* JSR abs */
        idle(run);
        push_word(run, (uint16_t)(cpu->pc - 1), false);
        break;
    case 0x22: {                                  /* JSL */
        push(run, cpu->pbr, true);
        idle(run);
        uint8_t bank = operand(run);
        push_word(run, (uint16_t)(cpu->pc - 1), true);
        stack_page(cpu);
        cpu->pbr = bank;
        break;
    }
    case 0x5c: cpu->pbr = operand(run); break;     /* JML abs */
    case 0x6c: case 0xdc: {                       /* JMP (abs), JML [abs] */
        uint16_t pointer = target;
        target = jump_pointer(run, pointer, 0);
        if (opcode == 0xdc)
            cpu->pbr = read_data(run, (uint16_t)(pointer + 2));
        break;
    }
    case 0x7c: case 0xfc:
        idle(run);
        target = jump_pointer(run, (uint16_t)(target + cpu->x), (uint32_t)cpu->pbr << 16);
        break;
    }
    cpu->pc = target;
}

static void return_from(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    program_idle(run);
    idle(run);
    bool long_return = opcode == 0x6b;
    bool interrupt = opcode == 0x40;
    uint8_t status = interrupt ? pull(run, false) : cpu->p;
    run->irq_enabled = !(status & CPU65816_I);
    uint16_t address = pull_word(run, long_return);
    if (long_return || (interrupt && !cpu->e))
        cpu->pbr = pull(run, long_return);
    if (opcode == 0x60)
        idle(run);
    cpu->pc = interrupt ? address : (uint16_t)(address + 1);
    cpu->p = status;
    widths(cpu);
}

static void push_address(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    uint16_t value;
    if (opcode == 0xd4) {                         /* PEI */
        uint16_t pointer = (uint16_t)(cpu->d + operand(run));
        if ((uint8_t)cpu->d)
            idle(run);
        value = jump_pointer(run, pointer, 0);
    } else {
        value = word_operand(run);
        if (opcode == 0x62) {                     /* PER */
            idle(run);
            value = (uint16_t)(cpu->pc + value);
        }
    }
    push_word(run, value, true);
    stack_page(cpu);
}

static void block_move(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    uint8_t dst = operand(run);
    uint8_t src = operand(run);
    cpu->dbr = dst;
    uint8_t value = read_data(run, ((uint32_t)src << 16) | cpu->x);
    cycle(run, CPU65816_WRITE, ((uint32_t)dst << 16) | cpu->y, value);
    idle(run);
    int delta = opcode == 0x54 ? 1 : -1;
    unsigned mask = cpu->p & CPU65816_X ? 0xffu : 0xffffu;
    cpu->x = (uint16_t)((cpu->x + delta) & (int)mask);
    cpu->y = (uint16_t)((cpu->y + delta) & (int)mask);
    idle(run);
    if (cpu->a-- != 0)
        cpu->pc = (uint16_t)(cpu->pc - 3);
}

static void execute_special(execution *run, uint8_t opcode)
{
    cpu65816_state *cpu = run->cpu;
    switch (opcode) {
    case 0x00: interrupt_entry(run, 0xffe6, 0xfffe, true); break;
    case 0x02: interrupt_entry(run, 0xffe4, 0xfff4, true); break;
    case 0x82: {                                 /* BRL */
        uint16_t displacement = word_operand(run);
        idle(run);
        cpu->pc = (uint16_t)(cpu->pc + displacement);
        break;
    }
    case 0x20: case 0x22: case 0x4c: case 0x5c: case 0x6c: case 0x7c: case 0xdc: case 0xfc:
        jump(run, opcode);
        break;
    case 0x40: case 0x60: case 0x6b:
        return_from(run, opcode);
        break;
    case 0x08: case 0x0b: case 0x28: case 0x2b: case 0x48: case 0x4b:
    case 0x5a: case 0x68: case 0x7a: case 0x8b: case 0xab: case 0xda: case 0xfa:
        stack_register(run, opcode);
        break;
    case 0x1b: case 0x3b: case 0x5b: case 0x7b: case 0x8a: case 0x98:
    case 0x9a: case 0x9b: case 0xa8: case 0xaa: case 0xba: case 0xbb:
        transfer(run, opcode);
        break;
    case 0x62: case 0xd4: case 0xf4:
        push_address(run, opcode);
        break;
    case 0x44: case 0x54:
        block_move(run, opcode);
        break;
    case 0x42:                                    /* WDM */
        program_idle(run);
        ++cpu->pc;
        break;
    case 0x18: case 0x38: case 0x58: case 0x78: case 0xb8: case 0xd8: case 0xf8: {
        static const uint8_t bits[] = {
            CPU65816_C, CPU65816_I, 0, CPU65816_D
        };
        uint8_t flag = opcode == 0xb8 ? CPU65816_V : bits[opcode >> 6];
        implied_cycle(run);
        set_flag(cpu, flag, (opcode & 0x20) != 0 && opcode != 0xb8);
        break;
    }
    case 0xc2: case 0xe2: {                       /* REP, SEP */
        uint8_t mask = operand(run);
        idle(run);
        cpu->p = opcode == 0xc2 ? (uint8_t)(cpu->p & ~mask) : (uint8_t)(cpu->p | mask);
        widths(cpu);
        break;
    }
    case 0x88: case 0xc8: case 0xca: case 0xe8: {
        implied_cycle(run);
        uint16_t *reg = opcode == 0xca || opcode == 0xe8 ? &cpu->x : &cpu->y;
        int delta = opcode == 0x88 || opcode == 0xca ? -1 : 1;
        unsigned mask = cpu->p & CPU65816_X ? 0xffu : 0xffffu;
        *reg = (uint16_t)((*reg + delta) & (int)mask);
        nz(cpu, *reg, mask);
        break;
    }
    case 0xeb:                                    /* XBA */
        program_idle(run);
        idle(run);
        cpu->a = (uint16_t)((cpu->a << 8) | (cpu->a >> 8));
        nz(cpu, cpu->a, 0xffu);
        break;
    case 0xfb: {                                  /* XCE */
        implied_cycle(run);
        bool emulation = cpu->e;
        cpu->e = (cpu->p & CPU65816_C) != 0;
        set_flag(cpu, CPU65816_C, emulation);
        widths(cpu);
        break;
    }
    case 0xcb: case 0xdb:
        program_idle(run);
        idle(run);
        cpu->waiting = opcode == 0xcb;
        cpu->stopped = opcode == 0xdb;
        cycle(run, CPU65816_HALT, 0, 0);
        break;
    case 0xea: implied_cycle(run); break;
    }
}

#ifndef CPU65816_BLOCKS_PART  /* a part of a game's blocks has them once, in its main file */
void cpu65816_set_irq(cpu65816_state *cpu, bool asserted)
{
    cpu->irq = asserted;
}

void cpu65816_set_nmi(cpu65816_state *cpu, bool asserted)
{
    if (asserted && !cpu->nmi)
        cpu->nmi_edge = true;
    cpu->nmi = asserted;
}

void cpu65816_reset(cpu65816_state *cpu, cpu65816_bus bus, void *context)
{
    execution run = {.cpu = cpu, .bus = bus, .context = context};
    cpu->e = true;
    cpu->p = (uint8_t)((cpu->p | CPU65816_I) & ~CPU65816_D);
    cpu->d = 0;
    cpu->dbr = 0;
    cpu->pbr = 0;
    cpu->waiting = cpu->stopped = cpu->irq_latched = cpu->nmi_latched = false;
    cpu->nmi_edge = false;
    widths(cpu);
    program_idle(&run);
    idle(&run);
    for (unsigned i = 0; i < 3; ++i) {
        cycle(&run, CPU65816_IDLE, cpu->s, 0);
        cpu->s = stack_offset(cpu, -1, false);
    }
    load_vector(&run, 0xfffc);
}
#endif

/* Keep the short-branch path in the interpreter loop. The other opcode
 * families can remain out of line. */
#if defined(_MSC_VER)
static __forceinline void execute_opcode(
#else
static inline __attribute__((always_inline)) void execute_opcode(
#endif
    execution *run, uint8_t opcode, instruction ins, unsigned width_flags)
{
    if ((opcode & 0x1f) == 0x10 || opcode == 0x80)
        branch(run, opcode);
    else if (ins.operation == SPECIAL)
        execute_special(run, opcode);
    else
        execute_data(run, ins, width_flags);
    /* Poll before the final clock. CLI/SEI/REP/SEP/PLP change I after
     * that poll, while RTI supplies the restored I during its pulls. */
    run->cpu->irq_latched = (run->signals_previous & SIGNAL_IRQ) != 0;
    run->cpu->nmi_latched = (run->signals_previous & SIGNAL_NMI) != 0;
}

#ifndef CPU65816_BLOCKS_PART
void cpu65816_step(cpu65816_state *cpu, cpu65816_bus bus, void *context)
{
    execution run = {.cpu = cpu, .bus = bus, .context = context,
                     .irq_enabled = !(cpu->p & CPU65816_I)};
    if (cpu->stopped || (cpu->waiting && !cpu->nmi_edge && !cpu->irq && !cpu->irq_latched)) {
        cycle(&run, CPU65816_HALT, 0, 0);
        return;
    }
    if (cpu->waiting) {
        cpu->waiting = false;
        program_idle(&run);
        idle(&run);
        cpu->irq_latched |= (run.signals_previous & SIGNAL_IRQ) != 0;
        cpu->nmi_latched |= (run.signals_previous & SIGNAL_NMI) != 0;
        return;
    }
    if (cpu->nmi_latched) {
        cpu->nmi_edge = cpu->nmi_latched = cpu->irq_latched = false;
        interrupt_entry(&run, 0xffea, 0xfffa, false);
        return;
    }
    if (cpu->irq_latched) {
        cpu->irq_latched = false;
        interrupt_entry(&run, 0xffee, 0xfffe, false);
        return;
    }

    uint8_t opcode = fetch(&run, CPU65816_OPCODE);
    execute_opcode(&run, opcode, instructions[opcode], cpu->p);
}
#endif

#if defined CPU65816_ROM_BLOCKS || defined CPU65816_BLOCKS_PART
/* The block guards the PC and widths. The real opcode read still drives the
 * bus and samples interrupts. An unexpected byte uses the ordinary decoder. */
static inline bool compiled_opcode(cpu65816_state *cpu, cpu65816_bus bus,
                                   void *context, uint8_t expected, instruction ins,
                                   unsigned width_flags)
{
    if (cpu->waiting || cpu->stopped || cpu->irq_latched || cpu->nmi_latched)
        return false;
    execution run = {.cpu = cpu, .bus = bus, .context = context,
                     .irq_enabled = !(cpu->p & CPU65816_I)};
    uint8_t opcode = fetch(&run, CPU65816_OPCODE);
    if (opcode == expected)
        execute_opcode(&run, expected, ins, width_flags);
    else
        execute_opcode(&run, opcode, instructions[opcode], cpu->p);
    return true;
}

#endif
#ifdef CPU65816_ROM_BLOCKS
#include CPU65816_ROM_BLOCKS
#endif
