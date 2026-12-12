/* Runs an SG-1000 cartridge without a window, for tests and scripts:
 * --frames N, --play (button 1 and Pause taps to get past title screens,
 * then walking right), --ppm FILE (the last frame), --wav FILE, --pal/--ntsc
 * (PAL when the name has "(Europe"). SG_RAM=FILE logs the 8 KB RAM buffer
 * after every frame (tools/reference/sms_emulicious.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "input_log.h"
#include "sg1000.h"

static uint16_t scripted(long frame) {
    long k = frame % 60;
    uint16_t pad = frame >= 60 && k < 4 ? PAD_B : 0;
    if (frame > 600 && k >= 20) pad |= PAD_RIGHT;
    if (frame > 600 && k >= 40 && k < 44) pad |= PAD_A;
    return pad;
}

int main(int argc, char **argv) {
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: sg_headless ROM [--frames N] [--play] [--ppm FILE] [--wav FILE] [--pal|--ntsc]\n");
        return 2;
    }
    const char *path = argv[1], *ppm = NULL, *wav = NULL;
    long frames = 600;
    int play = 0, pal = strstr(path, "(Europe") != NULL;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--play")) play = 1;
        else if (!strcmp(argv[i], "--pal")) pal = 1;
        else if (!strcmp(argv[i], "--ntsc")) pal = 0;
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else { fprintf(stderr, "sg_headless: unknown option %s\n", argv[i]); return 2; }
    }
    size_t size;
    uint8_t *rom = file_read(path, &size);
    if (!rom) { perror(path); return 2; }
    static Sg s;
    if (sg_init(&s, rom, size, pal)) { fprintf(stderr, "%s: not an SG-1000 cartridge (size)\n", path); return 2; }
    FILE *w = wav ? capture_wav_open(wav) : NULL;
    if (wav && !w) { perror(wav); return 2; }
    FILE *ram_log = getenv("SG_RAM") ? fopen(getenv("SG_RAM"), "wb") : NULL;
    for (long i = 0; i < frames; i++) {
        sg_frame(&s, play ? scripted(i) : 0, 0);
        if (ram_log) fwrite(s.ram, 1, sizeof s.ram, ram_log);  /* past the console's 1 KB: zeros */
        for (unsigned k = 0; w && k < s.n_samples; k++) {
            float x = s.samples[k] < -1 ? -1 : s.samples[k] > 1 ? 1 : s.samples[k];
            int16_t v = (int16_t)(x * 32767);
            capture_wav_samples(w, &v, 1);
        }
    }
    if (ram_log) fclose(ram_log);
    if (w && capture_wav_close(w, SG_SAMPLE_RATE, 1)) { perror(wav); return 2; }
    static uint32_t rgb[TMS9918_WIDTH * TMS9918_HEIGHT];
    uint8_t seen[16] = {0};
    unsigned colours = 0;
    for (unsigned i = 0; i < TMS9918_WIDTH * TMS9918_HEIGHT; i++) {
        unsigned c = s.vdp.frame[i] & 15;
        rgb[i] = tms9918_rgb(c);
        colours += !seen[c ? c : 1], seen[c ? c : 1] = 1;  /* 0 and 1 are both black */
    }
    printf("frames=%u pc=%04X colours=%u\n", s.frames, s.cpu.pc, colours);
    if (ppm && capture_ppm(ppm, rgb, TMS9918_WIDTH, TMS9918_HEIGHT, TMS9918_WIDTH)) { perror(ppm); return 2; }
    free(rom);
    return 0;
}
