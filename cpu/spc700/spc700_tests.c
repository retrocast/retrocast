/* SingleStepTests/spc700 v1 against the SPC700 core.
 *
 *   spc700_tests sst DIR   every opcode's file in DIR (tests/fetch_test_roms.py
 *                          --sst-snes); exits 77 (skipped) when DIR has none,
 *                          unless SNES_SST_REQUIRED is set
 *
 * Packed format (little endian): u32 count; per test: initial and final state,
 * each u16 pc, u8 a, x, y, sp, psw, u16 nram, nram x (u16 address, u8 value);
 * u16 ncycles, ncycles x (u16 address, u8 value, u8 type | no value << 2
 * | no address << 3). Wait cycles have no address; some reads have no value.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "spc700.h"

#define MAX_RAM 65536
#define MAX_CYCLES 65536

typedef struct { uint16_t address[MAX_RAM]; uint8_t value[MAX_RAM]; int n; } Memory;
typedef struct { uint16_t address; uint8_t value, kind, no_value, no_address; } Cycle;

static int mem_find(const Memory *m, uint16_t address) {
    for (int i = 0; i < m->n; i++)
        if (m->address[i] == address) return i;
    return -1;
}

static void mem_set(Memory *m, uint16_t address, uint8_t value) {
    int i = mem_find(m, address);
    if (i < 0) {
        i = m->n++;  /* at most 65,536 addresses */
        m->address[i] = address;
    }
    m->value[i] = value;
}

static void mem_copy(Memory *to, const Memory *from) {
    to->n = from->n;
    memcpy(to->address, from->address, from->n * sizeof from->address[0]);
    memcpy(to->value, from->value, from->n * sizeof from->value[0]);
}

static struct {
    spc700_state initial, final;
    Memory ram_initial, ram_final;
    Cycle cycles[MAX_CYCLES];
    int ncycles;
} t;

static struct {
    Memory ram;
    Cycle trace[MAX_CYCLES];
    int n;
} run;

static uint8_t bus(void *context, spc700_cycle kind, uint16_t address, uint8_t data) {
    (void)context;
    if (kind == SPC700_WRITE) mem_set(&run.ram, address, data);
    else if (kind == SPC700_READ) {
        int i = mem_find(&run.ram, address);
        data = i < 0 ? 0 : run.ram.value[i];
    }
    if (run.n == MAX_CYCLES) { fprintf(stderr, "too many cycles\n"); exit(2); }
    run.trace[run.n++] = (Cycle){kind == SPC700_IDLE ? 0 : address, data, (uint8_t)kind, 0, kind == SPC700_IDLE};
    return data;
}

static int run_case(const char *name) {
    spc700_state cpu = t.initial;
    mem_copy(&run.ram, &t.ram_initial);
    run.n = 0;
    spc700_step(&cpu, bus, NULL);
    while ((cpu.sleeping || cpu.stopped) && run.n < t.ncycles)  /* the corpus repeats the halted bus pattern */
        spc700_step(&cpu, bus, NULL);
    if (run.n != t.ncycles) { fprintf(stderr, "%s: %d cycles, expected %d\n", name, run.n, t.ncycles); return 1; }
    for (int i = 0; i < run.n; i++) {
        const Cycle *a = &run.trace[i], *e = &t.cycles[i];
        if (a->kind != e->kind || a->no_address != e->no_address || a->address != e->address
            || (!e->no_value && a->value != e->value)) {
            fprintf(stderr, "%s: cycle %d: type %d at %04X value %02X, expected type %d at %04X value %02X%s\n",
                    name, i, a->kind, a->address, a->value, e->kind, e->address, e->value, e->no_value ? " (any)" : "");
            return 1;
        }
    }
    const spc700_state *f = &t.final;
#define REG(r) if (cpu.r != f->r) { fprintf(stderr, "%s: " #r " %X, expected %X\n", name, (unsigned)cpu.r, (unsigned)f->r); return 1; }
    REG(pc) REG(a) REG(x) REG(y) REG(sp) REG(psw)
#undef REG
    if (run.ram.n != t.ram_final.n) { fprintf(stderr, "%s: %d RAM bytes touched, expected %d\n", name, run.ram.n, t.ram_final.n); return 1; }
    for (int i = 0; i < t.ram_final.n; i++) {
        int j = mem_find(&run.ram, t.ram_final.address[i]);
        if (j < 0 || run.ram.value[j] != t.ram_final.value[i]) {
            fprintf(stderr, "%s: RAM %04X differs\n", name, t.ram_final.address[i]);
            return 1;
        }
    }
    return 0;
}

static const uint8_t *p, *end;
static int short_file;

static uint32_t rd(int bytes) {
    uint32_t v = 0;
    if (end - p < bytes) { short_file = 1; return 0; }
    for (int i = 0; i < bytes; i++) v |= (uint32_t)p[i] << (8 * i);
    p += bytes;
    return v;
}

static void read_state(spc700_state *s, Memory *m) {
    memset(s, 0, sizeof *s);
    s->pc = rd(2); s->a = rd(1); s->x = rd(1); s->y = rd(1); s->sp = rd(1); s->psw = rd(1);
    m->n = rd(2);
    for (int i = 0; i < m->n; i++) {
        m->address[i] = rd(2);
        m->value[i] = rd(1);
    }
}

static int sst_file(const char *path, int op, long *cases, long *cycles) {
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
    if (count != 1000) { fprintf(stderr, "%s: %" PRIu32 " tests, expected 1000\n", path, count); bad = 1; }
    for (uint32_t i = 0; i < count && !bad && !short_file; i++) {
        read_state(&t.initial, &t.ram_initial);
        read_state(&t.final, &t.ram_final);
        t.ncycles = rd(2);
        for (int c = 0; c < t.ncycles; c++) {
            uint16_t address = rd(2);
            uint8_t value = rd(1), bits = rd(1);
            t.cycles[c] = (Cycle){address, value, bits & 3, (bits >> 2) & 1, (bits >> 3) & 1};
        }
        if (short_file) break;
        char name[32];
        snprintf(name, sizeof name, "%02x #%" PRIu32, op, i);
        bad = run_case(name);
        ++*cases;
        *cycles += t.ncycles;
    }
    if (short_file || (!bad && p != end)) { fprintf(stderr, "%s: damaged file\n", path); bad = 1; }
    free(buf);
    return bad;
}

int main(int argc, char **argv) {
    if (argc != 3 || strcmp(argv[1], "sst")) { fprintf(stderr, "usage: %s sst DIR\n", argv[0]); return 2; }
    long cases = 0, cycles = 0;
    int bad = 0, missing = 0;
    for (int op = 0; op < 256; op++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%02x.bin", argv[2], op);
        int r = sst_file(path, op, &cases, &cycles);
        if (r < 0) missing++;
        else bad += r;
    }
    if (missing == 256 && !getenv("SNES_SST_REQUIRED")) {
        printf("no SingleStepTests in %s: run tests/fetch_test_roms.py --sst-snes\n", argv[2]);
        return 77;
    }
    if (missing) fprintf(stderr, "%d of 256 files missing in %s: run tests/fetch_test_roms.py --sst-snes\n", missing, argv[2]);
    printf("SPC700 SingleStepTests: %ld cases, %ld cycles, %d files failed\n", cases, cycles, bad);
    return bad || missing;
}
