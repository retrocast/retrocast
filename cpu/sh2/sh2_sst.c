#include "sh2.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_BYTES = 64, MAX_ACCESSES = 16, MAX_OPCODES = 2 };

typedef struct { uint32_t address; unsigned char value; } byte_entry;
typedef struct { uint32_t address, size, value, write; } access;
typedef struct {
    uint32_t r[16], pc, sr, pr, gbr, vbr, mach, macl;
    uint32_t count;
    byte_entry bytes[MAX_BYTES];
} state;
typedef struct {
    char name[80];
    uint32_t opcode_count;
    uint16_t opcodes[MAX_OPCODES];
    uint32_t irq_before, irq_level, irq_vector, mach_mask, ignore_regs, fault;
    uint32_t exception_vector, locked_rmw;
    state initial, final;
    uint32_t access_count;
    access accesses[MAX_ACCESSES];
} test_case;
typedef struct {
    state memory;
    uint16_t fetched[MAX_OPCODES];
    unsigned fetch_count;
    access accesses[MAX_ACCESSES];
    unsigned access_count;
    unsigned lock_start, locked_pairs;
    bool locked, lock_error;
    bool overflow;
} test_bus;

static void read_exact(FILE *file, void *data, size_t count)
{
    if (fread(data, 1, count, file) != count) {
        fputs("sh2-sst: truncated corpus\n", stderr);
        exit(1);
    }
}

static uint32_t read_le(FILE *file, unsigned count)
{
    unsigned char bytes[4];
    read_exact(file, bytes, count);
    uint32_t value = 0;
    for (unsigned i = 0; i < count; ++i) value |= (uint32_t)bytes[i] << (8 * i);
    return value;
}

static uint32_t read_count(FILE *file, unsigned limit)
{
    uint32_t count = read_le(file, 4);
    if (count > limit) {
        fputs("sh2-sst: invalid corpus record size\n", stderr);
        exit(1);
    }
    return count;
}

static void read_state(FILE *file, state *s)
{
    for (unsigned i = 0; i < 16; ++i) s->r[i] = read_le(file, 4);
    s->pc = read_le(file, 4);
    s->sr = read_le(file, 4);
    s->pr = read_le(file, 4);
    s->gbr = read_le(file, 4);
    s->vbr = read_le(file, 4);
    s->mach = read_le(file, 4);
    s->macl = read_le(file, 4);
    s->count = read_count(file, MAX_BYTES);
    for (unsigned i = 0; i < s->count; ++i) {
        s->bytes[i].address = read_le(file, 4);
        s->bytes[i].value = (unsigned char)read_le(file, 1);
    }
}

static void read_case(FILE *file, test_case *test, bool legacy)
{
    unsigned length = read_count(file, sizeof test->name - 1);
    read_exact(file, test->name, length);
    test->name[length] = '\0';
    test->opcode_count = read_count(file, MAX_OPCODES);
    for (unsigned i = 0; i < test->opcode_count; ++i) test->opcodes[i] = (uint16_t)read_le(file, 2);
    test->irq_before = read_le(file, 4);
    test->irq_level = read_le(file, 4);
    test->irq_vector = read_le(file, 4);
    test->mach_mask = read_le(file, 4);
    uint32_t ignored = read_le(file, 4);
    test->ignore_regs = legacy ? (ignored ? 1u << 1 : 0) : ignored;
    test->fault = read_le(file, 4);
    test->exception_vector = legacy ? UINT32_MAX : read_le(file, 4);
    test->locked_rmw = legacy ? 0 : read_le(file, 4);
    read_state(file, &test->initial);
    read_state(file, &test->final);
    test->access_count = read_count(file, MAX_ACCESSES);
    for (unsigned i = 0; i < test->access_count; ++i) {
        access *a = &test->accesses[i];
        a->address = read_le(file, 4);
        a->size = read_le(file, 4);
        a->value = read_le(file, 4);
        a->write = read_le(file, 4);
    }
}

