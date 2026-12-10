/* libFuzzer target: one system's save-state loader, fed any bytes as a
 * state of the game FUZZ_GAME (opened once). A loaded state runs two frames,
 * then a real state of the game is loaded back. FUZZ_SEEDS: a folder to
 * write that real state to, the seed.
 * shortcut: states with a CRC of their body (the Atari 5200 and 7800's
 * core/state_file.c, CPS-1) stop most mutations at that check; a per-format
 * header rewrite would get past it, when those loaders need it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "system.h"

extern const System FUZZ_SYSTEM;

static const System *sys = &FUZZ_SYSTEM;
static char good[64], path[64];
static uint32_t *rgb;
static float samples[8192 * 2];

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc, (void)argv;
    const char *game = getenv("FUZZ_GAME");
    Settings cfg;
    settings_load(&cfg, NULL, NULL, sys->settings, sys->setting);
    SysInfo info = {0};
    char err[1024];
    if (!game || sys->open(game, &cfg, &info, err, sizeof err))
        return fprintf(stderr, "FUZZ_GAME: %s\n", game ? err : "not set"), exit(2), 0;
    rgb = calloc((size_t)info.width * info.height, sizeof *rgb);
    InputFrame in = {0};
    sys->frame(&in, rgb, samples, 8192);
    snprintf(good, sizeof good, "/tmp/fuzz-%d.good", (int)getpid());
    snprintf(path, sizeof path, "/tmp/fuzz-%d.state", (int)getpid());
    if (sys->state_save(good)) return fprintf(stderr, "%s: no state\n", good), exit(2), 0;
    const char *seeds = getenv("FUZZ_SEEDS");
    if (seeds) {
        char seed[1024], buf[65536];
        snprintf(seed, sizeof seed, "%s/state", seeds);
        FILE *from = fopen(good, "rb"), *to = fopen(seed, "wb");
        for (size_t n; from && to && (n = fread(buf, 1, sizeof buf, from));) fwrite(buf, 1, n, to);
        if (from) fclose(from);
        if (to) fclose(to);
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) abort();
    fwrite(data, 1, size, f);
    fclose(f);
    char err[1024];
    if (sys->state_load(path, err, sizeof err) == 0) {
        InputFrame in = {0};
        for (int i = 0; i < 2; i++) sys->frame(&in, rgb, samples, 8192);
    }
    if (sys->state_load(good, err, sizeof err))  /* any state must leave the game loadable */
        fprintf(stderr, "the real state no longer loads: %s\n", err), abort();
    remove(path);
    return 0;
}
