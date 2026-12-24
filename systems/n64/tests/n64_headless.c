/* The Nintendo 64 without a window, for tests.
 *   n64_headless [ROM] [--frames N] [--play] [--ppm FILE] [--text] [--until TEXT]
 *                    [--no-recomp] [--misses FILE] [--coverage] [--diff] [--scale N]
 * ROM may be left out in a recompiled game: the one it embeds.
 *   --play       scripted input: Start and A now and then, the stick held up
 *   --ppm        write the last field the VI scanned out
 *   --text       print what the game wrote to the ISViewer port
 *   --until      stop once the ISViewer text holds TEXT (n64-systemtest: "Done!")
 *   --no-recomp  the interpreter only
 *   --misses     add the code the interpreter ran to FILE, for n64recomp
 *   --coverage   the share of the instructions recompiled code ran (idle loops, which are skipped, aside)
 *   --diff       an interpreter-only machine beside; stop at the first field where they differ
 *   --scale      --ppm at 2 or 4 times the resolution (with --diff: this machine only)
 * Runs N fields (default 300). Last line: "result: frames N, pc X, text N
 * bytes"; exit code 0, or 1 when --until's text never came or --diff found
 * a difference. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "n64.h"

static void play(N64 *n, long f)
{
    bool on = f % 60 < 6;
    n->pad[0] = f < 200 || !on ? 0 : f / 60 % 2 ? 0x1000 : 0x8000;  /* Start, A */
    n->stick[0][1] = f % 400 > 250 ? 70 : 0;
}

/* The first part of two machines that differs, or NULL. Not looked at: what recompiled code
 * alone keeps (cpu.written, cache.same), and after, in_delay and branch_pc, set again by every instruction. */
static const char *difference(const N64 *a, const N64 *b)
{
#define SAME(field) if (memcmp(&a->field, &b->field, sizeof a->field)) return #field
    SAME(cpu.r); SAME(cpu.hi); SAME(cpu.lo); SAME(cpu.pc); SAME(cpu.next); SAME(cpu.delay); SAME(cpu.llbit); SAME(cpu.pending);
    SAME(cpu.cop0); SAME(cpu.latch); SAME(cpu.cop2_latch); SAME(cpu.lines); SAME(cpu.fpr); SAME(cpu.fcr31); SAME(cpu.tlb);
    SAME(cpu.cache.itag); SAME(cpu.cache.dtag); SAME(cpu.cache.dirty); SAME(cpu.cache.code); SAME(cpu.cache.data);
    SAME(cpu.cycles); SAME(cpu.count_offset); SAME(cpu.timer_at); SAME(cpu.steps); SAME(cpu.random_from);
    SAME(rsp); SAME(rdp); SAME(dps); SAME(sp_mem); SAME(pif_ram); SAME(save); SAME(pak);
    SAME(width); SAME(height); SAME(sound_length);
#undef SAME
    size_t from = offsetof(N64, mi_mode), to = offsetof(N64, rom);
    if (memcmp((const char *)a + from, (const char *)b + from, to - from)) return "the RCP's registers or events";
    if (memcmp(a->rdram, b->rdram, N64_RDRAM)) return "RDRAM";
    if (memcmp(a->hidden, b->hidden, N64_RDRAM / 2)) return "RDRAM's ninth bits";
    if (memcmp(a->picture, b->picture, (size_t)a->width * a->height * sizeof *a->picture)) return "the picture";
    return a->sound_length && memcmp(a->sound, b->sound, a->sound_length * sizeof *a->sound) ? "the sound" : NULL;
}

