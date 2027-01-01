#include "sh2.h"

#include <string.h>

enum { T = 1, S = 2, IMASK = 0xf0, Q = 0x100, M = 0x200, SR_MASK = 0x3f3 };

typedef struct {
    sh2_cpu *cpu;
    uint32_t pc, pc_base;
    bool slot, fault;
} instruction;

static int64_t signed32(uint32_t value)
{
    return (int64_t)value - (value & 0x80000000u ? INT64_C(0x100000000) : 0);
}

static uint32_t extend(uint32_t value, uint32_t sign)
{
    return (value ^ sign) - sign;
}

static void set_t(sh2_cpu *cpu, bool bit)
{
    cpu->sr = (cpu->sr & ~T) | (bit ? T : 0);
}

static uint32_t read_data(instruction *ins, uint32_t address, unsigned size)
{
    if (address & (size - 1)) ins->fault = true;
    if (ins->fault) return 0;
    uint32_t value = ins->cpu->bus.read(ins->cpu->bus.context, address, size, false);
    if (size == 1) return extend(value & 0xff, 0x80);
    if (size == 2) return extend(value & 0xffff, 0x8000);
    return value;
}

static void write_data(instruction *ins, uint32_t address, unsigned size, uint32_t value)
{
    if (address & (size - 1)) ins->fault = true;
    if (size == 1) value &= 0xff;
    if (size == 2) value &= 0xffff;
    if (!ins->fault) ins->cpu->bus.write(ins->cpu->bus.context, address, size, value);
}

static void load(instruction *ins, unsigned n, uint32_t address, unsigned size)
{
    uint32_t value = read_data(ins, address, size);
    if (!ins->fault) ins->cpu->r[n] = value;
}

static void push(sh2_cpu *cpu, uint32_t value)
{
    cpu->r[15] -= 4;
    cpu->bus.write(cpu->bus.context, cpu->r[15], 4, value);
}

static void exception(sh2_cpu *cpu, unsigned vector, uint32_t saved_pc, unsigned level)
{
    push(cpu, cpu->sr);
    push(cpu, saved_pc);
    if (level) cpu->sr = (cpu->sr & ~IMASK) | (level << 4);
    cpu->pc = cpu->bus.read(cpu->bus.context, cpu->vbr + vector * 4, 4, false);
    cpu->delay = cpu->irq_inhibit = cpu->sleeping = false;
}

static void delay_branch(sh2_cpu *cpu, uint32_t target)
{
    cpu->delay = true;
    cpu->delay_target = target;
}

static void div1(sh2_cpu *cpu, unsigned n, unsigned m)
{
    bool q = (cpu->r[n] >> 31) != 0;
    const bool mode = (cpu->sr & M) != 0;
    uint32_t value = (cpu->r[n] << 1) | (cpu->sr & T);
    /* The manual shifts Rn before using Rm. With the same register in both
     * fields, the divisor is the shifted value. */
    const uint32_t divisor = m == n ? value : cpu->r[m];
    uint32_t result;
    if (((cpu->sr & Q) != 0) == mode) {
        result = value - divisor;
        q ^= result > value;
    } else {
        result = value + divisor;
        q ^= result < value;
    }
    q ^= mode;
    cpu->r[n] = result;
    cpu->sr = (cpu->sr & ~(Q | T)) | (q ? Q : 0) | (q == mode ? T : 0);
}

static void multiply_accumulate(instruction *ins, unsigned n, unsigned m, unsigned size)
{
    sh2_cpu *cpu = ins->cpu;
    uint32_t first = read_data(ins, cpu->r[n], size);
    if (ins->fault) return;
    cpu->r[n] += size;
    uint32_t second = read_data(ins, cpu->r[m], size);
    if (ins->fault) return;
    cpu->r[m] += size;
    int64_t product = signed32(first) * signed32(second);
    if (!(cpu->sr & S)) {
        uint64_t acc = ((uint64_t)cpu->mach << 32) | cpu->macl;
        acc += (uint64_t)product;
        cpu->mach = (uint32_t)(acc >> 32);
        cpu->macl = (uint32_t)acc;
    } else if (size == 2) {
        int64_t result = signed32(cpu->macl) + product;
        if (result > INT32_MAX) result = INT32_MAX;
        if (result < INT32_MIN) result = INT32_MIN;
        cpu->macl = (uint32_t)result;
    } else {
        int64_t acc = signed32(extend(cpu->mach & 0xffff, 0x8000)) * INT64_C(0x100000000) + cpu->macl;
        int64_t result = acc + product;
        if (result > INT64_C(0x7fffffffffff)) result = INT64_C(0x7fffffffffff);
        if (result < -INT64_C(0x800000000000)) result = -INT64_C(0x800000000000);
        cpu->mach = (uint32_t)((uint64_t)result >> 32);
        cpu->macl = (uint32_t)result;
    }
}

