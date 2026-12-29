/* pce_headless ROM FRAMES OUT.ppm [PRESS...]: runs a HuCard image for
 * FRAMES frames and writes the last picture. A PRESS is FRAME:PADS, the pad
 * bits (pce.h, hex) held from that frame on, e.g. 300:8 holds Run from
 * frame 300 (0 releases). PCE_EVERY=N: also OUT-<frame>.ppm every N frames.
 * PCE_WAV=PATH: the sound, as a WAV (stereo, PSG_RATE). PCE_REGION=japan:
 * a PC Engine's region bit (default: a TurboGrafx-16's, pce.h).
 * PCE_CARD=PATH: the System Card, for a ROM that is a disc's .cue sheet.
 * PCE_SIX=1: six-button pads. PCE_RAM=PATH: the work RAM after every frame.
 * ROM "-": the one a recompiled program embeds.
 * OUT.ppm "-": no picture. Anywhere after it: --play (scripted pad: Run and
 * I taps, then Right and I), --misses FILE (the ROM code interpreted, for
 * pcerecomp), --diff (the interpreter alongside, the whole machine compared
 * after every frame), --coverage, --load FILE (starts from that state) and
 * --state FILE: at the end saves a state, runs 120 frames on, then loads it
 * into a machine just made (interpreted), into this one, and the fresh one's
 * own state into this one; each must reach the same machine. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "pce.h"
#include "recomp_rt.h"

static Pce m, reference, fresh;

static uint8_t scripted(long f) {
    long k = f % 60;
    uint8_t pad = 0;
    if (f >= 60 && f <= 600 && k < 4) pad |= PCE_PAD_RUN;
    if (f >= 60 && k >= 30 && k < 34) pad |= PCE_PAD_I;
    if (f > 600) pad |= PCE_PAD_RIGHT;
    return pad;
}

/* The first byte of the machine that differs, or -1. Copied as bytes, the
 * pointers made comparable and what only one run keeps cleared. */
static long differs(const Pce *a, const Pce *b) {
    static Pce copy[2];
    for (int i = 0; i < 2; i++) {
        const Pce *s = i ? b : a;
        memcpy(&copy[i], s, sizeof *s);
        for (int k = 0; k < 128; k++)  /* the RAM is in the machine, what is mapped there never changes */
            copy[i].cpu.read_map[k] = s->cpu.write_map[k] ? NULL : (const uint8_t *)(uintptr_t)(s->cpu.read_map[k] - s->rom);
        for (int k = 128; k < 256; k++) copy[i].cpu.read_map[k] = NULL;
        memset(copy[i].cpu.write_map, 0, sizeof copy[i].cpu.write_map);
        copy[i].rom = copy[i].misses = NULL;
        copy[i].cpu.bus = NULL;
        copy[i].cd.disc = NULL;
        copy[i].recomp_on = 0;
        copy[i].cycles_native = copy[i].cycles_interp = 0;
    }
    const uint8_t *x = (const uint8_t *)&copy[0], *y = (const uint8_t *)&copy[1];
    for (size_t k = 0; k < sizeof copy[0]; k++)
        if (x[k] != y[k]) return (long)k;
    return -1;
}

static int load(Pce *to, const uint8_t *data, size_t size, const char *name) {
    if (!disc_named(name)) return pce_load_card(to, data, size, name);
    char err[512];
    Disc *d = disc_open(name, err, sizeof err);
    return d ? pce_load_cd(to, data, size, d) : (fprintf(stderr, "%s\n", err), -1);
}

static void run_on(Pce *s, long f) {
    static int16_t sound[2 * PCE_AUDIO_MAX];
    for (long k = 0; k < 120; k++) {
        pce_frame(s, scripted(f + k));
        pce_take_audio(s, sound, PCE_AUDIO_MAX);
    }
}

/* --state. The fresh machine's memory is filled first: what a load leaves out shows. */
static int check_state(const char *path, long f) {
    static Pce want;
    char err[128];
    fresh.recomp_on = 0;
    fresh.japan = m.japan, fresh.six = m.six;
    for (int i = 0; i < 3; i++) {
        Pce *from = i == 2 ? &fresh : &m, *to = i ? &m : &fresh;
        if (i != 1) {  /* i = 1: the same file again */
            if (pce_state_save(from, path)) { perror(path); return 1; }
            run_on(from, f);
            memcpy(&want, from, sizeof want);
        }
        if (!i) {
            memset(fresh.ram, 0x5A, sizeof fresh.ram);
            memset(fresh.video.vram, 0x5A, sizeof fresh.video.vram);
        }
        if (pce_state_load(to, path, err, sizeof err)) { printf("state: %s\n", err); return 1; }
        run_on(to, f);
        long at = differs(to, &want);
        if (at >= 0) { printf("state: load %d: byte %ld differs after 120 frames\n", i, at); return 1; }
        if (i == 1) f += 120, pce_state_load(&fresh, path, err, sizeof err), run_on(&fresh, f - 120);
    }
    printf("state: the same after 120 frames, 3 loads\n");
    return 0;
}

