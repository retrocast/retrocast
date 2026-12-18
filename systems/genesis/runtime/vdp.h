/* The VDP (systems/genesis/docs/roadmap.md D2): registers, the data and control
 * ports, VRAM, CRAM and VSRAM, the three DMA kinds, the H/V counter, the
 * vertical and horizontal interrupts, and a line renderer (planes A and B
 * with full, per-cell and per-line scrolling, the window, sprites with
 * their limits and masking, priorities, shadow/highlight, H32/H40).
 * Mode 5 only. The raster advances before visible changes (vdp.c). */
#ifndef GENESIS_VDP_H
#define GENESIS_VDP_H

#include <stdint.h>

struct Md;

typedef struct Vdp {
    uint8_t vram[0x10000];   /* big endian: byte 0 is the upper half of word 0 */
    uint16_t cram[64];       /* ----BBB-GGG-RRR- */
    uint16_t vsram[40];
    uint8_t reg[24];
    uint16_t hv_latch;
    uint16_t addr;
    uint16_t addr_latch;     /* address bits 15-14 from the last second word */
    uint8_t code;            /* CD5-CD0: target and direction, bit 5 DMA */
    uint8_t pending;         /* the first word of a command was written */
    uint8_t fill;            /* DMA fill armed, waiting for the FIFO to drain */
    uint8_t vint, hint;      /* pending (vint is also the status' F flag) */
    uint64_t vint_at;        /* when the VINT reaches the 68000, after the F flag (0: it has) */
    uint8_t spr_status;      /* status bits 6 (too many sprites on a line) and 5 (collision) */
    uint8_t odd;             /* interlace: this frame's field */
    int hcount;              /* H interrupt counter */
    uint8_t sat_cache[80 * 4]; /* Y, size and link bytes captured on VRAM port writes */
    uint64_t fill_next;      /* next fill slot, zero while idle */
    uint64_t copy_next;      /* next internal DMA copy slot, zero while idle */
    uint8_t copy_write, copy_byte; /* latched source byte waiting for the destination slot */
    struct {                 /* the 4-entry write FIFO: a word with its own address and code */
        uint64_t low_at;     /* VRAM low-byte slot, zero once written */
        uint64_t done;       /* master clock when it reaches memory */
        uint16_t addr, value;
        uint8_t code;
    } fifo[4];
    uint8_t fifo_w, fifo_n;  /* the entry written next; entries waiting */
    int frame_w, frame_h;    /* of `frame`: 256 or 320 by 224 or 240 */
    uint32_t fb[320 * 240];  /* the frame being drawn, 0xRRGGBB */
    uint32_t frame[320 * 240];  /* the last whole frame (copied at vertical blank) */
} Vdp;

/* The in-flight line. Planes are fetched in two-cell columns and sprites
 * are sampled once for the line. The palette is read when pixels are emitted. */
typedef struct {
    uint16_t x, fetched, width;
    uint16_t hscroll[2], vscroll[2];
    uint8_t a[320], b[320], sprites[320];
    uint16_t next_width;  /* nonzero: the next line, fetched at the V counter step (vdp_line_end) */
    uint16_t next_hscroll[2], next_vscroll[2];
    uint8_t next_a[320], next_b[320], next_sprites[320];
} VdpScanline;

int vdp_height(const struct Md *m);  /* lines of picture: 224, or 240 in V30 */
uint16_t vdp_port_read(struct Md *m, uint32_t a);  /* $C00000-$C0000F */
void vdp_port_write(struct Md *m, uint32_t a, uint16_t v, uint64_t now);
void vdp_vblank(struct Md *m);      /* the first line below the picture begins */
void vdp_vint_raise(struct Md *m);  /* at vdp.vint_at: the 68000 sees the VINT */
void vdp_line_end(struct Md *m, int line);  /* V counter step and H interrupt */
void vdp_finish_line(struct Md *m, uint64_t end);  /* emit the rest of the line */
void vdp_iack(struct Md *m, int level);

#endif