static uint32_t *system_register(sh2_cpu *cpu, unsigned index)
{
    switch (index) {
    case 0: return &cpu->mach;
    case 1: return &cpu->macl;
    case 2: return &cpu->pr;
    default: return NULL;
    }
}

static uint32_t *control_register(sh2_cpu *cpu, unsigned index)
{
    switch (index) {
    case 0: return &cpu->sr;
    case 1: return &cpu->gbr;
    case 2: return &cpu->vbr;
    default: return NULL;
    }
}

static bool misc(instruction *ins, uint16_t op, unsigned n, unsigned m)
{
    sh2_cpu *cpu = ins->cpu;
    uint32_t *reg;
    switch (op) {
    case 0x0008: set_t(cpu, false); return true;
    case 0x0009: return true;
    case 0x000b: delay_branch(cpu, cpu->pr); return true;
    case 0x0018: set_t(cpu, true); return true;
    case 0x0019: cpu->sr &= ~(Q | M | T); return true;
    case 0x001b: cpu->sleeping = true; return true;
    case 0x0028: cpu->mach = cpu->macl = 0; return true;
    case 0x002b: {
        uint32_t pc = read_data(ins, cpu->r[15], 4);
        uint32_t sr = read_data(ins, cpu->r[15] + 4, 4);
        if (!ins->fault) {
            cpu->r[15] += 8;
            cpu->sr = sr & SR_MASK;
            delay_branch(cpu, pc);
        }
        return true;
    }
    default: break;
    }
    switch (op & 15) {
    case 2: /* STC */
        reg = control_register(cpu, m);
        if (!reg) return false;
        cpu->r[n] = *reg;
        cpu->irq_inhibit = true;
        return true;
    case 3: /* BSRF / BRAF */
        if (m > 2 || m == 1) return false;
        if (m == 0) cpu->pr = ins->pc + 4;
        delay_branch(cpu, ins->pc + 4 + cpu->r[n]);
        return true;
    case 4: case 5: case 6:
        write_data(ins, cpu->r[n] + cpu->r[0], 1u << ((op & 15) - 4), cpu->r[m]);
        return true;
    case 7: cpu->macl = cpu->r[n] * cpu->r[m]; return true;
    case 9:
        if (m != 2) return false;
        cpu->r[n] = cpu->sr & T;
        return true;
    case 10: /* STS */
        reg = system_register(cpu, m);
        if (!reg) return false;
        cpu->r[n] = *reg;
        cpu->irq_inhibit = true;
        return true;
    case 12: case 13: case 14:
        load(ins, n, cpu->r[m] + cpu->r[0], 1u << ((op & 15) - 12));
        return true;
    case 15: multiply_accumulate(ins, n, m, 4); return true;
    default: return false;
    }
}

static bool store_logic(instruction *ins, unsigned sub, unsigned n, unsigned m)
{
    sh2_cpu *cpu = ins->cpu;
    uint32_t a = cpu->r[n], b = cpu->r[m];
    switch (sub) {
    case 0: case 1: case 2:
        write_data(ins, a, 1u << sub, b);
        return true;
    case 4: case 5: case 6: {
        unsigned size = 1u << (sub - 4);
        write_data(ins, a - size, size, b);
        if (!ins->fault) cpu->r[n] = a - size;
        return true;
    }
    case 7: {
        bool q = (a >> 31) != 0, mode = (b >> 31) != 0;
        cpu->sr = (cpu->sr & ~(Q | M | T)) | (q ? Q : 0) |
                  (mode ? M : 0) | (q != mode ? T : 0);
        return true;
    }
    case 8: set_t(cpu, (a & b) == 0); return true;
    case 9: cpu->r[n] = a & b; return true;
    case 10: cpu->r[n] = a ^ b; return true;
    case 11: cpu->r[n] = a | b; return true;
    case 12: {
        uint32_t diff = a ^ b;
        set_t(cpu, !(diff & 0xff) || !(diff & 0xff00) ||
                   !(diff & 0xff0000) || !(diff & 0xff000000u));
        return true;
    }
    case 13: cpu->r[n] = (a >> 16) | (b << 16); return true;
    case 14: cpu->macl = (a & 0xffff) * (b & 0xffff); return true;
    case 15:
        cpu->macl = extend(a & 0xffff, 0x8000) * extend(b & 0xffff, 0x8000);
        return true;
    default: return false;
    }
}

