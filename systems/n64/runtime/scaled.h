/* The picture at two or four times the console's resolution, for the window
 * alone (docs/renderer.md): the RDP draws each primitive a second time into a
 * scaled copy of RDRAM, and the VI shows that. The machine never reads it. */
#ifndef N64_SCALED_H
#define N64_SCALED_H

#include <stdbool.h>
#include <stdint.h>

/* What the RDP draws into and the VI shows: RDRAM, or its scaled copy, in
 * which each byte is 4^log2 bytes and an image keeps its place: at the address
 * times 4^log2, with rows 2^log2 times as long and as many. */
typedef struct rdp_plane {
    uint8_t *ram, *hidden;
    uint32_t mask, size;            /* an address's bits; bytes of ram */
    unsigned log2;
} rdp_plane;

typedef struct n64_scaled {
    bool on;
    rdp_plane plane;
    unsigned least;                 /* narrower images are not scaled: they are textures in the making */
    uint8_t *copy;                  /* RDRAM as the plane shows it */
    uint32_t *layout;               /* of every 64 bytes of it: the rows of the image there (scaled.c); 0: none yet */
    uint32_t *picture;              /* as N64's */
    unsigned width, height;
} n64_scaled;

struct N64;

/* 2 or 4: also keep a scaled picture (in n->scaled); 1: the same work at the
 * console's resolution, which must give RDRAM again (the tests); 0: off.
 * False: out of memory, and off. */
bool n64_scale(struct N64 *n, unsigned times);

/* For rdp.c and vi.c. An image is `row` bytes a line, one of which starts at `base`; `size` bytes a pixel, 2 or 4. */
/* Before from..to is drawn over or shown: what the plane does not show yet, as RDRAM has it. */
void scaled_sync(struct N64 *n, uint32_t from, uint32_t to, uint32_t base, uint32_t row, unsigned size);
/* The RDP has drawn there, into RDRAM and into the plane. */
void scaled_drawn(struct N64 *n, uint32_t from, uint32_t to);
/* The rows of the image at an address, if its pixels have this size. */
bool scaled_rows(const struct N64 *n, uint32_t address, unsigned size, uint32_t *base, uint32_t *row);

#endif
