/* The 65816 core's bus checks.
 *
 *   cpu65816_tests           hand-written checks: bank wrap, the 5A22's (dp,X)
 *                            wrap, reset, IRQ and NMI entry, WAI
 *   cpu65816_tests sst DIR   SingleStepTests/65816 v1, every opcode's file in DIR
 *                            (tests/fetch_test_roms.py --sst-snes); exits 77
 *                            (skipped) when DIR has none, unless SNES_SST_REQUIRED is set
 *
 * Packed format (little endian): u32 count; per test: initial and final state,
 * each u16 pc, s, a, x, y, d, u8 p, dbr, pbr, e, u16 nram, nram x u32
 * (address | value << 24); u16 ncycles, ncycles x (u32 address | type << 24
 * | e,m,x << 28 | no value << 31, u8 value). Halted cycles have no address.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu65816.h"

#define MAX_RAM 65536
#define MAX_CYCLES (65536 + 64)

typedef struct { uint32_t address[MAX_RAM]; uint8_t value[MAX_RAM]; int n; } Memory;
typedef struct { uint32_t address; uint8_t kind, flags, value, no_value; } Cycle;

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; fprintf(stderr, "%s:%d: %s: failed: %s\n", __FILE__, __LINE__, test_name, #cond); } } while (0)
static const char *test_name;

static int mem_find(const Memory *m, uint32_t address) {
    for (int i = 0; i < m->n; i++)
        if (m->address[i] == address) return i;
    return -1;
}

static uint8_t mem_get(const Memory *m, uint32_t address) {
    int i = mem_find(m, address);
    return i < 0 ? 0 : m->value[i];
}

static void mem_set(Memory *m, uint32_t address, uint8_t value) {
    int i = mem_find(m, address);
    if (i < 0) {
        if (m->n == MAX_RAM) { fprintf(stderr, "test memory full\n"); exit(2); }
        i = m->n++;
        m->address[i] = address;
    }
    m->value[i] = value;
}

static void mem_copy(Memory *to, const Memory *from) {
    to->n = from->n;
    memcpy(to->address, from->address, from->n * sizeof from->address[0]);
    memcpy(to->value, from->value, from->n * sizeof from->value[0]);
}

/* One test: the SingleStepTests file's fields, or a hand-written one. */
typedef struct {
    cpu65816_state initial, final;
    Memory ram_initial, ram_final;
    Cycle cycles[MAX_CYCLES];
    int ncycles;
} Case;

typedef struct {
    cpu65816_state *cpu;
    Memory ram;
    Cycle trace[MAX_CYCLES];
    int n;
} Run;

/* The corpus's bus: idle cycles carry no data, writes store, reads load,
 * dummy writes show the CPU's data; e, m and x as the cycle saw them. */
static uint8_t sst_bus(void *context, cpu65816_cycle kind, uint32_t address, uint8_t data) {
    Run *r = context;
    Cycle c = {0, (uint8_t)kind, 0, 0, 1};
    if (kind != CPU65816_HALT) {
        c.address = address;
        c.flags = r->cpu->e | (r->cpu->p & CPU65816_M ? 2 : 0) | (r->cpu->p & CPU65816_X ? 4 : 0);
        if (kind != CPU65816_IDLE && kind != CPU65816_LOCK_IDLE) {
            if (kind == CPU65816_WRITE || kind == CPU65816_LOCK_WRITE) mem_set(&r->ram, address, data);
            else if (kind != CPU65816_DUMMY_WRITE) data = mem_get(&r->ram, address);
            c.value = data;
            c.no_value = 0;
        }
    }
    if (r->n == MAX_CYCLES) { fprintf(stderr, "too many cycles\n"); exit(2); }
    r->trace[r->n++] = c;
    return c.no_value ? 0 : data;
}

static Run run;

