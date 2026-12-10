/* libFuzzer target: one system's save-state loader, fed a state of the game
 * FUZZ_GAME (opened once). An input whose first byte is even is the state's
 * body (the rcSt chunk after its header, core/state_file.c), put into a real
 * state of the game with its size and CRC made right, so it reaches the
 * system's checks; an odd one is the whole file, for the PNG reader. A loaded
 * state runs two frames, then the real state is loaded back. FUZZ_SEEDS: a
 * folder to write the real state's body to, the seed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "file.h"
#include "system.h"
#include "zip.h"

extern const System FUZZ_SYSTEM;

static const System *sys = &FUZZ_SYSTEM;
static char good[64], path[64];
static uint32_t *rgb;
static uint8_t *real;  /* the real state file: its chunk at body - 28, the body body_n bytes */
static size_t real_n, body, body_n;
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
    real = file_read(good, &real_n);
    for (size_t at = 8; real && at + 12 <= real_n && !body; at += 12 + ((size_t)real[at] << 24 | (size_t)real[at + 1] << 16 |
                                                                        (size_t)real[at + 2] << 8 | real[at + 3]))
        if (!memcmp(real + at + 4, "rcSt", 4)) body = at + 8 + 28, body_n = real_n - 12 - 4 - body;
    if (!body) return fprintf(stderr, "%s: no state chunk\n", good), exit(2), 0;
    const char *seeds = getenv("FUZZ_SEEDS");
    if (seeds) {
        char seed[1024];
        snprintf(seed, sizeof seed, "%s/state", seeds);
        uint8_t *s = malloc(body_n + 1);
        s[0] = 0, memcpy(s + 1, real + body, body_n);
        file_save(seed, s, body_n + 1);
        free(s);
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size && data[0] & 1) {
        if (!file_save(path, data + 1, size - 1)) abort();
    } else {
        uint8_t *f = malloc(real_n);
        memcpy(f, real, real_n);
        if (size > 1) memcpy(f + body, data + 1, size - 1 < body_n ? size - 1 : body_n);
        uint32_t crc = zip_crc32(f + body - 32, 32 + body_n);  /* "rcSt", the header and the body */
        uint8_t *c = f + body + body_n;
        c[0] = (uint8_t)(crc >> 24), c[1] = (uint8_t)(crc >> 16), c[2] = (uint8_t)(crc >> 8), c[3] = (uint8_t)crc;
        if (!file_save(path, f, real_n)) abort();
        free(f);
    }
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
