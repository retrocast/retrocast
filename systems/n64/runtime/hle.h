/* Fast graphics: a game's display list is read here, as its microcode would
 * read it, and its triangles are drawn by a graphics card whole. The RSP and
 * the RDP then have nothing to do for it, which is most of a slow computer's
 * work; but pixels are only like the console's. RDRAM gets a picture only when
 * somebody reads it there.
 * Known: F3DEX2 and its kin (F3DLX, F3DZEX, F-Zero X's F3DFLX, L3DEX2, S2DEX2),
 * F3DEX and F3DLX 0.95 through 1.x, F3DLP.Rej, L3DEX and S2DEX 1.x,
 * Sprite2D and Fast3D including Wave Race and GoldenEye.
 * Unrecognized tasks still run on the RSP.
 * shortcut: a task is read whole when it starts, so what a game still changes
 * then is seen a picture late, in most games never. */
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
    uint8_t test;                   /* the alpha compared with */
    uint8_t lod;                    /* HLE_PRIM_LOD */
    uint8_t corner;                 /* 255: a pixel has the texture's coordinates of its corner, as the RDP's pixels do, not of its middle */
    uint8_t unused;
} hle_vertex;

/* What the combiner takes; HLE_ALPHA more: its alpha, as a colour */
enum { HLE_COMBINED, HLE_TEXEL, HLE_TEXEL1, HLE_SHADE, HLE_PRIM, HLE_ENV, HLE_ONE = 8, HLE_LOD, HLE_PRIM_LOD, HLE_NOISE, HLE_K4, HLE_K5,
       HLE_ALPHA = 16, HLE_ZERO = 255 };

/* What a card does with a pixel; one shader does all of them, which web/hle_web.js and gpu/hle_gpu.c feed */
typedef struct hle_pipeline {
    uint8_t color[2][4], alpha[2][4];   /* the combiner's steps, (a - b) * c + d */
    uint8_t blend[2][4];            /* and the blender's, p * a + m * b, as the RDP numbers them; a 4: 1; both other colours are the vertices' `fog` */
    uint8_t two;                    /* whether the combiner's first step is there, */
    uint8_t blends;                 /* the image's colour takes part */
    uint8_t second;                 /* and there is a second texture */
    uint8_t test;                   /* alpha compare: 0, 1 with the vertices' or 2 with noise */
    uint8_t cut;                    /* alpha is coverage: with less than so many eighths no pixel */
    uint8_t lod;                    /* 0, or HLE_LODS and the others */
    uint8_t bits;                   /* 0: the image has room for all of a colour's; for 5 of them 1 with, 2 without dithering */
    uint8_t alpha_dither;
    int16_t k4, k5;                 /* in 256ths */
} hle_pipeline;
/* LODS: each pixel has its own level of detail, by its distance; LEVELS: both texels are of the second texture, from there on;
 * DETAIL: but nearer than its first level, one is of the first texture; SHARPEN: and there they are not the same */
enum { HLE_LODS = 1, HLE_LEVELS = 2, HLE_DETAIL = 4, HLE_SHARPEN = 8 };

enum { HLE_TRIANGLES, HLE_FILL_COLOR, HLE_FILL_DEPTH, HLE_PAINT };  /* the last: texture HLE_TEXTURES over all of the image */
enum { HLE_Z_TEST = 1, HLE_Z_WRITE = 2, HLE_Z_DECAL = 4, HLE_Z_CLAMP = 8 };  /* CLAMP: what is too near or too far is drawn too */
enum { HLE_REPEAT, HLE_MIRROR, HLE_CLAMP, HLE_SMOOTH = 16 };  /* a texture's: across | down << 2 | HLE_SMOOTH */

