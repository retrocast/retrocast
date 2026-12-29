#include "detect.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "disc.h"
#include "file.h"

/* 1 if `exts` (".nes .fds") lists the extension of path, case ignored */
static int ext_listed(const char *exts, const char *path) {
    const char *dot = strrchr(path, '.'), *slash = strrchr(path, '/'), *bslash = strrchr(path, '\\');
    if (!dot || (slash && slash > dot) || (bslash && bslash > dot)) return 0;
    char ext[16];
    size_t n = 0;
    for (; dot[n] && n < sizeof ext - 1; n++) ext[n] = (char)tolower((unsigned char)dot[n]);
    ext[n] = 0;
    for (const char *p = exts; (p = strstr(p, ext)); p += n)
        if ((p == exts || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return 1;
    return 0;
}

void detect_scores(const SystemDetector *const *dets, int n, const uint8_t *data, size_t size, const char *path,
                   int *scores) {
    for (int i = 0; i < n; i++) {
        scores[i] = dets[i]->score(data, size);
        if (scores[i] > 0 && path && ext_listed(dets[i]->exts, path)) scores[i] += DETECT_EXT_BONUS;
    }
}

/* The best of scores, or -1 with why in err. */
static int best_of(const SystemDetector *const *dets, int n, const int *scores, const char *path, char *err, size_t errlen) {
    int best = -1, best_score = 0, tie = -1;
    for (int i = 0; i < n; i++) {
        const int s = scores[i];
        if (s > best_score) best = i, best_score = s, tie = -1;
        else if (s == best_score && s > 0) tie = i;
    }
    if (best < 0 || best_score < DETECT_MIN) {
        snprintf(err, errlen, "%s: not a game of a known system (use --system)", path ? path : "file");
        return -1;
    }
    if (tie >= 0 && best_score >= DETECT_SURE) {
        snprintf(err, errlen, "%s: could be %s or %s (use --system %s or --system %s)", path ? path : "file",
                 dets[best]->name, dets[tie]->name, dets[best]->id, dets[tie]->id);
        return -1;
    }
    return best;
}

int detect_system(const SystemDetector *const *dets, int n, const uint8_t *data, size_t size,
                  const char *path, char *err, size_t errlen) {
    int scores[64];
    if (n > 64) n = 64;
    detect_scores(dets, n, data, size, path, scores);
    return best_of(dets, n, scores, path, err, errlen);
}

int detect_file(const SystemDetector *const *dets, int n, const char *path, int *scores, char *err, size_t errlen) {
    int own[64];
    if (n > 64) n = 64;
    if (!scores) scores = own;
    memset(scores, 0, sizeof *scores * (size_t)n);
    if (!disc_named(path)) {
        size_t size;
        uint8_t *data = file_read(path, &size);
        if (!data) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), -1;
        detect_scores(dets, n, data, size, path, scores);
        free(data);
        return best_of(dets, n, scores, path, err, errlen);
    }
    Disc *d = disc_open(path, err, errlen);
    if (!d) return -1;
    uint8_t data[DETECT_SECTORS * DISC_DATA_SECTOR] = {0};
    int tracks;
    const DiscTrack *t = disc_tracks(d, &tracks), *end = t + tracks;
    while (t < end && !t->data) t++;
    if (t < end) {
        for (int i = 0; i < DETECT_SECTORS && t->start + i < t->end; i++)
            disc_read_data(d, t->start + i, data + i * DISC_DATA_SECTOR);
        for (int i = 0; i < n; i++) scores[i] = dets[i]->disc ? dets[i]->disc(data, sizeof data) : 0;
    }
    disc_close(d);
    return best_of(dets, n, scores, path, err, errlen);
}