int main(int argc, char **argv)
{
    const bool given = argc > 1 && argv[1][0] != '-';
    if (!given && !n64_recomp_rom.data) {
        fprintf(stderr, "usage: n64_headless ROM [--frames N] [--play] [--ppm FILE] [--text] [--until TEXT]"
                " [--no-recomp] [--misses FILE] [--coverage] [--diff] [--scale 2|4]\n");
        return 2;
    }
    long frames = 300, scale = 0;
    const char *ppm = NULL, *until = NULL, *misses = NULL;
    bool text = false, playing = false, recompiled = true, coverage = false, diff = false;
    for (int i = given ? 2 : 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = strtol(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--until") && i + 1 < argc) until = argv[++i];
        else if (!strcmp(argv[i], "--misses") && i + 1 < argc) misses = argv[++i];
        else if (!strcmp(argv[i], "--text")) text = true;
        else if (!strcmp(argv[i], "--play")) playing = true;
        else if (!strcmp(argv[i], "--no-recomp")) recompiled = false;
        else if (!strcmp(argv[i], "--coverage")) coverage = true;
        else if (!strcmp(argv[i], "--diff")) diff = true;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc && (!strcmp(argv[i + 1], "2") || !strcmp(argv[i + 1], "4"))) scale = argv[++i][0] - '0';
        else {
            fprintf(stderr, "n64_headless: unknown option %s\n", argv[i]);
            return 2;
        }
    }
    size_t size = n64_recomp_rom.size;
    uint8_t *read = given ? file_read(argv[1], &size) : NULL;
    const uint8_t *data = given ? read : n64_recomp_rom.data;
    if (!data) {
        fprintf(stderr, "n64_headless: cannot read %s\n", argv[1]);
        return 2;
    }
    static N64 n, plain;
    char err[200];
    int loaded = n64_load(&n, data, size, err, sizeof err);
    if (!loaded && diff) loaded = n64_load(&plain, data, size, err, sizeof err);
    free(read);
    if (loaded) {
        fprintf(stderr, "n64_headless: %s\n", err);
        return 2;
    }
    if (!n64_use_code(&n, recompiled, misses != NULL) || !n64_use_code(&plain, false, false) || !n64_scale(&n, (unsigned)scale)) {
        fprintf(stderr, "n64_headless: out of memory\n");
        return 2;
    }
    FILE *old = misses ? fopen(misses, "r") : NULL;
    if (old) fclose(old);
    if (old && !vr4300_regions_load(n.cpu.code->record, misses)) {
        fprintf(stderr, "n64_headless: %s is not a trace: not overwritten\n", misses);
        return 2;
    }
    bool found = false;
    const char *different = NULL;
    for (long f = 0; f < frames && !found && !different; ++f) {
        if (playing) play(&n, f);
        n64_run_frame(&n);
        if (diff) {
            if (playing) play(&plain, f);
            n64_run_frame(&plain);
            different = difference(&n, &plain);
            n.sound_length = plain.sound_length = 0;             /* the next field's alone is compared then */
            if (different) printf("field %ld: %s differs (pc %08x, the interpreter's %08x)\n", f, different, (unsigned)n.cpu.pc, (unsigned)plain.cpu.pc);
        }
        found = until && n.text && strstr(n.text, until);
    }
    if (text && n.text) fputs(n.text, stdout);
    static uint32_t scaled[640 * 288 * 4 * 4];
    unsigned width = n.width, height = n.height;
    if (scale) n64_scaled_picture(&n, scaled, sizeof scaled / sizeof *scaled, &width, &height, NULL);
    if (ppm && width && capture_ppm(ppm, scale ? scaled : n.picture, (int)width, (int)height, (int)width)) {
        fprintf(stderr, "n64_headless: cannot write %s\n", ppm);
        n64_free(&n);
        return 2;
    }
    if (misses && !vr4300_regions_save(n.cpu.code->record, misses)) {
        fprintf(stderr, "n64_headless: cannot write %s\n", misses);
        n64_free(&n);
        return 2;
    }
    if (coverage) {
        const vr4300_code *c = n.cpu.code;
        const uint64_t ran = c && c->program ? n.cpu.steps - c->skipped : 0;
        printf("coverage: %.2f%% of the instructions recompiled\n", ran ? 100.0 - 100.0 * (double)c->interpreted / (double)ran : 0.0);
        const rsp_code *r = &n.rsp_code;
        printf("rsp coverage: %.2f%%\n", r->ran ? 100.0 - 100.0 * (double)r->interpreted / (double)r->ran : 0.0);
    }
    if (diff && !different) printf("diff: %ld frames, no difference\n", frames);
    printf("result: frames %u, pc %08x, text %zu bytes\n", n.frames, (unsigned)n.cpu.pc, n.text_length);
    n64_free(&n);
    n64_free(&plain);
    return (until && !found) || different;
}
