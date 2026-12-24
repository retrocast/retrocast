/* VR4300 tests.
 *   vr4300_tests                 the built-in checks
 *   vr4300_tests dillon DIR      dillonb's n64-tests: each ROM's result in r30
 * The test ROMs run on a bare bus: 8 MB of RDRAM, SP memory, the
 * cartridge and the PI's DMA. (n64-systemtest needs the whole machine:
 * n64_headless runs it.) Exit 77 skips (no data), unless
 * SST_REQUIRED is set. */
#include "vr4300.h"
#include "vr4300_float.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

static uint8_t rdram[8 << 20], sp[0x2000];
static uint32_t pi_dram, pi_cart;
static uint8_t *rom;
static size_t rom_size;

static uint64_t get_be(const uint8_t *p, unsigned size)
{
    uint64_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | p[i];
    return v;
}

static void put_be(uint8_t *p, uint64_t v, unsigned size)
{
    for (unsigned i = size; i-- > 0; v >>= 8) p[i] = (uint8_t)v;
}

static vr4300 cpu;

static uint64_t bus_read(void *context, uint32_t a, unsigned size)
{
    (void)context;
    if (a < sizeof rdram) return get_be(rdram + a, size);
    if (a >= 0x04000000 && a < 0x04002000) return get_be(sp + (a & 0x1fff), size);
    if (a >= 0x10000000 && a - 0x10000000 + size <= rom_size) return get_be(rom + (a - 0x10000000), size);
    return 0;  /* the PI's status among them: never busy */
}

static void bus_write(void *context, uint32_t a, uint64_t v, unsigned size)
{
    (void)context;
    if (a < sizeof rdram) {
        put_be(rdram + a, v, size);
        vr4300_ram_written(&cpu, a, size);
    } else if (a >= 0x04000000 && a < 0x04002000) {
        put_be(sp + (a & 0x1fff), v, size);
    } else if (a == 0x04600000) {
        pi_dram = (uint32_t)v & 0xfffffe;
    } else if (a == 0x04600004) {
        pi_cart = (uint32_t)v & 0xfffffffe;
    } else if (a == 0x0460000c) {  /* the PI's DMA from the cartridge, at once */
        for (uint32_t i = 0; i <= ((uint32_t)v & 0xffffff); ++i) {
            uint32_t from = pi_cart + i - 0x10000000;
            if (pi_dram + i < sizeof rdram) rdram[pi_dram + i] = from < rom_size ? rom[from] : 0;
        }
        if (pi_dram < sizeof rdram) vr4300_ram_written(&cpu, pi_dram, ((uint32_t)v & 0xffffff) + 1 < sizeof rdram - pi_dram ? ((uint32_t)v & 0xffffff) + 1 : sizeof rdram - pi_dram);
    }
}

static const vr4300_bus bus = {bus_read, bus_write, NULL, rdram};

/* -- built-in checks: a few words in RDRAM, run from kseg0 ------------ */

static void program(const uint32_t *words, unsigned n)
{
    memset(rdram, 0, 0x2000);
    for (unsigned i = 0; i < n; ++i) put_be(rdram + 0x1000 + 4 * i, words[i], 4);
    vr4300_reset(&cpu, bus);
    cpu.pc = 0xffffffff80001000ull;
    cpu.next = cpu.pc + 4;
}

static bool test_delay_slot(void)
{
    const uint32_t words[] = {
        0x24010001,  /* addiu r1, r0, 1 */
        0x10000002,  /* b +2 (to 0x1010) */
        0x24020002,  /* addiu r2, r0, 2: the delay slot runs */
        0x24030003,  /* addiu r3, r0, 3: skipped */
        0x50000002,  /* beql r0, r0... at 0x1010: taken */
        0x24040004,  /* addiu r4: its delay slot runs */
        0x00000000,
        0x54000002,  /* bnel r0, r0 at 0x101c: not taken, so its slot is skipped */
        0x24050005,  /* addiu r5: skipped */
        0x24060006,  /* addiu r6: runs */
    };
    program(words, 10);
    for (int i = 0; i < 7; ++i) vr4300_step(&cpu);
    CHECK(cpu.r[1] == 1 && cpu.r[2] == 2 && cpu.r[3] == 0 && cpu.r[4] == 4);
    CHECK(cpu.r[5] == 0 && cpu.r[6] == 6);
    return true;
}

