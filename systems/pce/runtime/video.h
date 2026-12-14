/* The PC Engine's video: the HuC6270 VDC (VRAM, background, sprites, DMA,
 * its interrupts) and the HuC6260 VCE (the 512 colours). Drawn a line at a
 * time, at the display point, with the registers as they are then. */
#ifndef PCE_VIDEO_H
#define PCE_VIDEO_H

#include <stdint.h>

enum {
    PCE_LINES = 263,           /* a frame */
    PCE_LINE_CLOCKS = 1365,    /* master clocks (21.477 MHz) a line */
    PCE_FIRST_LINE = 22,       /* the first line of the picture kept: MAME's (its frame starts 4 lines
                                * into vsync, its screen at line 18 of that); line 0 is the last row */
    PCE_HEIGHT = 242,
    PCE_MAX_WIDTH = 512,
    PCE_VIDEO_CLOCKS = (PCE_LINE_CLOCKS + 3) & ~3,  /* whole scanline, rounded for the frontend's 4-clock dots */
};

typedef struct {
    uint32_t border;
    uint16_t dots;            /* zero for a border line */
    uint8_t clocks_per_dot;
    uint8_t hds;              /* the display starts (HDS + 2) * 8 dots after hblank, whatever HSW */
} PceVideoRow;

typedef struct {
    uint16_t vram[0x8000];
    uint16_t sat[256];        /* sprite attribute table, copied from VRAM */
    uint16_t reg[32];
    uint8_t ar;               /* the register selected */
    uint8_t status;           /* CR OR RR DS DV VD (bits 0-5) */
    uint16_t read_latch;
    uint8_t satb_pending;     /* DVSSR written: copy the SAT at the next vblank */
    uint8_t satb_countdown;   /* lines until the SAT DMA's interrupt (MAME: 4 after the copy) */
    uint16_t bg_y;            /* the background line drawn next */
    uint16_t raster;          /* 64 on the line before display starts */
    int start, end;           /* displayed lines this frame */

    uint16_t pal[512];        /* VCE: 9-bit GRB; 0-255 background, 256-511 sprites */
    uint32_t rgb[512];
    uint16_t vce_addr;
    uint8_t vce_ctrl;

    uint32_t frame[PCE_HEIGHT * PCE_MAX_WIDTH];  /* 0x00RRGGBB */
    int width;                /* the last active line's width, also the width in older states */
    PceVideoRow row[PCE_HEIGHT];
    uint16_t latch_x, latch_y;  /* the scroll the line being drawn took at its latch point (last: older states lack it) */
} PceVideo;

void pce_video_reset(PceVideo *v);
/* Fixed-clock video for the frontend. The headless tool keeps native dots
 * for uniform frames and uses the clocked image for mixed modes. */
int pce_video_capture_width(const PceVideo *v, int *clocked);
void pce_video_copy(const PceVideo *v, uint32_t *rgb, int width, int clocked);
uint8_t pce_vdc_read(PceVideo *v, unsigned port);              /* port 0-3 */
void pce_vdc_write(PceVideo *v, unsigned port, uint8_t value);
uint8_t pce_vce_read(PceVideo *v, unsigned port);              /* port 0-7 */
void pce_vce_write(PceVideo *v, unsigned port, uint8_t value);
/* Three points in each line (0 = the first line of vsync), as MAME's
 * huc6270 places them: the vblank interrupt and SAT DMA early in the first
 * line after the display (DISPLAY_AT), the raster compare at hsync
 * (RASTER_AT), and the line's end, where the counters step.
 * Apart, so a handler that reads the status for one does not clear the
 * other. */
enum { DISPLAY_AT = 200, RASTER_AT = 1128 };
/* Where in the line the scroll is latched (Mednafen's HDS_PART2), at most DISPLAY_AT. */
unsigned pce_video_latch_at(const PceVideo *v);
void pce_video_latch(PceVideo *v);
void pce_video_mix_line(PceVideo *a, PceVideo *b, const uint8_t vpc[7], int line);
void pce_video_display_point(PceVideo *v, int line);
void pce_video_raster_point(PceVideo *v);
void pce_video_line(PceVideo *v, int line);
/* The VDC's interrupt line (IRQ1). */
static inline int vdc_irq(const PceVideo *v) { return (v->status & 0x3F) != 0; }

#endif