static unsigned char get_byte(const state *memory, uint32_t address)
{
    for (unsigned i = 0; i < memory->count; ++i)
        if (memory->bytes[i].address == address) return memory->bytes[i].value;
    return 0;
}

static void set_byte(test_bus *bus, uint32_t address, unsigned char value)
{
    state *memory = &bus->memory;
    for (unsigned i = 0; i < memory->count; ++i) {
        if (memory->bytes[i].address == address) {
            memory->bytes[i].value = value;
            return;
        }
    }
    if (memory->count < MAX_BYTES) memory->bytes[memory->count++] = (byte_entry){address, value};
    else bus->overflow = true;
}

static void record(test_bus *bus, access item)
{
    if (bus->access_count < MAX_ACCESSES) bus->accesses[bus->access_count++] = item;
    else bus->overflow = true;
}

static uint32_t bus_read(void *context, uint32_t address, unsigned size, bool fetch)
{
    test_bus *bus = context;
    uint32_t value = 0;
    for (unsigned i = 0; i < size; ++i) value = (value << 8) | get_byte(&bus->memory, address + i);
    if (fetch) {
        if (bus->locked) bus->lock_error = true;
        if (bus->fetch_count < MAX_OPCODES) bus->fetched[bus->fetch_count++] = (uint16_t)value;
        else bus->overflow = true;
    } else {
        record(bus, (access){address, size, value, 0});
    }
    return value;
}

static void bus_lock(void *context, bool acquire)
{
    test_bus *bus = context;
    if (acquire == bus->locked) {
        bus->lock_error = true;
        return;
    }
    bus->locked = acquire;
    if (acquire) {
        bus->lock_start = bus->access_count;
    } else if (bus->access_count - bus->lock_start != 2) {
        bus->lock_error = true;
    } else {
        access read = bus->accesses[bus->lock_start];
        access write = bus->accesses[bus->lock_start + 1];
        if (read.write || !write.write || read.size != 1 || write.size != 1 ||
            read.address != write.address)
            bus->lock_error = true;
        ++bus->locked_pairs;
    }
}

static void bus_write(void *context, uint32_t address, unsigned size, uint32_t value)
{
    test_bus *bus = context;
    record(bus, (access){address, size, value, 1});
    for (unsigned i = 0; i < size; ++i)
        set_byte(bus, address + i, (unsigned char)(value >> (8 * (size - i - 1))));
}

static bool compare(const char *test, const char *field, uint32_t got, uint32_t want)
{
    if (got == want) return true;
    fprintf(stderr, "%s: %s = %08lx, expected %08lx\n", test, field,
            (unsigned long)got, (unsigned long)want);
    return false;
}