/* 0 when the core matches the test, else prints the first difference. */
static int run_case(const Case *t, const char *name) {
    cpu65816_state cpu = t->initial;
    if (cpu.e) cpu.s = 0x100 | (cpu.s & 0xff);  /* the corpus seeds the full S before applying E */
    run.cpu = &cpu;
    mem_copy(&run.ram, &t->ram_initial);
    run.n = 0;
    cpu65816_step(&cpu, sst_bus, &run);
    uint8_t opcode = t->ncycles ? t->cycles[0].value : 0;
    if (opcode == 0x44 || opcode == 0x54)  /* block moves: one byte per step */
        while (cpu.pc == t->initial.pc && run.n < t->ncycles)
            cpu65816_step(&cpu, sst_bus, &run);

    const cpu65816_state *f = &t->final;
#define REG(r) if (cpu.r != f->r) { fprintf(stderr, "%s: " #r " %X, expected %X\n", name, (unsigned)cpu.r, (unsigned)f->r); return 1; }
    REG(pc) REG(s) REG(a) REG(x) REG(y) REG(d) REG(p) REG(dbr) REG(pbr) REG(e)
#undef REG
    if (run.ram.n != t->ram_final.n) { fprintf(stderr, "%s: %d RAM bytes touched, expected %d\n", name, run.ram.n, t->ram_final.n); return 1; }
    for (int i = 0; i < t->ram_final.n; i++) {
        int j = mem_find(&run.ram, t->ram_final.address[i]);
        if (j < 0 || run.ram.value[j] != t->ram_final.value[i]) {
            fprintf(stderr, "%s: RAM %06" PRIX32 " differs\n", name, t->ram_final.address[i]);
            return 1;
        }
    }
    if (run.n != t->ncycles) { fprintf(stderr, "%s: %d cycles, expected %d\n", name, run.n, t->ncycles); return 1; }
    for (int i = 0; i < run.n; i++) {
        const Cycle *a = &run.trace[i], *e = &t->cycles[i];
        if (a->kind != e->kind || a->address != e->address || a->flags != e->flags || a->no_value != e->no_value
            || (!e->no_value && a->value != e->value)) {
            fprintf(stderr, "%s: cycle %d: type %d at %06" PRIX32 " value %02X%s flags %d, expected type %d at %06" PRIX32 " value %02X%s flags %d\n",
                    name, i, a->kind, a->address, a->value, a->no_value ? " (none)" : "", a->flags,
                    e->kind, e->address, e->value, e->no_value ? " (none)" : "", e->flags);
            return 1;
        }
    }
    return 0;
}

/* ---- SingleStepTests ---- */

static const uint8_t *p, *end;
static int short_file;

static uint32_t rd(int bytes) {
    uint32_t v = 0;
    if (end - p < bytes) { short_file = 1; return 0; }
    for (int i = 0; i < bytes; i++) v |= (uint32_t)p[i] << (8 * i);
    p += bytes;
    return v;
}

static void read_state(cpu65816_state *s, Memory *m) {
    memset(s, 0, sizeof *s);
    s->pc = rd(2); s->s = rd(2); s->a = rd(2); s->x = rd(2); s->y = rd(2); s->d = rd(2);
    s->p = rd(1); s->dbr = rd(1); s->pbr = rd(1); s->e = rd(1) != 0;
    m->n = rd(2);
    for (int i = 0; i < m->n; i++) {
        uint32_t v = rd(4);
        m->address[i] = v & 0xffffff;
        m->value[i] = v >> 24;
    }
}

static Case test_case;

static int sst_file(const char *path, const char *label, uint32_t expected, long *cases, long *cycles) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *buf = malloc(size ? size : 1);
    if (!buf || fread(buf, 1, size, fp) != (size_t)size) { fprintf(stderr, "%s: can't read\n", path); exit(2); }
    fclose(fp);
    p = buf;
    end = buf + size;
    short_file = 0;
    uint32_t count = rd(4);
    int bad = 0;
    if (count != expected) { fprintf(stderr, "%s: %" PRIu32 " tests, expected %" PRIu32 "\n", path, count, expected); bad = 1; }
    for (uint32_t i = 0; i < count && !bad && !short_file; i++) {
        Case *t = &test_case;
        read_state(&t->initial, &t->ram_initial);
        read_state(&t->final, &t->ram_final);
        t->ncycles = rd(2);
        for (int c = 0; c < t->ncycles; c++) {
            uint32_t v = rd(4);
            t->cycles[c] = (Cycle){v & 0xffffff, (v >> 24) & 15, (v >> 28) & 7, (uint8_t)rd(1), v >> 31};
            *cycles += t->cycles[c].kind != CPU65816_HALT;
        }
        if (short_file) break;
        char name[64];
        snprintf(name, sizeof name, "%s #%" PRIu32, label, i);
        bad = run_case(t, name);
        ++*cases;
    }
    if (short_file || (!bad && p != end)) { fprintf(stderr, "%s: damaged file\n", path); bad = 1; }
    free(buf);
    return bad;
}