static int save(const char *path) {
    static uint32_t rgb[PCE_VIDEO_CLOCKS * PCE_HEIGHT];
    int clocked, width = pce_video_capture_width(&m.video, &clocked);
    pce_video_copy(&m.video, rgb, width, clocked);
    if (capture_ppm(path, rgb, width, PCE_HEIGHT, width)) {
        perror(path);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: pce_headless ROM FRAMES OUT.ppm|- [FRAME:PADS...] [--play] [--misses FILE] [--diff] [--coverage]\n");
        return 2;
    }
    size_t size;
    const PceRecompProgram *p = pce_recomp_program;
    const int embedded = !strcmp(argv[1], "-") && p && p->rom;
    uint8_t *data = embedded ? malloc(size = p->rom_size) : file_read(disc_named(argv[1]) && getenv("PCE_CARD") ? getenv("PCE_CARD") : argv[1], &size);
    if (data && embedded) memcpy(data, p->rom, size);
    if (!data || load(&m, data, size, embedded ? p->rom_name : argv[1])) {
        fprintf(stderr, "%s: not a HuCard image, or a disc without its System Card (PCE_CARD)\n", argv[1]);
        return 1;
    }
    const char *misses = NULL;
    const char *state = NULL, *from = NULL;
    int play = 0, diff = 0, coverage = 0;
    for (int i = 4; i < argc; i++) {
        if (!strcmp(argv[i], "--play")) play = 1;
        else if (!strcmp(argv[i], "--diff")) diff = 1;
        else if (!strcmp(argv[i], "--coverage")) coverage = 1;
        else if (!strcmp(argv[i], "--misses") && i + 1 < argc) misses = argv[++i];
        else if (!strcmp(argv[i], "--state") && i + 1 < argc) state = argv[++i];
        else if (!strcmp(argv[i], "--load") && i + 1 < argc) from = argv[++i];
        else if (argv[i][0] == '-') { fprintf(stderr, "pce_headless: unknown option %s\n", argv[i]); return 2; }
    }
    if (misses && !(m.misses = calloc(pce_code_index((unsigned)(m.rom_size / 0x2000), 0), 1))) { perror("misses"); return 1; }
    if (state && load(&fresh, data, size, embedded ? p->rom_name : argv[1])) return 1;
    if (diff) {
        if (!m.recomp_on) { fprintf(stderr, "--diff needs recompiled code for this ROM\n"); return 2; }
        if (load(&reference, data, size, embedded ? p->rom_name : argv[1])) return 1;
        reference.recomp_on = 0;
    }
    free(data);
    const char *region = getenv("PCE_REGION");
    m.japan = reference.japan = region && !strcmp(region, "japan");
    m.six = reference.six = getenv("PCE_SIX") != NULL;
    char err[128];
    if (from && pce_state_load(&m, from, err, sizeof err)) { printf("load: %s\n", err); return 1; }
    long frames = strtol(argv[2], NULL, 10);
    const char *every_s = getenv("PCE_EVERY");
    long every = every_s ? strtol(every_s, NULL, 10) : 0;
    uint16_t pad = 0;
    const char *wav_path = getenv("PCE_WAV");
    FILE *wav = wav_path ? capture_wav_open(wav_path) : NULL;
    if (wav_path && !wav) { perror(wav_path); return 1; }
    static int16_t sound[2 * PCE_AUDIO_MAX];
    FILE *ram_log = getenv("PCE_RAM") ? fopen(getenv("PCE_RAM"), "wb") : NULL;  /* work RAM after every frame */
    for (long f = 0; f < frames; f++) {
        for (int i = 4; i < argc; i++) {
            long at;
            unsigned bits;
            if (sscanf(argv[i], "%ld:%x", &at, &bits) == 2 && at == f) pad = (uint16_t)bits;
        }
        if (play) pad = scripted(f);
        pce_frame(&m, pad);
        if (ram_log) fwrite(m.ram, 1, sizeof m.ram, ram_log);
        if (diff) {
            pce_frame(&reference, pad);
            long at = differs(&m, &reference);
            if (at >= 0) {
                printf("diff: frame %ld: byte %ld of the machine (pc=%04X/%04X)\n", f, at, m.cpu.pc, reference.cpu.pc);
                return 1;
            }
            pce_take_audio(&reference, sound, PCE_AUDIO_MAX);
        }
        unsigned n = pce_take_audio(&m, sound, PCE_AUDIO_MAX);
        if (wav) capture_wav_samples(wav, sound, n * 2);
        if (every && strcmp(argv[3], "-") && (f + 1) % every == 0) {
            char path[1024];
            snprintf(path, sizeof path, "%.*s-%ld.ppm", (int)(strlen(argv[3]) - 4), argv[3], f + 1);
            if (save(path)) return 1;
        }
    }
    if (ram_log) fclose(ram_log);
    if (wav && capture_wav_close(wav, PSG_RATE, 2)) { perror(wav_path); return 1; }
    int r = strcmp(argv[3], "-") ? save(argv[3]) : 0;
    int clocked, width = pce_video_capture_width(&m.video, &clocked);
    printf("%s: %ld frames, PC $%04X, %dx%d\n", argv[1], frames, m.cpu.pc, width, PCE_HEIGHT);
    if (diff) printf("diff: %ld frames, no difference\n", frames);
    if (coverage) {
        double total = (double)(m.cycles_native + m.cycles_interp);
        printf("coverage: %.3f%%\n", total ? 100.0 * (double)m.cycles_native / total : 0.0);
    }
    if (misses) {
        FILE *f = fopen(misses, "w");  /* a trace starts empty */
        if (!f || fclose(f) || pce_misses_save(&m, misses)) { perror(misses); return 1; }
        free(m.misses);
    }
    if (state) r |= check_state(state, frames), pce_free(&fresh);
    if (diff) pce_free(&reference);
    pce_free(&m);
    return r;
}
