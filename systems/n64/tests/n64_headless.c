/* The Nintendo 64 without a window, for tests.
 *   n64_headless ROM [--frames N] [--play] [--ppm FILE] [--text] [--until TEXT]
 *                    [--no-recomp] [--misses FILE] [--diff]
 *   --play       scripted input: Start and A now and then, the stick held up
 *   --ppm        write the last field the VI scanned out
 *   --text       print what the game wrote to the ISViewer port
 *   --until      stop once the ISViewer text holds TEXT (n64-systemtest: "Done!")
 *   --no-recomp  the interpreter only
 *   --misses     add the code the interpreter ran to FILE, for n64recomp
 *   --diff       an interpreter-only machine beside; stop at the first field where they differ
 * Runs N fields (default 300). Last line: "result: frames N, pc X, text N
 * bytes", and with recompiled code how much of it ran; exit code 0, or 1
 * when --until's text never came or --diff found a difference. */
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

/* The first part of two machines that differs, or NULL. */
static const char *difference(const N64 *a, const N64 *b)
{
#define SAME(field) if (memcmp(&a->field, &b->field, sizeof a->field)) return #field
    SAME(cpu.r); SAME(cpu.hi); SAME(cpu.lo); SAME(cpu.pc); SAME(cpu.next); SAME(cpu.delay); SAME(cpu.llbit);
    SAME(cpu.cop0); SAME(cpu.latch); SAME(cpu.fpr); SAME(cpu.fcr31); SAME(cpu.tlb);
    SAME(cpu.cycles); SAME(cpu.count_offset); SAME(cpu.timer_at); SAME(cpu.steps); SAME(cpu.random_from);
    SAME(rsp); SAME(sp_mem); SAME(pif_ram); SAME(save); SAME(pak);
#undef SAME
    size_t from = offsetof(N64, mi_mode), to = offsetof(N64, rom);
    if (memcmp((const char *)a + from, (const char *)b + from, to - from)) return "the RCP's registers or events";
    return memcmp(a->rdram, b->rdram, N64_RDRAM) ? "RDRAM" : NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: n64_headless ROM [--frames N] [--play] [--ppm FILE] [--text] [--until TEXT]"
                " [--no-recomp] [--misses FILE] [--diff]\n");
        return 2;
    }
    long frames = 300;
    const char *ppm = NULL, *until = NULL, *misses = NULL;
    bool text = false, playing = false, recompiled = true, diff = false;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = strtol(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--until") && i + 1 < argc) until = argv[++i];
        else if (!strcmp(argv[i], "--misses") && i + 1 < argc) misses = argv[++i];
        else if (!strcmp(argv[i], "--text")) text = true;
        else if (!strcmp(argv[i], "--play")) playing = true;
        else if (!strcmp(argv[i], "--no-recomp")) recompiled = false;
        else if (!strcmp(argv[i], "--diff")) diff = true;
        else {
            fprintf(stderr, "n64_headless: unknown option %s\n", argv[i]);
            return 2;
        }
    }
    size_t size;
    uint8_t *data = file_read(argv[1], &size);
    if (!data) {
        fprintf(stderr, "n64_headless: cannot read %s\n", argv[1]);
        return 2;
    }
    static N64 n, plain;
    char err[200];
    int loaded = n64_load(&n, data, size, err, sizeof err);
    if (!loaded && diff) loaded = n64_load(&plain, data, size, err, sizeof err);
    free(data);
    if (loaded) {
        fprintf(stderr, "n64_headless: %s\n", err);
        return 2;
    }
    if (!n64_use_code(&n, recompiled, misses != NULL) || !n64_use_code(&plain, false, false)) {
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
            if (different) printf("field %ld: %s differs (pc %08x, the interpreter's %08x)\n", f, different, (unsigned)n.cpu.pc, (unsigned)plain.cpu.pc);
        }
        found = until && n.text && strstr(n.text, until);
    }
    if (text && n.text) fputs(n.text, stdout);
    if (ppm && n.width && capture_ppm(ppm, n.picture, (int)n.width, (int)n.height, (int)n.width)) {
        fprintf(stderr, "n64_headless: cannot write %s\n", ppm);
        n64_free(&n);
        return 2;
    }
    if (misses && !vr4300_regions_save(n.cpu.code->record, misses)) {
        fprintf(stderr, "n64_headless: cannot write %s\n", misses);
        n64_free(&n);
        return 2;
    }
    if (n.cpu.code && n.cpu.code->program)
        printf("recompiled: all but %llu of %llu instructions\n", (unsigned long long)n.cpu.code->interpreted, (unsigned long long)n.cpu.steps);
    printf("result: frames %u, pc %08x, text %zu bytes\n", n.frames, (unsigned)n.cpu.pc, n.text_length);
    n64_free(&n);
    n64_free(&plain);
    return (until && !found) || different;
}
