/* Runs an SG-1000 or ColecoVision cartridge without a window, for tests and scripts:
 * --frames N, --play (button 1 and Pause taps to get past title screens,
 * then walking right), --ppm FILE (the last frame), --wav FILE, --pal/--ntsc
 * (PAL when the name has "(Europe"), --bios FILE (the ColecoVision's, needed
 * for its cartridges: sg_is_coleco), --ram FILE (the RAM's bytes at power-on,
 * in place of zeros: a reference's, as tools/reference/coleco_gearcoleco.py
 * gives), --vram FILE (the VRAM and the VDP's 8 registers at the end, 16
 * KB + 8 bytes), --misses FILE (the addresses the interpreter ran that
 * sgrecomp could take: a trace for it), --diff (run the interpreter
 * alongside the recompiled code, comparing after every frame), --coverage
 * (the share of T-states run by recompiled code). SG_RAM=FILE logs the RAM's 8 KB buffer after every frame
 * (tools/reference/sms_emulicious.py, coleco_gearcoleco.py). MSX cartridges:
 * msx_headless. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "input_log.h"
#include "recomp_rt.h"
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

/* The first thing the two runs disagree on that could affect a later frame,
 * or NULL. Fields, not the structs: Z80.bus points at each machine. */
#define DIFF(cond, what) if (cond) return what
static const char *differs(const Sg *a, const Sg *b) {
    const Z80 *x = &a->cpu, *y = &b->cpu;
    DIFF(x->tstates != y->tstates, "T-states");
    DIFF(x->pc != y->pc || x->sp != y->sp || x->wz != y->wz || x->addr != y->addr, "PC, SP, WZ or the address bus");
    DIFF(x->a != y->a || x->f != y->f || x->b != y->b || x->c != y->c || x->d != y->d || x->e != y->e ||
         x->h != y->h || x->l != y->l, "main registers");
    DIFF(x->ixh != y->ixh || x->ixl != y->ixl || x->iyh != y->iyh || x->iyl != y->iyl, "IX or IY");
    DIFF(x->af_ != y->af_ || x->bc_ != y->bc_ || x->de_ != y->de_ || x->hl_ != y->hl_, "shadow registers");
    DIFF(x->i != y->i || x->r != y->r, "I or R");
    DIFF(x->iff1 != y->iff1 || x->iff2 != y->iff2 || x->im != y->im || x->ei != y->ei || x->halted != y->halted,
         "interrupt state");
    DIFF(x->q != y->q || x->qprev != y->qprev || x->p != y->p, "Q or P");
    DIFF(memcmp(a->ram, b->ram, sizeof a->ram) || memcmp(a->cart_ram, b->cart_ram, sizeof a->cart_ram), "RAM");
    DIFF(memcmp(a->vdp.vram, b->vdp.vram, sizeof a->vdp.vram) || memcmp(a->vdp.reg, b->vdp.reg, sizeof a->vdp.reg), "VRAM or VDP registers");
    DIFF(a->vdp.status != b->vdp.status || a->vdp.fifth != b->vdp.fifth || a->vdp.latch != b->vdp.latch ||
         a->vdp.buffer != b->vdp.buffer || a->vdp.addr != b->vdp.addr, "VDP state");
    DIFF(memcmp(a->vdp.frame, b->vdp.frame, sizeof a->vdp.frame), "picture");
    DIFF(memcmp(a->psg.period, b->psg.period, sizeof a->psg.period) || memcmp(a->psg.vol, b->psg.vol, sizeof a->psg.vol) ||
         a->psg.noise != b->psg.noise || a->psg.lfsr != b->psg.lfsr || a->psg.next != b->psg.next, "PSG");
    DIFF(a->keypad != b->keypad || a->nmi_line != b->nmi_line || a->pause != b->pause, "pads or NMI line");
    DIFF(a->samples_made != b->samples_made || a->frames != b->frames || a->line != b->line || a->line_start != b->line_start,
         "frame position");
    return NULL;
}

