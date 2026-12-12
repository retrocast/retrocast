/* Runs an SG-1000, ColecoVision or MSX cartridge without a window, for tests and scripts:
 * --frames N, --play (button 1 and Pause taps to get past title screens,
 * then walking right), --ppm FILE (the last frame), --wav FILE, --pal/--ntsc
 * (PAL when the name has "(Europe"), --bios FILE (the ColecoVision's, needed
 * for its cartridges: sg_is_coleco; the MSX's, for .rom, .mx1 and .mx2:
 * sg_is_msx), --ram FILE (the RAM's bytes at power-on,
 * in place of zeros: a reference's, as tools/reference/coleco_gearcoleco.py
 * gives), --vram FILE (the VRAM and the VDP's 8 registers at the end, 16
 * KB + 8 bytes), --cpm (ROM is a CP/M .COM program, as ZEXDOC and ZEXALL:
 * run on the MSX machine with RAM in every page, its BDOS calls 2 and 9
 * printed here, until it jumps to 0). SG_RAM=FILE logs the RAM after every frame: the 8 KB buffer, or
 * the MSX's 64 KB (tools/reference/sms_emulicious.py, msx_openmsx.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "input_log.h"
#include "sg1000.h"

/* button 1 taps, and from frame 600 (past the ColecoVision's BIOS screen) keypad 1 taps */
static uint16_t scripted(long frame) {
    long k = frame % 60;
    uint16_t pad = frame >= 60 && k < 4 ? PAD_B : 0;
    if (frame >= 600 && frame < 900 && k >= 30 && k < 34) pad |= PAD_START;
    if (frame > 600 && k >= 20) pad |= PAD_RIGHT;
    if (frame > 600 && k >= 40 && k < 44) pad |= PAD_A;
    return pad;
}

/* A CP/M program at $0100 of the MSX's RAM (slot 3 in every page): BDOS
 * calls (CALL 5) answered here, C = 2 a character in E, 9 a string at DE
 * up to '$'; the end is a jump to 0. */