/* One call for the card; 22 words, which web/hle_web.js knows */
typedef struct hle_draw {
    uint32_t kind, image;
    uint32_t first, count;          /* its vertices; first of a fill: the colour (red the lowest byte), or depth (0 to 0x3ffff) */
    uint32_t pipeline, depth, texture, sampling;
    uint32_t x, y, width, height;   /* nothing is drawn outside, in the console's pixels */
    uint32_t texture1, sampling1;   /* HLE_TEXEL1's, and its place from the vertices': times the first two, plus the others */
    float st1[4];
    float lod[4];                   /* for HLE_LODS: 32nds of a texel in the texture's width and height, the last level, the least distance */
} hle_draw;

/* And texture HLE_TEXTURES: what others drew into an image, where its alpha is not 0. An image's alpha says whether the RDP would
 * call a pixel covered (255) or left empty (0; 128 in that texture), as games use small images as textures. */
enum { HLE_IMAGES = 8, HLE_TEXTURES = 2048, HLE_PIPELINES = 256 };

/* A part of an image (in its widths and heights) on a part of the screen (0 to 1 each way): left, top, right, bottom;
 * white: how bright its brightest is; gamma: 1 with the roots of its colours, 3 as bright as with the VI's noise below
 * them, which makes black a dark grey. 40 bytes, which web/hle_web.js knows. */
typedef struct hle_view { float from[4], to[4], white; uint32_t gamma; } hle_view;

typedef struct hle_card {
    void (*pipeline)(struct hle_card *c, unsigned id, const hle_pipeline *p);
    void (*texture)(struct hle_card *c, unsigned id, unsigned level, unsigned levels, const uint8_t *rgba, unsigned width, unsigned height);  /* from level 0 on */
    void (*image)(struct hle_card *c, unsigned id, unsigned width, unsigned height);  /* black; images of one size share a depth buffer */
    void (*read)(struct hle_card *c, unsigned id, uint8_t *rgba);  /* an image in the console's pixels, its first row first */
    void (*draw)(struct hle_card *c, const hle_draw *d, unsigned draws, const hle_vertex *v, unsigned vertices);
    void (*show)(struct hle_card *c, unsigned image, const hle_view *v);  /* v NULL: black */
    void (*picture)(struct hle_card *c, const uint32_t *rgb, unsigned width, unsigned height);  /* one that the VI made of RDRAM */
    void (*close)(struct hle_card *c);
    void (*depth)(struct hle_card *c, unsigned id, uint8_t *rgba);  /* as `read`, an image's depths: 24 bits, the lowest first. NULL: it cannot */
} hle_card;

/* What the tasks held, all together: for measuring */
typedef struct hle_counts { uint32_t tasks, commands, vertices, triangles, drawn, draws, textures, unknown, last_unknown, painted, reads, unrecognized; } hle_counts;

/* Draw this machine's known tasks on a card, which the next call closes; NULL: as always. beside: the RSP and the RDP do
 * the same work too, and the machine goes by them. False: out of memory; the card is closed. */
bool hle_open(struct N64 *n, hle_card *card, bool beside);
hle_counts hle_counted(const struct N64 *n);

/* The machine's side (n64.c, vi.c), with n->hle. The RSP was started: its task is drawn, and n->hle_due says when it ends. */
void hle_start(struct N64 *n);
/* The CPU itself gave the RDP a list. True: it was drawn; false: the RDP has to. */
bool hle_list(struct N64 *n, uint32_t from, uint32_t end);
/* Before anybody else reads or writes so much of RDRAM: what only the card has of it is put there */
void hle_fetch(const struct N64 *n, uint32_t from, uint32_t end);
/* The RDP is no longer frozen: it has the time of what was drawn meanwhile before it */
void hle_go_on(struct N64 *n);
/* A field's picture (vi_job.h), no lines: a blank one. True: it was the card's. False: hle_picture, when n->picture is it. */
bool hle_show(struct N64 *n, const struct scan *c, int start, unsigned height);
void hle_picture(struct N64 *n);
/* The same before a task is drawn, which is all at once: the VI shows this one as long as the task would still take. */
void hle_ahead(struct N64 *n, const struct scan *c, int start, unsigned height);

#endif
