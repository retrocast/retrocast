/* Makes a 32 KB stand-in BIOS for the recompiler's lockstep test: it puts
 * slot 1 (the cartridge) in pages 0-2 and RAM (slot 3) in page 3, ending
 * the OUT at $0100, where the Master System's random-instruction ROM
 * (repeated through the slot, so at $0000 too) starts its run. */
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: msx_boot_bios OUT.rom\n"); return 2; }
    static unsigned char bios[0x8000];
    memset(bios, 0xFF, sizeof bios);
    static const unsigned char reset[] = {0xC3, 0xFC, 0x00};              /* JP $00FC */
    static const unsigned char slots[] = {0x3E, 0xD5, 0xD3, 0xA8};        /* LD A,$D5; OUT ($A8),A: then $0100 */
    memcpy(bios, reset, sizeof reset);
    memcpy(bios + 0xFC, slots, sizeof slots);
    FILE *f = fopen(argv[1], "wb");
    if (!f || fwrite(bios, 1, sizeof bios, f) != sizeof bios || fclose(f)) { perror(argv[1]); return 1; }
    return 0;
}
