/* The scaled pass's drawings (rdp_job.h) in the words the GPU's shader reads:
 * no graphics API here. */
#ifndef N64_RDP_PACK_H
#define N64_RDP_PACK_H

#include "layout.h"
#include "rdp_job.h"
#include "vi_job.h"

enum { PACK_BINS = 4096 * 4096 / (TILE * TILE), PACK_ENTRIES = 1 << 20, PACK_RANGES = 1 << 17 };  /* a drawing past these is drawn in parts; one primitive never is, even 1024 x 1024 at 4x */

typedef struct rdp_range { uint32_t job, first, last; } rdp_range;   /* a primitive in one row of tiles */
typedef struct rdp_packer { uint32_t at[PACK_BINS + 1]; rdp_range range[PACK_RANGES]; } rdp_packer;  /* room to work in */

typedef struct rdp_uniforms {                                        /* the shader's Context */
    uint32_t color_at, depth_at, width, log2, size, format, origin[2], tiles[2], lines, color_first;
} rdp_uniforms;
typedef struct rdp_packed { uint32_t bins, jobs, lines, states; rdp_uniforms u; } rdp_packed;  /* the bytes of each, one after the other */

/* The most of each */
enum { PACK_BINS_BYTES = (PACK_BINS + 1 + PACK_ENTRIES) * 4, PACK_JOBS_BYTES = JOBS * JOB_WORDS * 4, PACK_STATES_BYTES = STATES * STATE_BYTES };
static inline uint32_t pack_lines(unsigned log2) { return (uint32_t)LINES << log2; }   /* LINES counts one more for each primitive */
static inline uint32_t pack_bytes(unsigned log2) { return PACK_BINS_BYTES + PACK_JOBS_BYTES + pack_lines(log2) * 4 + PACK_STATES_BYTES; }

typedef enum rdp_pack_result { PACK_DONE, PACK_NOTHING, PACK_TOO_MUCH } rdp_pack_result;
/* Jobs from..to of a drawing, for a copy 2^log2 times the console's, into `up` (pack_bytes) */
rdp_pack_result rdp_pack(rdp_packer *g, const drawing *d, unsigned from, unsigned to, unsigned log2, uint8_t *up, rdp_packed *out);

/* A picture: the shader's Vi, and its lists' words (VI_WORDS at most). Returns how many; *slots: filtered lines. Both zero on reuse. Clear previous.lines on RAM writes. */
typedef struct vi_uniforms {
    uint32_t control, size;
    int32_t row, step, left, line;
    uint32_t log2, field;
    int32_t xs, xadd, ys, yadd, hstart, first, last, count, lines, start;
    uint32_t width, height, repeats, unused[3];
} vi_uniforms;
enum { VI_WORDS = VI_ROWS * 3 };
uint32_t vi_pack(vi_uniforms *previous, const showing *m, unsigned log2, uint32_t list[VI_WORDS], vi_uniforms *u, uint32_t *slots);

typedef struct cells_uniforms { uint32_t phase, row, size, count, log2, unused[3]; } cells_uniforms;

/* The shader's tables: TABLE_WORDS */
void rdp_pack_tables(uint32_t *w);

#endif
