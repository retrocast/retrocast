/* Runs an MSX1 cartridge without a window, for tests and scripts: --bios
 * FILE (needed: 32 KB, or C-BIOS's main and logo ROMs joined), --frames N,
 * --play (trigger taps to get past title screens, then walking right),
 * --ppm FILE (the last frame), --wav FILE, --pal/--ntsc (PAL when the name
 * has "(Europe"), --ram FILE (the RAM's bytes at power-on, in place of
 * zeros: a reference's, as tools/reference/msx_openmsx.py gives), --vram
 * FILE (the VRAM and the VDP's 8 registers at the end, 16 KB + 8 bytes),
 * --cpm (ROM is a CP/M .COM program, as ZEXDOC and ZEXALL: run with RAM in
 * every page, its BDOS calls 2 and 9 printed here, until it jumps to 0).
 * MSX_RAM=FILE logs the 64 KB of RAM after every frame. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "input_log.h"
#include "msx.h"

/* trigger A taps, and from frame 600 F1 taps, walking right and trigger B */
static uint16_t scripted(long frame) {
    long k = frame % 60;
    uint16_t pad = frame >= 60 && k < 4 ? PAD_B : 0;
    if (frame >= 600 && frame < 900 && k >= 30 && k < 34) pad |= PAD_START;
    if (frame > 600 && k >= 20) pad |= PAD_RIGHT;
    if (frame > 600 && k >= 40 && k < 44) pad |= PAD_A;
    return pad;
}

/* A CP/M program at $0100 of the RAM (slot 3 in every page): BDOS calls
 * (CALL 5) answered here, C = 2 a character in E, 9 a string at DE up to
 * '$'; the end is a jump to 0. */
static int run_cpm(uint8_t *com, size_t size) {
    static Msx m;
    static const uint8_t no_bios[0x8000];
    if (size > 0xE000 || msx_init(&m, com, size, no_bios, sizeof no_bios, 0)) { fprintf(stderr, "a .COM up to 56 KB\n"); return 2; }
    m.slots = 0xFF;
    memcpy(m.ram + 0x100, com, size);
    m.ram[6] = 0x00, m.ram[7] = 0xF0;  /* the top of the program's memory: its stack starts there */
    m.cpu.pc = 0x100;
    m.cpu.sp = 0xF000;
    while (m.cpu.pc != 0) {
        if (m.cpu.pc == 5) {
            if (m.cpu.c == 2) putchar(m.cpu.e);
            else if (m.cpu.c == 9)
                for (uint16_t a = (uint16_t)(m.cpu.d << 8 | m.cpu.e); m.ram[a] != '$'; a++) putchar(m.ram[a]);
            fflush(stdout);
            m.cpu.pc = (uint16_t)(m.ram[m.cpu.sp] | m.ram[(uint16_t)(m.cpu.sp + 1)] << 8);  /* RET */
            m.cpu.sp = (uint16_t)(m.cpu.sp + 2);
            continue;
        }
        z80_step(&m.cpu);
    }
    printf("\ntstates=%llu\n", (unsigned long long)m.cpu.tstates);
    free(com);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: msx_headless ROM --bios FILE [--frames N] [--play] [--ppm FILE] [--wav FILE] [--pal|--ntsc] [--ram FILE] [--vram FILE] [--cpm]\n");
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
        else { fprintf(stderr, "msx_headless: unknown option %s\n", argv[i]); return 2; }
    }
    size_t size, bios_size = 0;
    uint8_t *rom = file_read(path, &size);
    if (!rom) { perror(path); return 2; }
    if (cpm) return run_cpm(rom, size);
    static Msx m;
    if (!bios_path) { fprintf(stderr, "%s: an MSX cartridge needs --bios FILE\n", path); return 2; }
    uint8_t *bios = file_read(bios_path, &bios_size);
    if (!bios) { perror(bios_path); return 2; }
    if (msx_init(&m, rom, size, bios, bios_size, pal)) {
        fprintf(stderr, "%s: needs a cartridge up to 4 MB and a 32 or 48 KB BIOS\n", path);
        return 2;
    }
    if (ram_path) {
        size_t n;
        uint8_t *ram = file_read(ram_path, &n);
        if (!ram) { perror(ram_path); return 2; }
        memcpy(m.ram, ram, n < sizeof m.ram ? n : sizeof m.ram);
        free(ram);
    }
    FILE *w = wav ? capture_wav_open(wav) : NULL;
    if (wav && !w) { perror(wav); return 2; }
    FILE *ram_log = getenv("MSX_RAM") ? fopen(getenv("MSX_RAM"), "wb") : NULL;
    for (long i = 0; i < frames; i++) {
        msx_frame(&m, play ? scripted(i) : 0, 0);
        if (ram_log) fwrite(m.ram, 1, sizeof m.ram, ram_log);
        for (unsigned k = 0; w && k < m.n_samples; k++) {
            float x = m.samples[k] < -1 ? -1 : m.samples[k] > 1 ? 1 : m.samples[k];
            int16_t v = (int16_t)(x * 32767);
            capture_wav_samples(w, &v, 1);
        }
    }
    if (ram_log) fclose(ram_log);
    if (vram_path) {
        FILE *f = fopen(vram_path, "wb");
        if (!f || fwrite(m.vdp.vram, 1, sizeof m.vdp.vram, f) != sizeof m.vdp.vram ||
            fwrite(m.vdp.reg, 1, sizeof m.vdp.reg, f) != sizeof m.vdp.reg || fclose(f)) { perror(vram_path); return 2; }
    }
    if (w && capture_wav_close(w, MSX_SAMPLE_RATE, 1)) { perror(wav); return 2; }
    static uint32_t rgb[TMS9918_WIDTH * TMS9918_HEIGHT];
    uint8_t seen[16] = {0};
    unsigned colours = 0;
    for (unsigned i = 0; i < TMS9918_WIDTH * TMS9918_HEIGHT; i++) {
        unsigned c = m.vdp.frame[i] & 15;
        rgb[i] = tms9918_rgb(c);
        colours += !seen[c ? c : 1], seen[c ? c : 1] = 1;  /* 0 and 1 are both black */
    }
    static const char *const mappers[] = {"plain", "konami", "konami-scc", "ascii8", "ascii16"};
    printf("frames=%u pc=%04X colours=%u mapper=%s\n", m.frames, m.cpu.pc, colours, mappers[m.mapper]);
    if (ppm && capture_ppm(ppm, rgb, TMS9918_WIDTH, TMS9918_HEIGHT, TMS9918_WIDTH)) { perror(ppm); return 2; }
    free(bios);
    free(rom);
    return 0;
}