static bool arithmetic(sh2_cpu *cpu, unsigned sub, unsigned n, unsigned m)
{
    uint32_t a = cpu->r[n], b = cpu->r[m], result;
    unsigned carry = cpu->sr & T;
    uint64_t wide;
    switch (sub) {
    case 0: set_t(cpu, a == b); return true;
    case 2: set_t(cpu, a >= b); return true;
    case 3: set_t(cpu, signed32(a) >= signed32(b)); return true;
    case 4: div1(cpu, n, m); return true;
    case 5:
        wide = (uint64_t)a * b;
        break;
    case 6: set_t(cpu, a > b); return true;
    case 7: set_t(cpu, signed32(a) > signed32(b)); return true;
    case 8: cpu->r[n] = a - b; return true;
    case 10:
        cpu->r[n] = a - b - carry;
        set_t(cpu, (uint64_t)a < (uint64_t)b + carry);
        return true;
    case 11:
        result = a - b;
        cpu->r[n] = result;
        set_t(cpu, ((a ^ b) & (a ^ result)) >> 31);
        return true;
    case 12: cpu->r[n] = a + b; return true;
    case 13: wide = (uint64_t)(signed32(a) * signed32(b)); break;
    case 14:
        wide = (uint64_t)a + b + carry;
        cpu->r[n] = (uint32_t)wide;
        set_t(cpu, wide >> 32);
        return true;
    case 15:
        result = a + b;
        cpu->r[n] = result;
        set_t(cpu, (~(a ^ b) & (a ^ result)) >> 31);
        return true;
    default: return false;
    }
    cpu->mach = (uint32_t)(wide >> 32);
    cpu->macl = (uint32_t)wide;
    return true;
}

static bool shift_control(instruction *ins, uint16_t op, unsigned n, unsigned m)
{
    sh2_cpu *cpu = ins->cpu;
    uint32_t a = cpu->r[n];
    unsigned carry = cpu->sr & T;
    uint32_t *reg;
    unsigned code = op & 0xff;
    if ((code & 15) == 15) {
        multiply_accumulate(ins, n, m, 2);
        return true;
    }
    switch (code) {
    case 0x00: case 0x20: cpu->r[n] = a << 1; set_t(cpu, a >> 31); return true;
    case 0x01: cpu->r[n] = a >> 1; set_t(cpu, a & 1); return true;
    case 0x21: cpu->r[n] = (a >> 1) | (a & 0x80000000u); set_t(cpu, a & 1); return true;
    case 0x04: cpu->r[n] = (a << 1) | (a >> 31); set_t(cpu, a >> 31); return true;
    case 0x05: cpu->r[n] = (a >> 1) | (a << 31); set_t(cpu, a & 1); return true;
    case 0x24: cpu->r[n] = (a << 1) | carry; set_t(cpu, a >> 31); return true;
    case 0x25: cpu->r[n] = (a >> 1) | (carry << 31); set_t(cpu, a & 1); return true;
    case 0x08: cpu->r[n] = a << 2; return true;
    case 0x09: cpu->r[n] = a >> 2; return true;
    case 0x18: cpu->r[n] = a << 8; return true;
    case 0x19: cpu->r[n] = a >> 8; return true;
    case 0x28: cpu->r[n] = a << 16; return true;
    case 0x29: cpu->r[n] = a >> 16; return true;
    case 0x10: cpu->r[n] = a - 1; set_t(cpu, a == 1); return true;
    case 0x11: set_t(cpu, signed32(a) >= 0); return true;
    case 0x15: set_t(cpu, signed32(a) > 0); return true;
    case 0x0b: cpu->pr = ins->pc + 4; delay_branch(cpu, a); return true;
    case 0x2b: delay_branch(cpu, a); return true;
    case 0x1b: {
        if (cpu->bus.rmw_lock) cpu->bus.rmw_lock(cpu->bus.context, true);
        uint32_t value = read_data(ins, a, 1) & 0xff;
        set_t(cpu, value == 0);
        write_data(ins, a, 1, value | 0x80);
        if (cpu->bus.rmw_lock) cpu->bus.rmw_lock(cpu->bus.context, false);
        return true;
    }
    default: break;
    }
    switch (code & 15) {
    case 2: case 6: case 10: reg = system_register(cpu, m); break;
    case 3: case 7: case 14: reg = control_register(cpu, m); break;
    default: return false;
    }
    if (!reg) return false;
    if ((code & 15) == 2 || (code & 15) == 3) {
        write_data(ins, a - 4, 4, *reg);
        if (!ins->fault) cpu->r[n] = a - 4;
    } else {
        if ((code & 15) == 6 || (code & 15) == 7) {
            a = read_data(ins, a, 4);
            if (ins->fault) return true;
            cpu->r[n] += 4;
        }
        *reg = reg == &cpu->sr ? a & SR_MASK : a;
    }
    cpu->irq_inhibit = true;
    return true;
}

