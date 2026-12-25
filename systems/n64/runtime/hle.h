/* Fast graphics, a trial: a game's display list is read here, as its microcode
 * would read it, and its triangles are drawn by a graphics card whole. The RSP
 * and the RDP then have nothing to do for it, which is most of a slow
 * computer's work; but pixels are only like the console's, and RDRAM gets no
 * picture: a game that reads its own does not see it.
 * Known: F3DEX2 and S2DEX2 2.04, as Kirby 64 has them. Any other microcode runs
 * on the RSP as always. */
#ifndef N64_HLE_H
#define N64_HLE_H

#include <stdbool.h>
#include <stdint.h>

struct N64;
struct scan;

/* A triangle's corner, its colours RGBA. 44 bytes, which web/hle_web.js knows. */
typedef struct hle_vertex {
    float at[4];                    /* pixels across and down the image and depth (0 to 1), each times the last: how far away */
    float st[2];                    /* where in the texture, in its widths and heights */
    uint8_t shade[4], prim[4], env[4], fog[4];
    uint8_t test, behind, unused[2];  /* the alpha compared with; 255: a corner is behind the eye, so the shade is not linear on the screen */
} hle_vertex;

/* What the combiner takes; HLE_ALPHA more: its alpha, as a colour */
enum { HLE_ZERO, HLE_ONE, HLE_COMBINED, HLE_TEXEL, HLE_PRIM, HLE_SHADE, HLE_ENV, HLE_TEXEL1, HLE_ALPHA };

/* A fragment shader's description */
typedef struct hle_pipeline {
    uint8_t color[2][4], alpha[2][4];   /* the combiner's steps, (a - b) * c + d; all HLE_ZERO: none */
    uint8_t mix[4];                 /* and then p * a + m * b, as the RDP's blender numbers them (0 and 3: the pixel, fog) */
    uint8_t mixes;                  /* whether it does */
    uint8_t test;                   /* alpha compare: 0, 1 with the vertices' or 2 with noise */
    uint8_t cut;                    /* alpha is coverage: with less than so many eighths no pixel */
} hle_pipeline;

enum { HLE_TRIANGLES, HLE_FILL_COLOR, HLE_FILL_DEPTH };
enum { HLE_BY_ZERO, HLE_BY_ONE, HLE_BY_ALPHA, HLE_BY_REST };  /* blending: the drawn colour's factor << 2 | the image's */
enum { HLE_OPAQUE = HLE_BY_ONE << 2 | HLE_BY_ZERO };
enum { HLE_Z_TEST = 1, HLE_Z_WRITE = 2, HLE_Z_DECAL = 4 };
enum { HLE_REPEAT, HLE_MIRROR, HLE_CLAMP, HLE_SMOOTH = 16 };  /* a texture's: across | down << 2 | HLE_SMOOTH */

/* One call for the card; 20 words, which web/hle_web.js knows */
typedef struct hle_draw {
    uint32_t kind, image;
    uint32_t first, count;          /* its vertices; first of a fill: the colour (red the lowest byte), or depth (0 to 0x3ffff) */
    uint32_t pipeline, blend, depth, texture, sampling;
    uint32_t x, y, width, height;   /* nothing is drawn outside, in the console's pixels */
    uint32_t texture1, sampling1;   /* HLE_TEXEL1's, and its place from the vertices': times the first two, plus the others */
    float st1[4];
    uint32_t unused;
} hle_draw;

enum { HLE_IMAGES = 8, HLE_TEXTURES = 2048, HLE_PIPELINES = 256 };

/* A part of an image (in its widths and heights) on a part of the screen (0 to 1 each way): left, top, right, bottom */
typedef struct hle_view { float from[4], to[4]; } hle_view;

typedef struct hle_card {
    void (*pipeline)(struct hle_card *c, unsigned id, const hle_pipeline *p);
    void (*texture)(struct hle_card *c, unsigned id, const uint8_t *rgba, unsigned width, unsigned height);
    void (*image)(struct hle_card *c, unsigned id, unsigned width, unsigned height);  /* black; images of one size share a depth buffer */
    void (*draw)(struct hle_card *c, const hle_draw *d, unsigned draws, const hle_vertex *v, unsigned vertices);
    void (*show)(struct hle_card *c, unsigned image, const hle_view *v);  /* v NULL: black */
    void (*picture)(struct hle_card *c, const uint32_t *rgb, unsigned width, unsigned height);  /* one that the VI made of RDRAM */
    void (*close)(struct hle_card *c);
} hle_card;

/* What the tasks held, all together: for measuring */
typedef struct hle_counts { uint32_t tasks, commands, vertices, triangles, drawn, draws, textures, unknown, last_unknown; } hle_counts;

/* Draw this machine's known tasks on a card, which the next call closes; NULL: as always. beside: the RSP and the RDP do
 * the same work too, and the machine goes by them. False: out of memory; the card is closed. */
bool hle_open(struct N64 *n, hle_card *card, bool beside);
hle_counts hle_counted(const struct N64 *n);

/* The machine's side (n64.c, vi.c), with n->hle. The RSP was started: its task is drawn, and n->hle_due says when it ends. */
void hle_start(struct N64 *n);
/* A field's picture (vi_job.h), no lines: a blank one. True: it was the card's. False: hle_picture, when n->picture is it. */
bool hle_show(struct N64 *n, const struct scan *c, int start, unsigned height);
void hle_picture(struct N64 *n);

#endif