static bool test_exceptions(void)
{
    const uint32_t words[] = {
        0x3c017fff,  /* lui r1, 0x7fff */
        0x3421ffff,  /* ori r1, r1, 0xffff */
        0x10000001,  /* b +1 */
        0x20220001,  /* addi r2, r1, 1: overflows in the delay slot */
    };
    program(words, 4);
    for (int i = 0; i < 4; ++i) vr4300_step(&cpu);
    CHECK(cpu.r[2] == 0);
    CHECK(cpu.pc == 0xffffffff80000180ull);
    CHECK(((cpu.cop0[13] >> 2) & 31) == 12);                    /* overflow */
    CHECK(cpu.cop0[13] >> 31);                                   /* in a delay slot */
    CHECK(cpu.cop0[14] == 0xffffffff80001008ull);                /* EPC: the branch */
    CHECK(cpu.cop0[12] & 2);                                     /* EXL */
    return true;
}

static bool test_tlb_refill(void)
{
    const uint32_t words[] = {
        0x8c014000,  /* lw r1, 0x4000(r0): kuseg, not mapped (the zeroed entries map page 0) */
    };
    program(words, 1);
    vr4300_step(&cpu);
    CHECK(cpu.pc == 0xffffffff80000000ull);                      /* the refill vector */
    CHECK(((cpu.cop0[13] >> 2) & 31) == 2 && cpu.cop0[8] == 0x4000);
    return true;
}

/* A page found once is found again until the TLB or the ASID changes. */
static bool test_tlb_pages(void)
{
    const uint32_t words[] = {
        0x8c014000,  /* lw r1, 0x4000(r0) */
        0x8c024000,  /* lw r2, 0x4000(r0) */
        0x42000002,  /* tlbwi: the page elsewhere */
        0x8c034000,  /* lw r3, 0x4000(r0) */
        0xac004000,  /* sw r0, 0x4000(r0): not writable */
    };
    for (unsigned way = 0; way < 2; ++way) {
        program(words, 5);
        put_be(rdram + 0x3000, 0x33, 4);
        put_be(rdram + 0x5000, 0x55, 4);
        cpu.tlb[0] = (vr4300_tlb){0x4000, {3 << 6 | 2, 0}, 0};
        cpu.cop0[2] = 5 << 6 | 2;                                /* EntryLo0; Index is 0 */
        cpu.cop0[10] = 0x4000;                                   /* EntryHi */
        vr4300_step(&cpu);
        vr4300_step(&cpu);
        CHECK(cpu.r[1] == 0x33 && cpu.r[2] == 0x33);
        if (way) cpu.cop0[10] |= 7;                              /* another ASID: a miss */
        else vr4300_step(&cpu);
        if (way) cpu.pc += 4, cpu.next += 4;
        vr4300_step(&cpu);
        CHECK(cpu.r[3] == (way ? 0 : 0x55) && (((cpu.cop0[13] >> 2) & 31) == 2) == (way == 1));
        if (way) continue;
        vr4300_step(&cpu);
        CHECK(((cpu.cop0[13] >> 2) & 31) == 1);                  /* modified */
    }
    return true;
}

/* A write stays in the data cache until it is written back; code stays as it was until invalidated. */
static bool test_caches(void)
{
    const uint32_t words[] = {
        0x3c018000,  /* lui r1, 0x8000 */
        0x3c02a000,  /* lui r2, 0xa000: the same, not cached */
        0x24030077,  /* addiu r3, r0, 0x77 */
        0xac231800,  /* sw r3, 0x1800(r1) */
        0x8c441800,  /* lw r4, 0x1800(r2): RAM, still 0 */
        0xbc391800,  /* cache hit write back (data) */
        0x8c451800,  /* lw r5, 0x1800(r2) */
        0xac431800,  /* sw r3, 0x1800(r2) */
        0xac431028,  /* sw r3, 0x1028(r2): over the word at 0x1028, whose line is there */
        0xbc301020,  /* cache hit invalidate (code) */
        0x24060001,  /* addiu r6, r0, 1: at 0x1028; its line filled again, it is 0x77: no such function */
    };
    program(words, 11);
    for (int i = 0; i < 4; ++i) vr4300_step(&cpu);
    CHECK(cpu.cache.dirty[0x1800 >> 4] && !rdram[0x1803]);
    for (int i = 0; i < 5; ++i) vr4300_step(&cpu);
    CHECK(cpu.r[4] == 0 && cpu.r[5] == 0x77 && rdram[0x102b] == 0x77);
    CHECK(cpu.cache.itag[0x1020 >> 5] && !cpu.cache.same[0x1020 >> 5]);  /* recompiled code may not run there */
    vr4300 kept = cpu;
    cpu.pc += 4, cpu.next += 4;                                  /* without the invalidate: the old word */
    vr4300_step(&cpu);
    CHECK(cpu.r[6] == 1);
    cpu = kept;
    vr4300_step(&cpu);
    vr4300_step(&cpu);
    CHECK(cpu.r[6] == 0 && ((cpu.cop0[13] >> 2) & 31) == VR4300_EXC_RI);
    return true;
}

