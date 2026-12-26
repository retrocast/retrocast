/* The RDP: the display lists' commands drawn in software, pixel for pixel
 * as the console draws them. DPC (its command registers) is here too. */
#ifndef N64_RDP_H
#define N64_RDP_H

#include <stdbool.h>
#include <stdint.h>

struct N64;

/* DPC_STATUS */
enum { DPC_XBUS = 1, DPC_FREEZE = 2, DPC_FLUSH = 4, DPC_GCLK = 8, DPC_TMEM = 16, DPC_PIPE = 32,
       DPC_CMD = 64, DPC_READY = 128, DPC_END_VALID = 512, DPC_START_VALID = 1024 };

typedef struct rdp_tile {
    uint32_t fmt, size, line, addr, palette;    /* line and addr in bytes of TMEM */
    bool clamp_s, clamp_t, mirror_s, mirror_t;
    uint32_t mask_s, mask_t, shift_s, shift_t;
    int32_t slo, shi, tlo, thi;                 /* 10.2 */
} rdp_tile;

typedef struct rdp {
    uint32_t start, end, current, status;       /* DPC: status as the register's bits 0-10 */
    uint32_t words[44], count;                  /* a command's words, as far as they have come */
    uint64_t busy;                              /* when the work so far ends, in half CPU cycles */

    uint8_t tmem[4096];
    rdp_tile tile[8];
    uint32_t mode[2], combine[2];               /* SET_OTHER_MODES and SET_COMBINE as sent */
    uint32_t fill, fog, blend, prim, env;       /* RRGGBBAA */
    int32_t prim_min_lod, prim_lod_frac, prim_z, prim_dz;
    int32_t convert[6], key_center[3], key_scale[3];
    int32_t sxlo, sylo, sxhi, syhi;             /* the scissor, 10.2 */
    bool interlace, keep_odd;
    uint32_t color_addr, color_width, color_fmt, color_size, z_addr;
    uint32_t tex_addr, tex_width, tex_size;
    uint32_t primitives;                        /* seeds the noise */
    int32_t last_mem[4], last_shift[2];         /* the framebuffer's colour and depth shifts at the last pixel */
} rdp;

enum { DPC_BUSY = 0x68 };                        /* status: clock, pipe and command buffer */

void rdp_init(void);                            /* fills the tables */
uint32_t dpc_read(struct N64 *n, unsigned r);
void dpc_write(struct N64 *n, unsigned r, uint32_t v);
void rdp_flush(struct N64 *n);                  /* draws what is still waiting; before anything looks at the picture */

/* A command that sets registers or loads TMEM, on any set of registers; its RCP cycles. */
uint32_t rdp_set(const struct N64 *n, rdp *r, const uint32_t *w);
/* A tile's texels from its corner on, wrapped as it says: RGBA, a byte each. ia: the TLUT's colours are. */
void rdp_texture(const rdp *r, const rdp_tile *t, bool tlut, bool ia, unsigned width, unsigned height, uint8_t *rgba);

/* A frozen RDP stands at the SYNC_FULL at `a`, for when it goes on. False: it is not frozen. */
bool rdp_stand(struct N64 *n, uint32_t a);

/* The machine's side (n64.c): SYNC_FULL's interrupt, due at rdp.busy. */
void n64_rdp_sync(struct N64 *n);

/* vi.c: the field as the VI's registers and filters show it, into n->picture. */
void vi_scanout(struct N64 *n);
void vi_ahead(struct N64 *n);          /* what it would show now, for fast graphics (hle_ahead) */

#endif