static int single_step(const char *dir) {
    long cases = 0, cycles = 0;
    int bad = 0, missing = 0;
    for (int op = 0; op < 256; op++) {
        for (int m = 0; m < 2; m++) {
            char path[1024], label[16];
            snprintf(label, sizeof label, "%02x.%c", op, "en"[m]);
            snprintf(path, sizeof path, "%s/%s.bin", dir, label);
            int r = sst_file(path, label, op == 0x44 || op == 0x54 ? 100 : 10000, &cases, &cycles);
            if (r < 0) missing++;
            else bad += r;
        }
    }
    if (missing == 512 && !getenv("SNES_SST_REQUIRED")) {
        printf("no SingleStepTests in %s: run tests/fetch_test_roms.py --sst-snes\n", dir);
        return 77;
    }
    if (missing) fprintf(stderr, "%d of 512 files missing in %s: run tests/fetch_test_roms.py --sst-snes\n", missing, dir);
    printf("SingleStepTests: %ld cases, %ld cycles, %d files failed\n", cases, cycles, bad);
    return bad || missing;
}

/* ---- Hand-written checks ---- */

typedef struct { uint32_t address; uint8_t value; } Byte;

static void set_case(cpu65816_state init, cpu65816_state fin, const Byte *ram, int nram,
                     const Byte *ram_final, int nfinal) {
    Case *t = &test_case;
    t->initial = init;
    t->final = fin;
    t->ram_initial.n = t->ram_final.n = 0;
    for (int i = 0; i < nram; i++) mem_set(&t->ram_initial, ram[i].address, ram[i].value);
    mem_copy(&t->ram_final, &t->ram_initial);
    for (int i = 0; i < nfinal; i++) mem_set(&t->ram_final, ram_final[i].address, ram_final[i].value);
    t->ncycles = 0;
}

static void expect_cycle(uint32_t address, int value, cpu65816_cycle kind, int flags) {
    test_case.cycles[test_case.ncycles++] = (Cycle){address, (uint8_t)kind, (uint8_t)flags,
                                                    (uint8_t)(value < 0 ? 0 : value), value < 0};
}

static void test_program_bank_wrap(void) {
    test_name = "LDA immediate wraps within the program bank";
    cpu65816_state s = {.pc = 0xffff, .s = 0x1ff, .a = 0x5a00, .p = 0x30, .pbr = 0xfe, .e = true};
    cpu65816_state f = s;
    f.pc = 1; f.a = 0x5a80; f.p = 0xb0;
    set_case(s, f, (Byte[]){{0xfeffff, 0xa9}, {0xfe0000, 0x80}}, 2, NULL, 0);
    expect_cycle(0xfeffff, 0xa9, CPU65816_OPCODE, 7);
    expect_cycle(0xfe0000, 0x80, CPU65816_OPERAND, 7);
    CHECK(run_case(&test_case, test_name) == 0);
}

static void test_indexed_store_page_cross(void) {
    test_name = "STA absolute,X adds the index across the data bank boundary";
    cpu65816_state s = {.pc = 0x200, .s = 0x1ff, .a = 0x4321, .x = 1, .p = 0x10, .dbr = 0x12};
    cpu65816_state f = s;
    f.pc = 0x203;
    set_case(s, f, (Byte[]){{0x200, 0x9d}, {0x201, 0xff}, {0x202, 0xff}}, 3,
             (Byte[]){{0x130000, 0x21}, {0x130001, 0x43}}, 2);
    expect_cycle(0x200, 0x9d, CPU65816_OPCODE, 4);
    expect_cycle(0x201, 0xff, CPU65816_OPERAND, 4);
    expect_cycle(0x202, 0xff, CPU65816_OPERAND, 4);
    expect_cycle(0x12ff00, -1, CPU65816_IDLE, 4);
    expect_cycle(0x130000, 0x21, CPU65816_WRITE, 4);
    expect_cycle(0x130001, 0x43, CPU65816_WRITE, 4);
    CHECK(run_case(&test_case, test_name) == 0);
}

/* A plain bus for the checks below: every cycle traced as (type, address). */
typedef struct { cpu65816_cycle kind; uint32_t address; } Trace;
static struct {
    cpu65816_state cpu;
    Memory mem;
    Trace trace[64];
    int n;
    int irq_on_operand_201;  /* assert IRQ during the operand fetch at $000201 */
} machine;

