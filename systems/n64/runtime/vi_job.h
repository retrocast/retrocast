/* A picture of the VI's as vi.c draws it, and as a message (scaled.h) for the
 * thread and the graphics card (gpu/). */
#ifndef N64_VI_JOB_H
#define N64_VI_JOB_H

#include "scaled.h"

enum { WIDTH = 640, LINE = 3200 };  /* LINE: the farthest pixel X_SCALE can reach, and its neighbours; scaled, twice what games ask for */

/* The image the VI reads, in RDRAM or its scaled copy (scaled.h) */
typedef struct source {
    rdp_plane from;
    uint32_t control;
    int64_t line;                                                /* the address of its first line's pixel 0, in RDRAM */
    int32_t row, step, left;                                     /* bytes from a line to the next in the image and as the VI steps; the picture's first pixel */
    unsigned size;
} source;

typedef struct scan {
    source from;
    uint32_t field;                                              /* its number: the noise */
    int width, count, lines, xs, xadd, ys, yadd, hstart, first, last;
    uint32_t *out;
} scan;

/* A picture as a message (scaled.h) */
typedef struct showing { scan c; int start, height; } showing;       /* the scan with no lines: a blank one */
/* The processor's way to draw it */
void vi_show_scaled(n64_scaled *s, const showing *m, uint32_t *to);
/* Gamma, by a channel and 6 bits of noise */
void vi_gamma(uint8_t to[256 << 6]);

#endif