static int run_cpm(uint8_t *com, size_t size) {
    static Sg s;
    static const uint8_t no_bios[0x8000];
    if (size > 0xE000 || sg_init_msx(&s, com, size, no_bios, sizeof no_bios, 0)) { fprintf(stderr, "a .COM up to 56 KB\n"); return 2; }
    s.msx.slots = 0xFF;
    memcpy(s.msx.ram + 0x100, com, size);
    s.msx.ram[6] = 0x00, s.msx.ram[7] = 0xF0;  /* the top of the program's memory: its stack starts there */
    s.cpu.pc = 0x100;
    s.cpu.sp = 0xF000;
    while (s.cpu.pc != 0) {
        if (s.cpu.pc == 5) {
            if (s.cpu.c == 2) putchar(s.cpu.e);
            else if (s.cpu.c == 9)
                for (uint16_t a = (uint16_t)(s.cpu.d << 8 | s.cpu.e); s.msx.ram[a] != '$'; a++) putchar(s.msx.ram[a]);
            fflush(stdout);
            s.cpu.pc = (uint16_t)(s.msx.ram[s.cpu.sp] | s.msx.ram[(uint16_t)(s.cpu.sp + 1)] << 8);  /* RET */
            s.cpu.sp = (uint16_t)(s.cpu.sp + 2);
            continue;
        }
        z80_step(&s.cpu);
    }
    printf("\ntstates=%llu\n", (unsigned long long)s.cpu.tstates);
    free(com);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: sg_headless ROM [--frames N] [--play] [--ppm FILE] [--wav FILE] [--pal|--ntsc] [--bios FILE] [--ram FILE] [--vram FILE] [--cpm]\n");
        return 2;
    }
    const char *path = argv[1], *ppm = NULL, *wav = NULL, *bios_path = NULL, *ram_path = NULL, *vram_path = NULL;
    long frames = 600;
    int play = 0, cpm = 0, pal = strstr(path, "(Europe") != NULL;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--play")) play = 1;
        else if (!strcmp(argv[i], "--cpm")) cpm = 1;
        else if (!strcmp(argv[i], "--pal")) pal = 1;
        else if (!strcmp(argv[i], "--ntsc")) pal = 0;
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--bios") && i + 1 < argc) bios_path = argv[++i];
        else if (!strcmp(argv[i], "--ram") && i + 1 < argc) ram_path = argv[++i];
        else if (!strcmp(argv[i], "--vram") && i + 1 < argc) vram_path = argv[++i];
        else { fprintf(stderr, "sg_headless: unknown option %s\n", argv[i]); return 2; }
    }
    size_t size;
    uint8_t *rom = file_read(path, &size);
    if (!rom) { perror(path); return 2; }
    static Sg s;
    uint8_t *bios = NULL;
    if (cpm) return run_cpm(rom, size);
    if (sg_is_msx(path)) {
        size_t bios_size = 0;
        if (!bios_path) { fprintf(stderr, "%s: an MSX cartridge needs --bios FILE\n", path); return 2; }
        if (!(bios = file_read(bios_path, &bios_size))) { perror(bios_path); return 2; }
        if (sg_init_msx(&s, rom, size, bios, bios_size, pal)) {
            fprintf(stderr, "%s: needs a cartridge up to 4 MB (a mapper's past 64 KB) and a 32 or 48 KB BIOS\n", path);
            return 2;
        }
    } else if (sg_is_coleco(rom, size, path)) {
        size_t bios_size = 0;
        if (!bios_path) { fprintf(stderr, "%s: a ColecoVision cartridge needs --bios FILE\n", path); return 2; }
        if (!(bios = file_read(bios_path, &bios_size))) { perror(bios_path); return 2; }
        if (sg_init_coleco(&s, rom, size, bios, bios_size, pal)) {
            fprintf(stderr, "%s: needs a cartridge up to 32 KB and an 8 KB BIOS\n", path);
            return 2;
        }
    } else if (sg_init(&s, rom, size, pal)) { fprintf(stderr, "%s: not an SG-1000 cartridge (size)\n", path); return 2; }
    if (ram_path) {
        size_t n;
        uint8_t *ram = file_read(ram_path, &n);
        if (!ram) { perror(ram_path); return 2; }
        if (s.machine == SG_MACHINE_MSX) memcpy(s.msx.ram, ram, n < sizeof s.msx.ram ? n : sizeof s.msx.ram);
        else memcpy(s.ram, ram, n < sizeof s.ram ? n : sizeof s.ram);
        free(ram);
    }
    FILE *w = wav ? capture_wav_open(wav) : NULL;
    if (wav && !w) { perror(wav); return 2; }
    FILE *ram_log = getenv("SG_RAM") ? fopen(getenv("SG_RAM"), "wb") : NULL;
    for (long i = 0; i < frames; i++) {
        sg_frame(&s, play ? scripted(i) : 0, 0);
        if (ram_log && s.machine == SG_MACHINE_MSX) fwrite(s.msx.ram, 1, sizeof s.msx.ram, ram_log);
        else if (ram_log) fwrite(s.ram, 1, sizeof s.ram, ram_log);  /* past the console's 1 KB: zeros */
        for (unsigned k = 0; w && k < s.n_samples; k++) {
            float x = s.samples[k] < -1 ? -1 : s.samples[k] > 1 ? 1 : s.samples[k];
            int16_t v = (int16_t)(x * 32767);
            capture_wav_samples(w, &v, 1);
        }
    }
    if (ram_log) fclose(ram_log);
    if (vram_path) {
        FILE *f = fopen(vram_path, "wb");
        if (!f || fwrite(s.vdp.vram, 1, sizeof s.vdp.vram, f) != sizeof s.vdp.vram ||
            fwrite(s.vdp.reg, 1, sizeof s.vdp.reg, f) != sizeof s.vdp.reg || fclose(f)) { perror(vram_path); return 2; }
    }
    if (w && capture_wav_close(w, SG_SAMPLE_RATE, 1)) { perror(wav); return 2; }
    static uint32_t rgb[TMS9918_WIDTH * TMS9918_HEIGHT];
    uint8_t seen[16] = {0};
    unsigned colours = 0;
    for (unsigned i = 0; i < TMS9918_WIDTH * TMS9918_HEIGHT; i++) {
        unsigned c = s.vdp.frame[i] & 15;
        rgb[i] = tms9918_rgb(c);
        colours += !seen[c ? c : 1], seen[c ? c : 1] = 1;  /* 0 and 1 are both black */
    }
    printf("frames=%u pc=%04X colours=%u", s.frames, s.cpu.pc, colours);
    if (s.machine == SG_MACHINE_MSX) printf(" mapper=%s", (const char *[]){"plain", "konami", "konami-scc", "ascii8", "ascii16"}[s.msx.mapper]);
    printf("\n");
    if (ppm && capture_ppm(ppm, rgb, TMS9918_WIDTH, TMS9918_HEIGHT, TMS9918_WIDTH)) { perror(ppm); return 2; }
    free(bios);
    free(rom);
    return 0;
}