static uint8_t machine_bus(void *context, cpu65816_cycle kind, uint32_t address, uint8_t data) {
    (void)context;
    if (machine.n < 64) machine.trace[machine.n++] = (Trace){kind, address};
    if (machine.irq_on_operand_201 && kind == CPU65816_OPERAND && address == 0x201)
        cpu65816_set_irq(&machine.cpu, true);
    if (kind == CPU65816_WRITE || kind == CPU65816_LOCK_WRITE) mem_set(&machine.mem, address, data);
    return mem_get(&machine.mem, address);
}

static void machine_start(cpu65816_state cpu, const Byte *mem, int n) {
    memset(&machine, 0, sizeof machine);
    machine.cpu = cpu;
    for (int i = 0; i < n; i++) mem_set(&machine.mem, mem[i].address, mem[i].value);
}

static void machine_step(void) { machine.n = 0; cpu65816_step(&machine.cpu, machine_bus, NULL); }

static int traced(const Trace *want, int n) {
    if (machine.n != n) return 0;
    for (int i = 0; i < n; i++)
        if (machine.trace[i].kind != want[i].kind || machine.trace[i].address != want[i].address) return 0;
    return 1;
}

static void test_5a22_indirect_x_pointer_wrap(void) {
    test_name = "the 5A22's (dp,X) pointer wraps in page 2";
    machine_start((cpu65816_state){.pc = 0x8000, .d = 0x11a, .x = 0xee, .s = 0x1ff, .dbr = 0x7f,
                                   .e = true, .p = 0x30, .wrap_indirect_x = true},
                  (Byte[]){{0x8000, 0xa1}, {0x8001, 0xf7}, {0x2ff, 0x34}, {0x200, 0x12}, {0x7f1234, 0x56}}, 5);
    machine_step();
    CHECK(machine.cpu.a == 0x56);
    CHECK(machine.n >= 3);
    if (machine.n >= 3) {
        const Trace *t = machine.trace + machine.n - 3;
        CHECK(t[0].kind == CPU65816_READ && t[0].address == 0x2ff);
        CHECK(t[1].kind == CPU65816_READ && t[1].address == 0x200);
        CHECK(t[2].kind == CPU65816_READ && t[2].address == 0x7f1234);
    }
}

static void test_reset_exits_stop(void) {
    test_name = "reset leaves STP";
    machine_start((cpu65816_state){.pc = 0x200, .pbr = 0x80, .dbr = 0x12, .d = 0x4567, .a = 0x9876,
                                   .s = 0x400, .x = 0x1234, .y = 0xfedc, .p = 0x09},
                  (Byte[]){{0x800200, 0xdb}, {0xfffc, 0x34}, {0xfffd, 0x12}}, 3);
    machine_step();
    CHECK(machine.cpu.stopped);
    cpu65816_set_irq(&machine.cpu, true);
    cpu65816_set_nmi(&machine.cpu, true);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_HALT, 0}}, 1));
    machine.n = 0;
    cpu65816_reset(&machine.cpu, machine_bus, NULL);
    CHECK(traced((Trace[]){{CPU65816_IDLE, 0x201}, {CPU65816_IDLE, 0x201}, {CPU65816_IDLE, 0x100},
                           {CPU65816_IDLE, 0x1ff}, {CPU65816_IDLE, 0x1fe},
                           {CPU65816_VECTOR, 0xfffc}, {CPU65816_VECTOR, 0xfffd}}, 7));
    const cpu65816_state *c = &machine.cpu;
    CHECK(c->pbr == 0 && c->pc == 0x1234 && c->p == 0x35 && c->s == 0x1fd);
    CHECK(c->dbr == 0 && c->d == 0 && c->a == 0x9876 && c->x == 0x34 && c->y == 0xdc);
    CHECK(c->e);
    CHECK(!(c->stopped || c->waiting || c->irq_latched || c->nmi_latched));
}

