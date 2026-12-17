/* Writes the recompiler test's synthetic cartridge (64 KB LoROM): the build
 * traces it with snes_headless --trace and recompiles the trace into
 * snes_recomp_tests; tests/snes/test_recomp.py checks the result.
 *   snes_recomp_rom OUT.sfc */
#include <stdio.h>
#include <string.h>

static unsigned char rom[65536];

static void put(unsigned at, const char *hex)
{
    unsigned v;
    int n;
    while (sscanf(hex, " %2x%n", &v, &n) == 1) rom[at++] = (unsigned char)v, hex += n;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: snes_recomp_rom OUT.sfc\n");
        return 2;
    }
    put(0, "78 20 00 81 18 fb c2 30 20 00 81 e2 10 20 00 81 "
           "c2 10 e2 20 20 00 81 e2 10 20 00 81 "
           "22 00 81 01 a9 6b 8f 00 20 7e 22 00 20 7e "
           "9c 00 43 a9 22 8d 01 43 9c 02 43 9c 03 43 9c 04 43 "
           "a9 01 8d 05 43 9c 06 43 8d 0b 42 "
           "a9 80 8d 00 42 58 cb 80 fd");
    put(0x100, "a9 34 ea 60");     /* LDA #$34; NOP in 8-bit mode, LDA #$EA34 in 16-bit mode */
    put(0x8100, "a9 56 85 10 6b");
    put(0x200, "e6 04 a9 0f 8d 00 21 40");  /* NMI writes graphics state before returning to WAI */
    memcpy(rom + 0x7fc0, "RETROCAST RECOMP TEST", 21);
    rom[0x7fd5] = 0x20;
    put(0x7fea, "00 82");
    put(0x7ffc, "00 80");
    FILE *f = fopen(argv[1], "wb");
    if (!f || fwrite(rom, 1, sizeof rom, f) != sizeof rom || fclose(f)) {
        perror(argv[1]);
        return 1;
    }
    return 0;
}