int main(int argc, char **argv) {
    /* no ROM given: a recompiled game's built-in one */
    const SgRecompProgram *built_in = (argc < 2 || argv[1][0] == '-') && sg_recomp_program && sg_recomp_program->rom ? sg_recomp_program : NULL;
    if (!built_in && (argc < 2 || argv[1][0] == '-')) {
        fprintf(stderr, "usage: sg_headless ROM [--frames N] [--play] [--ppm FILE] [--wav FILE] [--pal|--ntsc] [--bios FILE] [--ram FILE] [--vram FILE] [--misses FILE] [--diff] [--coverage]\n");
        return 2;
    }
    const char *path = built_in ? built_in->rom_name : argv[1], *ppm = NULL, *wav = NULL, *bios_path = NULL, *ram_path = NULL, *vram_path = NULL, *misses = NULL;
    long frames = 600;
    int play = 0, diff = 0, coverage = 0, pal = strstr(path, "(Europe") != NULL;
    for (int i = built_in ? 1 : 2; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--play")) play = 1;
        else if (!strcmp(argv[i], "--pal")) pal = 1;
        else if (!strcmp(argv[i], "--ntsc")) pal = 0;
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--bios") && i + 1 < argc) bios_path = argv[++i];
        else if (!strcmp(argv[i], "--ram") && i + 1 < argc) ram_path = argv[++i];
        else if (!strcmp(argv[i], "--vram") && i + 1 < argc) vram_path = argv[++i];
        else if (!strcmp(argv[i], "--misses") && i + 1 < argc) misses = argv[++i];
        else if (!strcmp(argv[i], "--diff")) diff = 1;
        else if (!strcmp(argv[i], "--coverage")) coverage = 1;
        else { fprintf(stderr, "sg_headless: unknown option %s\n", argv[i]); return 2; }
    }
    size_t size;
    uint8_t *rom = built_in ? malloc(size = built_in->rom_size) : file_read(path, &size);
    if (!rom) { perror(path); return 2; }
    if (built_in) memcpy(rom, built_in->rom, size);
    static Sg s;
    uint8_t *bios = NULL;
    if (sg_is_coleco(rom, size, path)) {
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
        memcpy(s.ram, ram, n < sizeof s.ram ? n : sizeof s.ram);
        free(ram);
    }
    static uint8_t trace[0x10000];
    if (misses) s.misses = trace;
    static Sg reference;
    if (diff) {
        if (!s.recomp_on) { fprintf(stderr, "--diff needs recompiled code for this ROM\n"); return 2; }
        reference = s;
        reference.cpu.bus = &reference;
        reference.recomp_on = 0;
        reference.misses = NULL;
    }
    int failed = 0;
    FILE *w = wav ? capture_wav_open(wav) : NULL;
    if (wav && !w) { perror(wav); return 2; }
    FILE *ram_log = getenv("SG_RAM") ? fopen(getenv("SG_RAM"), "wb") : NULL;
    for (long i = 0; i < frames && !failed; i++) {
        uint16_t pad = play ? scripted(i) : 0;
        sg_frame(&s, pad, 0);
        if (diff) {
            sg_frame(&reference, pad, 0);
            const char *what = differs(&s, &reference);
            if (what) printf("diff: frame %ld: %s (pc=%04X/%04X)\n", i, what, s.cpu.pc, reference.cpu.pc), failed = 1;
        }
        if (ram_log) fwrite(s.ram, 1, sizeof s.ram, ram_log);  /* past the console's 1 KB: zeros */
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
    printf("frames=%u pc=%04X colours=%u\n", s.frames, s.cpu.pc, colours);
    if (diff && !failed) printf("diff: %u frames, no difference\n", s.frames);
    if (coverage) {
        uint64_t total = s.cycles_native + s.cycles_interp;
        printf("coverage: %.2f%% native=%llu interp=%llu\n", total ? 100.0 * (double)s.cycles_native / (double)total : 0.0,
               (unsigned long long)s.cycles_native, (unsigned long long)s.cycles_interp);
    }
    if (misses) {
        FILE *m = fopen(misses, "w");
        if (!m) { perror(misses); return 2; }
        sg_misses_write(&s, m);
        if (fclose(m)) { perror(misses); return 2; }
    }
    if (ppm && capture_ppm(ppm, rgb, TMS9918_WIDTH, TMS9918_HEIGHT, TMS9918_WIDTH)) { perror(ppm); return 2; }
    free(bios);
    free(rom);
    return failed;
}
