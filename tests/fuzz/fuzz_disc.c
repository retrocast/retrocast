/* libFuzzer target: a .cue sheet of any bytes (core/disc.h), with a file beside it that it can name: x. */
#define _XOPEN_SOURCE 700  /* mkdtemp under -std=c11 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "disc.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char dir[] = "/tmp/fuzz-disc-XXXXXX", path[64];
    static uint8_t sector[DISC_AUDIO_SECTOR];
    if (!path[0]) {
        if (!mkdtemp(dir)) abort();
        snprintf(path, sizeof path, "%s/x", dir);
        FILE *f = fopen(path, "wb");
        if (!f) abort();
        for (int i = 0; i < 500; i++) fwrite(sector, 1, sizeof sector, f);
        fclose(f);
        snprintf(path, sizeof path, "%s/x.cue", dir);
    }
    FILE *f = fopen(path, "wb");
    if (!f) abort();
    fwrite(data, 1, size, f);
    fclose(f);
    char err[256];
    Disc *d = disc_open(path, err, sizeof err);
    if (!d) return 0;
    int n;
    const DiscTrack *t = disc_tracks(d, &n);
    for (int i = 0; i < n; i++) {  /* the ends of each track */
        if (t[i].pregap > t[i].start || t[i].start >= t[i].end || disc_track_at(d, t[i].start) != &t[i]) abort();
        const int32_t at[] = {t[i].pregap, t[i].start, t[i].end - 1};
        for (int k = 0; k < 3; k++) disc_read_audio(d, at[k], sector), disc_read_data(d, at[k], sector);
    }
    disc_close(d);
    return 0;
}