static void load_logic(instruction *ins, unsigned sub, unsigned n, unsigned m)
{
    sh2_cpu *cpu = ins->cpu;
    uint32_t b = cpu->r[m];
    unsigned carry = cpu->sr & T;
    switch (sub) {
    case 0: case 1: case 2:
        load(ins, n, b, 1u << sub);
        return;
    case 3: cpu->r[n] = b; return;
    case 4: case 5: case 6: {
        unsigned size = 1u << (sub - 4);
        load(ins, n, b, size);
        if (!ins->fault && m != n) cpu->r[m] += size;
        return;
    }
    case 7: cpu->r[n] = ~b; return;
    case 8: cpu->r[n] = (b & 0xffff0000u) | ((b & 0xff) << 8) | ((b >> 8) & 0xff); return;
    case 9: cpu->r[n] = (b << 16) | (b >> 16); return;
    case 10: cpu->r[n] = 0u - b - carry; set_t(cpu, b != 0 || carry); return;
    case 11: cpu->r[n] = 0u - b; return;
    case 12: cpu->r[n] = b & 0xff; return;
    case 13: cpu->r[n] = b & 0xffff; return;
    case 14: cpu->r[n] = extend(b & 0xff, 0x80); return;
    case 15: cpu->r[n] = extend(b & 0xffff, 0x8000); return;
    }
}

static bool conditional(instruction *ins, unsigned sub, unsigned m, unsigned low, unsigned imm)
{
    sh2_cpu *cpu = ins->cpu;
    switch (sub) {
    case 0: write_data(ins, cpu->r[m] + low, 1, cpu->r[0]); return true;
    case 1: write_data(ins, cpu->r[m] + low * 2, 2, cpu->r[0]); return true;
    case 4: load(ins, 0, cpu->r[m] + low, 1); return true;
    case 5: load(ins, 0, cpu->r[m] + low * 2, 2); return true;
    case 8: set_t(cpu, cpu->r[0] == extend(imm, 0x80)); return true;
    case 9: case 11: case 13: case 15:
        if (((cpu->sr & T) != 0) == ((sub & 2) == 0)) {
            uint32_t target = ins->pc + 4 + extend(imm, 0x80) * 2;
            if (sub & 4) delay_branch(cpu, target);
            else {
                cpu->pc = target;
                cpu->step_cycles = 3;
            }
        }
        return true;
    default: return false;
    }
}

static void immediate_memory(instruction *ins, unsigned sub, unsigned imm)
{
    sh2_cpu *cpu = ins->cpu;
    unsigned size;
    uint32_t address = cpu->gbr + cpu->r[0];
    uint32_t value;
    switch (sub) {
    case 0: case 1: case 2:
        size = 1u << sub;
        write_data(ins, cpu->gbr + imm * size, size, cpu->r[0]);
        return;
    case 4: case 5: case 6:
        size = 1u << (sub - 4);
        load(ins, 0, cpu->gbr + imm * size, size);
        return;
    case 7: cpu->r[0] = (ins->pc_base & ~3u) + imm * 4; return;
    case 8: set_t(cpu, (cpu->r[0] & imm) == 0); return;
    case 9: cpu->r[0] &= imm; return;
    case 10: cpu->r[0] ^= imm; return;
    case 11: cpu->r[0] |= imm; return;
    case 12: set_t(cpu, (read_data(ins, address, 1) & imm) == 0); return;
    case 13: case 14: case 15:
        value = read_data(ins, address, 1);
        if (sub == 13) value &= imm;
        if (sub == 14) value ^= imm;
        if (sub == 15) value |= imm;
        write_data(ins, address, 1, value);
        return;
    }
}

static bool illegal_in_slot(uint16_t op)
{
    switch (op & 0xf000) {
    case 0xa000: case 0xb000: return true;
    case 0x0000:
        return op == 0x000b || op == 0x002b ||
               (op & 0xf0ff) == 0x0003 || (op & 0xf0ff) == 0x0023;
    case 0x4000: return (op & 0xf0df) == 0x400b;
    case 0x8000: return (op & 0xf900) == 0x8900;
    case 0xc000: return (op & 0xff00) == 0xc300;
    default: return false;
    }
}