static bool run_case(const test_case *test)
{
    const state *initial = &test->initial, *final = &test->final;
    test_bus bus = {.memory = *initial};
    sh2_cpu cpu;
    sh2_init(&cpu, (sh2_bus){.context = &bus, .read = bus_read, .write = bus_write, .rmw_lock = bus_lock});
    memcpy(cpu.r, initial->r, sizeof cpu.r);
    cpu.pc = initial->pc;
    cpu.sr = initial->sr;
    cpu.pr = initial->pr;
    cpu.gbr = initial->gbr;
    cpu.vbr = initial->vbr;
    cpu.mach = initial->mach;
    cpu.macl = initial->macl;

    bool accepts = test->irq_level > ((initial->sr >> 4) & 15);
    bool irq_first = accepts && test->irq_before == 0;
    unsigned fetches = irq_first ? 0 : test->opcode_count;
    unsigned steps = test->opcode_count + (accepts && test->irq_before > 0);
    bool trap = test->opcode_count && (test->opcodes[0] & 0xff00) == 0xc300;
    unsigned exceptions = 0;
    for (unsigned step = 0; step < steps; ++step) {
        if (step == test->irq_before) sh2_set_irq(&cpu, test->irq_level, test->irq_vector);
        sh2_result result = sh2_step(&cpu);
        if (result == SH2_EXCEPTION) ++exceptions;
    }

    const char *name = test->name;
    bool explicit_exception = test->exception_vector != UINT32_MAX;
    bool ok = compare(name, "exceptions", exceptions, accepts || trap || test->fault || explicit_exception);
    if (explicit_exception && bus.access_count) {
        access vector_read = bus.accesses[bus.access_count - 1];
        ok &= compare(name, "exception vector address", vector_read.address,
                      initial->vbr + test->exception_vector * 4);
        ok &= compare(name, "exception vector write", vector_read.write, false);
    }
    ok &= compare(name, "fetch count", bus.fetch_count, fetches);
    for (unsigned i = 0; i < bus.fetch_count && i < fetches; ++i)
        ok &= compare(name, "opcode", bus.fetched[i], test->opcodes[i]);
    ok &= compare(name, "PC", cpu.pc, final->pc);
    ok &= compare(name, "SR", cpu.sr, final->sr);
    ok &= compare(name, "PR", cpu.pr, final->pr);
    ok &= compare(name, "GBR", cpu.gbr, final->gbr);
    ok &= compare(name, "VBR", cpu.vbr, final->vbr);
    ok &= compare(name, "MACH", cpu.mach & test->mach_mask, final->mach & test->mach_mask);
    ok &= compare(name, "MACL", cpu.macl, final->macl);
    for (unsigned i = 0; i < 16; ++i) {
        char field[8];
        if (test->ignore_regs & (1u << i)) continue;
        snprintf(field, sizeof field, "R%u", i);
        ok &= compare(name, field, cpu.r[i], final->r[i]);
    }
    ok &= compare(name, "data access count", bus.access_count, test->access_count);
    for (unsigned i = 0; i < bus.access_count && i < test->access_count; ++i) {
        access got = bus.accesses[i], want = test->accesses[i];
        ok &= compare(name, "bus address", got.address, want.address);
        ok &= compare(name, "bus size", got.size, want.size);
        ok &= compare(name, "bus value", got.value, want.value);
        ok &= compare(name, "bus write", got.write, want.write);
    }
    for (unsigned i = 0; i < final->count; ++i) {
        byte_entry byte = final->bytes[i];
        ok &= compare(name, "RAM byte", get_byte(&bus.memory, byte.address), byte.value);
    }
    ok &= compare(name, "bus overflow", bus.overflow, false);
    ok &= compare(name, "bus lock protocol", bus.locked || bus.lock_error, false);
    if (test->locked_rmw)
        ok &= compare(name, "locked read-modify-write pairs", bus.locked_pairs, 1);
    return ok;
}

int main(int argc, char **argv)
{
    const char *path = getenv("RETROCAST_SH2_SST");
    if (!path || !*path) path = argc > 1 ? argv[1] : "";
    FILE *file = fopen(path, "rb");
    if (!file) {
        if (errno == ENOENT) {
            fputs("sh2-sst: run python tests/fetch_test_roms.py --sst-sh2 to fetch vectors\n", stderr);
            return getenv("SST_REQUIRED") ? 1 : 77;
        }
        perror(path);
        return 1;
    }
    char magic[4];
    read_exact(file, magic, sizeof magic);
    unsigned count = read_count(file, 100000);
    bool legacy = memcmp(magic, "SH2S", 4) == 0;
    if ((!legacy && memcmp(magic, "SH2T", 4)) || count == 0) {
        fputs("sh2-sst: invalid corpus header\n", stderr);
        fclose(file);
        return 1;
    }
    unsigned passed = 0;
    for (unsigned i = 0; i < count; ++i) {
        test_case test = {0};
        read_case(file, &test, legacy);
        if (run_case(&test)) ++passed;
    }
    bool complete = fgetc(file) == EOF && !ferror(file);
    fclose(file);
    printf("SH-2 instruction vectors: %u/%u passed\n", passed, count);
    return passed == count && complete ? 0 : 1;
}