static bool test_timer(void)
{
    const uint32_t words[] = {
        0x2401001a,  /* addiu r1, r0, 26 */
        0x40815800,  /* mtc0 r1, Compare */
    };
    program(words, 2);
    while (cpu.cycles < 52) vr4300_step(&cpu);
    CHECK(cpu.cycles == 52 && !(cpu.cop0[13] & 0x8000));
    vr4300_step(&cpu);                                           /* Count reaches 26 after 52 cycles, Cause shows it one later */
    CHECK(cpu.cop0[13] & 0x8000);
    return true;
}

/* An idle loop skipped to `until` ends as one stepped through. */
static bool test_idle(void)
{
    static const struct { uint32_t loop, pc; } loops[] = {
        {0x1000ffff, 0x80001000},  /* b self */
        {0x08000400, 0x80001000},  /* j self */
        {0x1000ffff, 0x00001000},  /* b self, mapped */
        {0x1000ffff, 0x8000101c},  /* b self, its slot in the next line */
        {0x08000401, 0x80001000},  /* j to the slot: not idle */
    };
    for (unsigned i = 0; i < 5; ++i) for (uint64_t end = 140; end < 150; ++end) {
        program(&loops[i].loop, 1);
        put_be(rdram + (loops[i].pc & 0x1fff), loops[i].loop, 4);
        if (loops[i].pc & 31) put_be(rdram + 0x1000, 0, 4);
        cpu.pc = (uint64_t)(int64_t)(int32_t)loops[i].pc;
        cpu.next = cpu.pc + 4;
        cpu.tlb[0].lo[0] = cpu.tlb[0].lo[1] = 7;                 /* page 0, valid */
        cpu.tlb[0].lo[1] |= 1 << 6;
        vr4300 stepped = cpu;
        stepped.until = 0;                                       /* no skipping */
        unsigned steps = 0;
        while (stepped.cycles < end) vr4300_step(&stepped);
        cpu.until = end;
        for (; cpu.cycles < end; ++steps) vr4300_step(&cpu);
        stepped.until = end;
        CHECK(!memcmp(&stepped, &cpu, sizeof cpu));
        CHECK((steps < 7) == (i < 4));
    }
    return true;
}

static bool test_fpu(void)
{
    const uint32_t words[] = {
        0x3c013f80,  /* lui r1, 0x3f80: 1.0f */
        0x44810000,  /* mtc1 r1, f0 */
        0x46000040,  /* add.s f1, f0, f0 */
        0x44020800,  /* mfc1 r2, f1 */
        0x46000003,  /* div.s f0, f0, f0... (1/1) */
        0x44800800,  /* mtc1 r0, f1 */
        0x46010083,  /* div.s f2, f0, f1: 1/0 */
        0x4442f800,  /* cfc1 r2... into r2? no: cfc1 r2, f31 */
    };
    program(words, 8);
    cpu.cop0[12] |= 1u << 26;                                    /* FR: 32 registers */
    for (int i = 0; i < 4; ++i) vr4300_step(&cpu);
    CHECK(cpu.r[2] == 0x40000000);                               /* 2.0f */
    for (int i = 0; i < 4; ++i) vr4300_step(&cpu);
    CHECK(cpu.r[2] & 0x20);                                      /* the division-by-zero flag */
    return true;
}

