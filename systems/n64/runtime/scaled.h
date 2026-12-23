/* The picture at two or four times the console's resolution, for the window
 * alone (docs/renderer.md): the RDP draws each primitive a second time into a
 * scaled copy of RDRAM, and the VI shows that. The machine never reads it, nor
 * waits for it: a thread of its own draws, from messages sent in order. */
#ifndef N64_SCALED_H
#define N64_SCALED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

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
    rdp_plane plane;                /* what it holds is the thread's */
    unsigned least;                 /* narrower images are not scaled: they are textures in the making */
    uint8_t *copy;                  /* RDRAM as the plane shows it, once the messages are read */
    uint32_t *layout;               /* of every 64 bytes of it: the rows of the image there (scaled.c); 0: none yet */
    struct scaled_thread *thread;
    struct scaled_gpu *gpu;         /* who does the messages' work in the processor's place; NULL: nobody */
    bool failed;                    /* it could not: there are no more pictures. The thread's lock. */
} n64_scaled;

/* What the processor and the card copy into the plane: the pixels that differ, by the bits of their 16-bit words */
enum { CELL = 64, CELLS = 1024 };   /* bytes with one layout: images start at such an address; a message's most cells */
typedef struct cell { uint32_t at, words; uint8_t ram[CELL], hidden[CELL / 2]; } cell;
typedef struct cells { uint32_t phase, row, size, count; cell cell[]; } cells;
struct drawing;
struct showing;

/* A graphics card with the plane in its own memory (gpu/). The messages' work,
 * on the thread; false: it failed, for good. */
typedef struct scaled_gpu {
    bool (*cells)(struct scaled_gpu *g, const struct cells *m);
    bool (*draw)(struct scaled_gpu *g, const struct drawing *d);         /* rdp_job.h */
    bool (*show)(struct scaled_gpu *g, const struct showing *m, uint32_t *to);  /* vi_job.h */
    void (*close)(struct scaled_gpu *g);
    bool shows;                     /* the picture is not in `to`: it puts it where it is seen */
} scaled_gpu;

void scaled_put_cells(n64_scaled *s, const cells *m);

struct N64;

/* 2 or 4: also keep a scaled picture; 1: the same work at the console's
 * resolution, which must give RDRAM again (the tests); 0: off.
 * False: out of memory, and off. */
bool n64_scale(struct N64 *n, unsigned times);
/* The same with the scaled work on a card, which the next n64_scale closes; false closes it too. */
bool n64_scale_gpu(struct N64 *n, unsigned times, scaled_gpu *gpu);
/* The card failed: n64_scale again, without it. */
bool n64_scaled_failed(struct N64 *n);
/* Copy the last field's scaled picture, as N64's, at most `most` pixels of it.
 * Not finished by `until` (TIME_UTC): the one before. NULL: wait, for all else too. */
void n64_scaled_picture(struct N64 *n, uint32_t *to, size_t most, unsigned *width, unsigned *height, const struct timespec *until);

/* For rdp.c and vi.c, on the machine's thread. An image is `row` bytes a line, one of which starts at `base`; `size` bytes a pixel, 2 or 4. */
/* Before from..to is drawn over or shown: send what the plane does not show yet, as RDRAM has it. */
void scaled_sync(struct N64 *n, uint32_t from, uint32_t to, uint32_t base, uint32_t row, unsigned size);
/* The RDP has drawn there, into RDRAM, and sent the same. */
void scaled_drawn(struct N64 *n, uint32_t from, uint32_t to);
/* The rows of the image at an address, if its pixels have this size. */
bool scaled_rows(const struct N64 *n, uint32_t address, unsigned size, uint32_t *base, uint32_t *row);
/* A message: room for `size` bytes, aligned to 64; filled, it is sent, `size` then being what was used: run(s, it) on the thread. */
void *scaled_room(n64_scaled *s, size_t size);
void scaled_send(n64_scaled *s, size_t size, void (*run)(n64_scaled *s, const void *message));
/* Before a message that shows a picture: at most one picture may still be due. */
void scaled_showing(n64_scaled *s);
/* On the thread: whether the card is there; it failed; where to draw a picture, and that it is done. */
bool scaled_on_gpu(n64_scaled *s);
void scaled_fail(n64_scaled *s);
uint32_t *scaled_canvas(n64_scaled *s);
void scaled_shown(n64_scaled *s, unsigned width, unsigned height);

#endif