static void test_irq_entry_and_cli_delay(void) {
    test_name = "IRQ entry, one instruction after CLI";
    /* CLI, LDA #$42, then the IRQ */
    machine_start((cpu65816_state){.pc = 0x200, .pbr = 0x80, .s = 0x1ff, .p = 0x3c, .e = true},
                  (Byte[]){{0x800200, 0x58}, {0x800201, 0xa9}, {0x800202, 0x42}, {0xfffe, 0x00}, {0xffff, 0x60}}, 5);
    cpu65816_set_irq(&machine.cpu, true);
    machine_step();
    CHECK(!machine.cpu.irq_latched);
    machine_step();
    CHECK(machine.cpu.a == 0x42);
    CHECK(machine.cpu.irq_latched);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_OPCODE, 0x800203}, {CPU65816_IDLE, 0x800203},
                           {CPU65816_WRITE, 0x1ff}, {CPU65816_WRITE, 0x1fe}, {CPU65816_WRITE, 0x1fd},
                           {CPU65816_VECTOR, 0xfffe}, {CPU65816_VECTOR, 0xffff}}, 7));
    CHECK(mem_get(&machine.mem, 0x1ff) == 0x02 && mem_get(&machine.mem, 0x1fe) == 0x03
          && mem_get(&machine.mem, 0x1fd) == 0x28);
    CHECK(machine.cpu.pbr == 0 && machine.cpu.pc == 0x6000 && machine.cpu.p == 0x34);
}

static void test_nmi_wins_and_rti_restores_native_state(void) {
    test_name = "NMI before IRQ, RTI back to native mode";
    machine_start((cpu65816_state){.pc = 0x200, .pbr = 0x80, .s = 0x1ff, .p = 0x08},
                  (Byte[]){{0x800200, 0xea}, {0xffea, 0x00}, {0xffeb, 0x60}, {0x6000, 0x40}}, 4);
    cpu65816_set_nmi(&machine.cpu, true);
    cpu65816_set_nmi(&machine.cpu, false);
    cpu65816_set_irq(&machine.cpu, true);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_OPCODE, 0x800200}, {CPU65816_OPCODE, 0x800201}}, 2));
    CHECK(machine.cpu.irq_latched && machine.cpu.nmi_latched);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_OPCODE, 0x800201}, {CPU65816_IDLE, 0x800201},
                           {CPU65816_WRITE, 0x1ff}, {CPU65816_WRITE, 0x1fe}, {CPU65816_WRITE, 0x1fd},
                           {CPU65816_WRITE, 0x1fc}, {CPU65816_VECTOR, 0xffea}, {CPU65816_VECTOR, 0xffeb}}, 8));
    CHECK(mem_get(&machine.mem, 0x1ff) == 0x80 && mem_get(&machine.mem, 0x1fe) == 0x02
          && mem_get(&machine.mem, 0x1fd) == 0x01 && mem_get(&machine.mem, 0x1fc) == 0x08);
    machine_step();
    const cpu65816_state *c = &machine.cpu;
    CHECK(c->pbr == 0x80 && c->pc == 0x201 && c->p == 0x08 && c->s == 0x1ff);
    CHECK(c->irq_latched);
}

static void test_irq_in_last_cycle_waits_for_next_poll(void) {
    test_name = "an IRQ in an instruction's last cycle waits for the next";
    machine_start((cpu65816_state){.pc = 0x200, .p = 0x30},
                  (Byte[]){{0x200, 0xa9}, {0x201, 0}, {0x202, 0xea}}, 3);
    machine.irq_on_operand_201 = 1;
    machine_step();
    CHECK(!machine.cpu.irq_latched);
    machine_step();
    CHECK(machine.cpu.irq_latched);
}

static void test_wai_wakes_on_masked_irq(void) {
    test_name = "WAI wakes on a masked IRQ";
    machine_start((cpu65816_state){.pc = 0x200, .p = 0x34}, (Byte[]){{0x200, 0xcb}, {0x201, 0xea}}, 2);
    machine_step();
    CHECK(machine.cpu.waiting);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_HALT, 0}}, 1));
    cpu65816_set_irq(&machine.cpu, true);
    machine_step();
    CHECK(traced((Trace[]){{CPU65816_IDLE, 0x201}, {CPU65816_IDLE, 0x201}}, 2));
    CHECK(!(machine.cpu.waiting || machine.cpu.irq_latched));
    machine_step();
    CHECK(machine.cpu.pc == 0x202);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "sst")) return single_step(argv[2]);
    if (argc != 1) { fprintf(stderr, "usage: %s [sst DIR]\n", argv[0]); return 2; }
    test_program_bank_wrap();
    test_indexed_store_page_cross();
    test_5a22_indirect_x_pointer_wrap();
    test_reset_exits_stop();
    test_irq_entry_and_cli_delay();
    test_nmi_wins_and_rti_restores_native_state();
    test_irq_in_last_cycle_waits_for_next_poll();
    test_wai_wakes_on_masked_irq();
    printf("%s\n", failures ? "FAILED" : "65816 checks passed");
    return failures != 0;
}