/* What an instruction costs after another: the interlocks, quick FPU operands, exceptions. */
static bool test_pipeline(void)
{
    static const struct { uint32_t first, second; unsigned cycles; } pairs[] = {
        {0x8c220000, 0x24430000, 3},  /* lw r2; addiu r3, r2 */
        {0x8c220000, 0x24020000, 3},  /* addiu r2, r0: written, and still waits */
        {0x8c220000, 0x24630000, 2},  /* addiu r3, r3 */
        {0x8c220000, 0x00001012, 2},  /* mflo r2 */
        {0x8c200000, 0x24030000, 2},  /* lw r0; addiu r3, r0 */
        {0x40026000, 0x24430000, 3},  /* mfc0 r2, Status; addiu r3, r2 */
        {0x8c240000, 0x40800000, 4},  /* lw r4; mtc0 r0, Index: its rs is 4 */
        {0x8c220000, 0xc4220000, 2},  /* lwc1 f2, (r1): rt is the FPU's */
        {0x46020080, 0x46022100, 7},  /* add.s f2, f0, f2; add.s f4, f4, f2 */
        {0x46020080, 0x46002100, 6},  /* add.s f4, f4, f0 */
        {0x46020082, 0x46002102, 7},  /* mul.s f2, f0, f2; mul.s f4, f4, f0 (3 * 1): quick */
        {0x54210001, 0x00000000, 2},  /* bnel r1, r1: not taken, its slot takes a cycle */
        {0x0000000d, 0x00000000, 4},  /* break, before the handler */
    };
    for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; ++i) {
        const uint32_t words[] = {0x3c018000, 0x8c200000, pairs[i].first, pairs[i].second};
        program(words, 4);
        cpu.cop0[12] |= 1u << 26;                                /* FR */
        cpu.fpr[0] = i == 10 ? 0x40400000 : 0x3fc00000;          /* 3 or 1.5 */
        cpu.fpr[2] = cpu.fpr[4] = 0x40400000;
        if (i == 10) cpu.fpr[4] = 0x3f800000;
        for (int k = 0; k < 2; ++k) vr4300_step(&cpu);           /* both lines are there now */
        const uint64_t before = cpu.cycles;
        cpu.until = before + pairs[i].cycles;
        vr4300 batch = cpu;
        vr4300_run(&batch);
        vr4300_step(&cpu);
        if (i < 11) vr4300_step(&cpu);
        if (cpu.cycles - before != pairs[i].cycles) printf("pair %u: %u cycles\n", i, (unsigned)(cpu.cycles - before));
        CHECK(cpu.cycles - before == pairs[i].cycles);
        CHECK(!memcmp(&batch, &cpu, sizeof cpu));
    }
    return true;
}

static int builtin(void)
{
    if (!test_delay_slot() || !test_exceptions() || !test_tlb_refill() || !test_tlb_pages() || !test_caches() || !test_timer() || !test_idle() || !test_fpu() || !test_pipeline()) return 1;
    puts("VR4300: 9 checks passed");
    return 0;
}

/* -- test ROMs ------------------------------------------------------- */

static int skip(const char *why)
{
    printf("skipped: %s\n", why);
    return getenv("SST_REQUIRED") ? 1 : 77;
}

static bool load_rom(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    free(rom);
    fseek(f, 0, SEEK_END);
    rom_size = (size_t)ftell(f);
    rewind(f);
    rom = malloc(rom_size);
    bool ok = rom && fread(rom, 1, rom_size, f) == rom_size && rom_size >= 0x1000;
    fclose(f);
    return ok;
}

/* As the boot code leaves it: 1 MB of the cartridge from 0x1000 copied to
 * RDRAM, the stack in SP memory, the game's entry point from the header. */
static void boot(void)
{
    memset(rdram, 0, sizeof rdram);
    memset(sp, 0, sizeof sp);
    memcpy(sp, rom, 0x1000);
    size_t n = rom_size - 0x1000 < 0x100000 ? rom_size - 0x1000 : 0x100000;
    uint32_t entry = (uint32_t)get_be(rom + 8, 4);
    memcpy(rdram + (entry & 0x7fffff), rom + 0x1000, n);
    put_be(rdram + 0x318, sizeof rdram, 4);                      /* the RAM size, where libultra keeps it */
    vr4300_reset(&cpu, bus);
    cpu.r[29] = 0xffffffffa4001ff0ull;
    cpu.pc = (uint64_t)(int64_t)(int32_t)entry;
    cpu.next = cpu.pc + 4;
}

