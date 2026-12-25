/* A primitive as the RDP's queue holds it, for those who draw it: rdp.c, and
 * the GPU's pass (gpu/). */
#ifndef N64_RDP_JOB_H
#define N64_RDP_JOB_H

#include <stddef.h>

#include "rdp.h"
#include "scaled.h"

enum { FMT_RGBA, FMT_YUV, FMT_CI, FMT_IA, FMT_I };
enum { CYCLE_1, CYCLE_2, CYCLE_COPY, CYCLE_FILL };

enum { S, T, Z, W };

typedef struct prim {
    int32_t xh, xm, xl, dxhdy, dxmdy, dxldy;    /* 16.15 */
    int32_t yh, ym, yl;                         /* 12.2 */
    bool flip, offset, rectangle;               /* offset: attributes latched on the last subline */
    uint32_t tile, max_level;
    int32_t c[4], cdx[4], cde[4], cdy[4];       /* RGBA, 16.16 */
    int32_t t[4], tdx[4], tde[4], tdy[4];       /* S, T, Z, W */
    int32_t dz, dz_log;
} prim;

typedef struct span {
    int32_t c[4], t[4];
    int32_t left[4], right[4];                  /* per subline, in eighths of a pixel */
    int32_t base_x, start, end, lod_length;
    int32_t full, full_end;                     /* the pixels wholly inside */
    bool valid;
} span;

/* The modes decoded once per primitive. */
typedef struct modes {
    int cycle;
    bool perspective, detail, sharpen, tex_lod, tlut, tlut_ia, quad, mid, bilerp[2], convert_one;
    bool force_blend, alpha_cvg, cvg_alpha, color_on_cvg, image_read, z_update, z_compare, aa, alpha_test, alpha_dither;
    int rgb_dither, a_dither, cvg_dest, z_mode;
    uint8_t blend[2][4];                        /* 1a, 1b, 2a, 2b of each cycle */
    uint8_t rgb[2][4], alpha[2][4];             /* the combiner's selectors: a, b, c, d */
    uint8_t pick[2][4][4];                      /* and for each channel their places in `inputs` */
    bool shade;                                 /* the shade is read */
    bool texel0, texel1, later0, later1, lod, noise;    /* later: the next pixel's */
} modes;

modes rdp_modes(const rdp *r);
/* About how long pixels take that all pass, in RCP cycles. */
uint64_t rdp_time(const struct N64 *n, const rdp *r, const modes *m, uint32_t lines, uint32_t pixels);

typedef union inputs {
    struct {
        int32_t combined[4], texel0[4], texel1[4], shade[4], lod_frac, noise;
        int32_t prim[4], env[4], key_center[3], key_scale[3], prim_lod_frac, k4, k5, zero, one;
    };
    int32_t at[37];
} inputs;
#define AT(field) (offsetof(inputs, field) / sizeof(int32_t))

/* What the pixels of a primitive share, and what one leaves for the next. */
typedef struct brush {
    inputs in, later;                           /* later: the next pixel's, as far as this one needs them */
    int32_t fog[4], blend[4];
    uint32_t color;                             /* the framebuffer's colour and depth shifts at the last pixel */
    int32_t shift[2];
    uint32_t seed;                              /* the noise's: the primitive's number */
    int32_t x, st[2], lod_frac;                 /* the texture unit's work already done for pixel x */
    uint32_t tile0, tile1;
    bool overflow, sampled0, sampled1;          /* and whether later's texels are that pixel's */
    int32_t group;                              /* the last 8 pixels written to, and how many such groups */
    uint16_t written;
} brush;

typedef struct pace {
    uint32_t pixel, start, failed, passed;      /* a pixel, a line; a group of 8 with nothing or something written, in 1/40 */
    uint32_t shared[2];                         /* what the VI adds to those, in 1/1000 */
} pace;

typedef struct line {
    span s;
    uint32_t color;                             /* the brush after the line, if it drew */
    int32_t shift[2];
    bool drew;
    uint16_t written;                           /* groups of 8 pixels with one that was written */
} line;

typedef struct job {
    prim p;
    modes m;
    brush b;
    const rdp *r;
    line *lines;                                /* from first to last, and one more */
    int32_t first, last;
    pace t;
    uint64_t ahead, from;                       /* it starts so long after the one before, and not before `from` */
} job;

enum { JOBS = 1024, STATES = 256, LINES = 16384 };

/* The queue as a message (scaled.h): the jobs and the registers they point to follow. */
typedef struct drawing { unsigned jobs, pixels; bool chained; _Alignas(64) job job[]; } drawing;
/* A message of scaled.h: a drawing, drawn into the plane by the processor. */
void rdp_draw_scaled(n64_scaled *s, const void *message);
/* 1/w and the blender's divider */
void rdp_tables(int32_t rcp[65], uint8_t divide[0x8000]);

#endif
