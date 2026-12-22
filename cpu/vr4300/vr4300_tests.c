/* VR4300 tests.
 *   vr4300_tests                 the built-in checks
 *   vr4300_tests dillon DIR      dillonb's n64-tests: each ROM's result in r30
 *   vr4300_tests systemtest ROM  n64-systemtest: its report through the ISViewer port
 * The test ROMs run on a bare bus: 8 MB of RDRAM, SP memory, the
 * cartridge and the ISViewer's buffer. Exit 77 skips (no data), unless
 * SST_REQUIRED is set. */
#include "vr4300.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

static uint8_t rdram[8 << 20], sp[0x2000], isv[0x10000];
static uint32_t pi_dram, pi_cart;
static uint8_t *rom;
static size_t rom_size;
static char text[1 << 20];
static size_t text_length;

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

static uint64_t bus_read(void *context, uint32_t a, unsigned size)
{
    (void)context;
    if (a < sizeof rdram) return get_be(rdram + a, size);
    if (a >= 0x04000000 && a < 0x04002000) return get_be(sp + (a & 0x1fff), size);
    if (a >= 0x13ff0000 && a < 0x14000000) return get_be(isv + (a & 0xffff), size);
    if (a >= 0x10000000 && a - 0x10000000 + size <= rom_size) return get_be(rom + (a - 0x10000000), size);
    return 0;  /* the PI's status among them: never busy */
}

static void bus_write(void *context, uint32_t a, uint64_t v, unsigned size)
{
    (void)context;
    if (a < sizeof rdram) {
        put_be(rdram + a, v, size);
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
    } else if (a >= 0x13ff0000 && a < 0x14000000) {
        put_be(isv + (a & 0xffff), v, size);
        if ((a & 0xffff) == 0x14) {  /* the length: the buffer at 0x20 is printed */
            uint32_t n = (uint32_t)v;
            if (n > sizeof isv - 0x20) n = sizeof isv - 0x20;
            if (text_length + n < sizeof text) {
                memcpy(text + text_length, isv + 0x20, n);
                text_length += n;
                text[text_length] = 0;
            }
        }
    }
}

static const vr4300_bus bus = {bus_read, bus_write, NULL};
static vr4300 cpu;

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

static bool test_timer(void)
{
    const uint32_t words[] = {0, 0, 0, 0, 0, 0, 0, 0};
    program(words, 8);
    cpu.cop0[11] = 2;                                            /* Compare */
    for (int i = 0; i < 3; ++i) vr4300_step(&cpu);
    CHECK(!(cpu.cop0[13] & 0x8000));
    vr4300_step(&cpu);                                           /* Count reaches 2 after 4 cycles */
    CHECK(cpu.cop0[13] & 0x8000);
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

static int builtin(void)
{
    if (!test_delay_slot() || !test_exceptions() || !test_tlb_refill() || !test_timer() || !test_fpu()) return 1;
    puts("VR4300: 5 checks passed");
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
static void boot_clear(void)
{
    memset(rdram, 0, sizeof rdram);
    memset(sp, 0, sizeof sp);
}

static void boot_cpu(uint32_t entry)
{
    put_be(rdram + 0x318, sizeof rdram, 4);                      /* the RAM size, where libultra keeps it */
    vr4300_reset(&cpu, bus);
    cpu.r[29] = 0xffffffffa4001ff0ull;
    cpu.pc = (uint64_t)(int64_t)(int32_t)entry;
    cpu.next = cpu.pc + 4;
    text_length = 0;
    text[0] = 0;
}

static void boot(void)
{
    boot_clear();
    memcpy(sp, rom, 0x1000);
    size_t n = rom_size - 0x1000 < 0x100000 ? rom_size - 0x1000 : 0x100000;
    uint32_t entry = (uint32_t)get_be(rom + 8, 4);
    memcpy(rdram + (entry & 0x7fffff), rom + 0x1000, n);
    boot_cpu(entry);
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

/* What libdragon's IPL3 does: find the ELF in the cartridge, 256-byte
 * aligned after 0x1000, copy its segments to RDRAM, leave the RAM size and
 * the ELF's offset in DMEM and jump to its entry point. */
static bool load_elf(void)
{
    size_t elf = 0x1000;
    while (elf + 64 <= rom_size && (memcmp(rom + elf, "\177ELF", 4) || rom[elf + 5] != 2)) elf += 256;
    if (elf + 64 > rom_size || (rom[elf + 4] != 1 && rom[elf + 4] != 2)) return false;
    const uint8_t *e = rom + elf;
    bool wide = e[4] == 2;  /* ELF64: the same fields, wider */
    unsigned w = wide ? 8 : 4;
    size_t size = rom_size - elf, ph = (size_t)get_be(e + (wide ? 32 : 28), w);
    unsigned phsize = (unsigned)get_be(e + (wide ? 54 : 42), 2), phn = (unsigned)get_be(e + (wide ? 56 : 44), 2);
    if (phsize < (wide ? 56u : 32u) || ph > size || (size_t)phn * phsize > size - ph) return false;
    boot_clear();
    for (unsigned i = 0; i < phn; ++i) {
        const uint8_t *h = e + ph + i * phsize;
        uint64_t off = get_be(h + (wide ? 8 : 4), w), filesz = get_be(h + (wide ? 32 : 16), w);
        uint32_t at = (uint32_t)get_be(h + (wide ? 16 : 8), w) & 0x7fffff;
        if (get_be(h, 4) != 1 || !filesz || at < 0x400) continue;  /* PT_LOAD with contents, not the ELF's own headers */
        if (off > size || filesz > size - off || filesz > sizeof rdram - at) return false;
        memcpy(rdram + at, e + off, (size_t)filesz);
    }
    put_be(sp + 0, sizeof rdram, 4);
    put_be(sp + 12, (uint32_t)(elf >> 8) << 16, 4);
    boot_cpu((uint32_t)get_be(e + 24, w));
    return true;
}

static int systemtest(const char *path)
{
    if (!load_rom(path)) return skip("no n64-systemtest (build it: see systems/n64/docs/tests.md)");
    if (!load_elf()) {
        puts("n64-systemtest: no ELF in the cartridge");
        return 1;
    }
    for (unsigned long steps = 0; steps < 2000000000ul; ++steps) {
        vr4300_step(&cpu);
        if ((steps & 0xffff) == 0 && strstr(text, "Done!")) break;
    }
    fputs(text, stdout);
    const char *done = strstr(text, "Done!");
    unsigned tests = 0, failed = 0;
    if (!done || sscanf(done, "Done! Tests: %u. Failed: %u", &tests, &failed) != 2) {
        puts("n64-systemtest: did not finish");
        return 1;
    }
    printf("n64-systemtest: %u of %u passed\n", tests - failed, tests);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "dillon")) return dillon(argv[2]);
    if (argc == 3 && !strcmp(argv[1], "systemtest")) return systemtest(argv[2]);
    return builtin();
}