static bool execute(instruction *ins, uint16_t op)
{
    sh2_cpu *cpu = ins->cpu;
    unsigned n = (op >> 8) & 15, m = (op >> 4) & 15, sub = op & 15, imm = op & 255;
    if (ins->slot && illegal_in_slot(op)) return false;
    switch (op >> 12) {
    case 0: return misc(ins, op, n, m);
    case 1: write_data(ins, cpu->r[n] + sub * 4, 4, cpu->r[m]); return true;
    case 2: return store_logic(ins, sub, n, m);
    case 3: return arithmetic(cpu, sub, n, m);
    case 4: return shift_control(ins, op, n, m);
    case 5: load(ins, n, cpu->r[m] + sub * 4, 4); return true;
    case 6: load_logic(ins, sub, n, m); return true;
    case 7: cpu->r[n] += extend(imm, 0x80); return true;
    case 8: return conditional(ins, n, m, sub, imm);
    case 9: load(ins, n, ins->pc_base + imm * 2, 2); return true;
    case 11: cpu->pr = ins->pc + 4; /* fall through */
    case 10: delay_branch(cpu, ins->pc + 4 + extend(op & 0xfff, 0x800) * 2); return true;
    case 12: immediate_memory(ins, n, imm); return true;
    case 13: load(ins, n, (ins->pc_base & ~3u) + imm * 4, 4); return true;
    case 14: cpu->r[n] = extend(imm, 0x80); return true;
    default: return false;
    }
}

void sh2_init(sh2_cpu *cpu, sh2_bus bus)
{
    memset(cpu, 0, sizeof *cpu);
    cpu->bus = bus;
    cpu->sr = IMASK;
}

void sh2_reset(sh2_cpu *cpu, bool manual)
{
    uint32_t vector = manual ? 8 : 0;
    cpu->pc = cpu->bus.read(cpu->bus.context, vector, 4, false);
    cpu->r[15] = cpu->bus.read(cpu->bus.context, vector + 4, 4, false);
    cpu->sr = (cpu->sr & ~IMASK) | IMASK;
    cpu->vbr = 0;
    cpu->delay = cpu->irq_inhibit = cpu->sleeping = cpu->nmi_pending = false;
}

void sh2_set_irq(sh2_cpu *cpu, unsigned level, unsigned vector)
{
    cpu->irq_level = level & 15;
    cpu->irq_vector = vector & 255;
}

void sh2_request_nmi(sh2_cpu *cpu)
{
    cpu->nmi_pending = true;
}

sh2_result sh2_step(sh2_cpu *cpu)
{
    cpu->step_cycles = 1;
    if (!cpu->delay) {
        if (cpu->nmi_pending) {
            cpu->nmi_pending = false;
            exception(cpu, 11, cpu->pc, 15);
            return SH2_EXCEPTION;
        }
        if (!cpu->irq_inhibit && cpu->irq_level > ((cpu->sr & IMASK) >> 4)) {
            unsigned vector = cpu->irq_vector, level = cpu->irq_level;
            if (cpu->bus.irq_ack) cpu->bus.irq_ack(cpu->bus.context, vector);
            exception(cpu, vector, cpu->pc, level);
            return SH2_EXCEPTION;
        }
    }
    if (cpu->sleeping) return SH2_IDLE;
    cpu->irq_inhibit = false;
    uint32_t pc = cpu->pc;
    bool slot = cpu->delay;
    uint32_t next = slot ? cpu->delay_target : pc + 2;
    if (pc & 1) {
        exception(cpu, 9, pc, 0);
        return SH2_EXCEPTION;
    }
    uint16_t op = (uint16_t)cpu->bus.read(cpu->bus.context, pc, 2, true);
    cpu->delay = false;
    cpu->pc = next;
    if (!slot && (op & 0xff00) == 0xc300) {
        exception(cpu, op & 255, next, 0);
        return SH2_EXCEPTION;
    }
    instruction ins = {cpu, pc, slot ? next + 2 : pc + 4, slot, false};
    if (!execute(&ins, op)) {
        exception(cpu, slot ? 6 : 4, slot ? next : pc, 0);
        return SH2_EXCEPTION;
    }
    if (ins.fault) {
        exception(cpu, 9, next, 0);
        return SH2_EXCEPTION;
    }
    return SH2_INSTRUCTION;
}