static int dillon(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) return skip("no dillonb n64-tests (python tests/fetch_test_roms.py --n64)");
    char names[64][64];
    unsigned count = 0, failed = 0;
    struct dirent *e;
    while ((e = readdir(d)) && count < 64) {
        size_t n = strlen(e->d_name);
        if (n > 4 && n < 64 && !strcmp(e->d_name + n - 4, ".z64")) strcpy(names[count++], e->d_name);
    }
    closedir(d);
    if (!count) return skip("the dillonb folder is empty");
    qsort(names, count, sizeof names[0], (int (*)(const void *, const void *))strcmp);
    for (unsigned i = 0; i < count; ++i) {
        char path[4200];
        snprintf(path, sizeof path, "%.4000s/%.63s", dir, names[i]);
        if (!load_rom(path)) {
            printf("%s: cannot read\n", names[i]);
            ++failed;
            continue;
        }
        boot();
        unsigned long steps = 0;
        while (!cpu.r[30] && steps < 50000000) {
            vr4300_step(&cpu);
            ++steps;
        }
        if (cpu.r[30] != UINT64_MAX) {
            printf("%s: failed, r30 = %lld after %lu instructions\n", names[i], (long long)cpu.r[30], steps);
            ++failed;
        }
    }
    printf("dillonb n64-tests: %u of %u passed\n", count - failed, count);
    return failed != 0;
}

/* vr4300_float.h's software gives the host's results and flags: random operands, near each other's
 * exponents or anywhere, with few bits set or many, and the edges. */
static uint64_t random64(void)
{
    static uint64_t x = 88172645463325252ull;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    return x * 2685821657736338717ull;
}

static double operand(bool wide, double other)
{
    static const double edge[] = {0, 1, 2, 3, 0.5, FLT_MIN, FLT_MAX, FLT_TRUE_MIN, DBL_MIN, DBL_MAX, DBL_TRUE_MIN, 0x1p24, 0x1p53, 0x1p-149, 0x1p-150, INFINITY};
    const uint64_t r = random64(), bits = random64() & (r & 1 ? ~0ull : random64() & random64() & random64());
    const int top = wide ? 1023 : 127, low = wide ? -1074 : -149;
    double v = ldexp(1 + (double)(bits >> 12) * 0x1p-52, low + (int)((r >> 8) % (unsigned)(top - low + 1)));
    if ((r >> 2 & 3) == 0) v = edge[(r >> 40) % (sizeof edge / sizeof *edge)];
    if ((r >> 2 & 3) == 1 && isfinite(other) && other != 0) v = ldexp(v, ilogb(other) - (isfinite(v) && v != 0 ? ilogb(v) : 0) + (int)((r >> 32) % 7) - 3);
    if (r >> 63) v = -v;
    return wide ? v : (float)v;
}

static bool arithmetic(void)
{
#define SAME(call, type, format, a, b) do { \
        type host, soft, *out = &host; \
        const int f = host_##call; \
        out = &soft; \
        const int g = soft_##call; \
        if (f != g || (isnan(host) ? !isnan(soft) : memcmp(&host, &soft, sizeof host))) \
            return printf("FAIL %s, mode %u, op %u, " format ", " format ": %a, flags %x; the host %a, %x\n", #call, mode, op, a, b, soft, (unsigned)g, host, (unsigned)f), false; \
    } while (0)
    for (unsigned i = 0; i < 4000000; ++i) {
        const unsigned mode = i & 3, op = i / 4 % 6;
        const double a = operand(true, 0), b = operand(true, a), c = operand(false, 0), d = operand(false, c);
        const double e = i & 8 || a == 0 || !isfinite(a) ? a : ldexp(a, -ilogb(a) - 155 + (int)(random64() % 290));  /* what a float holds, and a little more */
        const int64_t n = (int64_t)(random64() >> random64() % 64) * (i & 4 ? 1 : -1);
        SAME(op64(mode, op, a, b, out), double, "%a", a, b);
        SAME(op32(mode, op, (float)c, (float)d, out), float, "%a", c, d);
        SAME(to32(mode, e, out), float, "%a", e, 0.0);
        SAME(int_to32(mode, n, out), float, "%lld", (long long)n, 0ll);
        SAME(int_to64(mode, n, out), double, "%lld", (long long)n, 0ll);
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "dillon")) return dillon(argv[2]);
    return builtin() || !arithmetic();
}
