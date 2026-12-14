/* pce_vdc_test: sprite 0 collision on a VDC set up here, with no game ROM.
 * MAME 0.289's huc6270 and Mesen2's PceVdc set status bit 0 when another
 * sprite's opaque pixel lands on sprite 0's, with CR bit 0 enabled. */
#include <stdio.h>

#include "video.h"

enum { CR = 5, HSR = 10, HDR = 11, VPR = 12, VDW = 13 };
enum { ST_CR = 1, FIRST = 22 };

/* A fully opaque 16x16 pattern (plane 0 set, the others clear). */
static void pattern(PceVideo *v, unsigned index) {
    unsigned base = index * 64;
    v->vram[base] = 0xFFFF;
    v->vram[base + 16] = 0, v->vram[base + 32] = 0, v->vram[base + 48] = 0;
}

static void sat(PceVideo *v, unsigned i, int x, unsigned index, unsigned attr) {
    v->sat[i * 4 + 0] = 64;                 /* its first line, on the first row drawn */
    v->sat[i * 4 + 1] = (uint16_t)(32 + x); /* x is relative to the sprite's -32 offset */
    v->sat[i * 4 + 2] = (uint16_t)(index * 2);
    v->sat[i * 4 + 3] = (uint16_t)attr;
}

static void setup(PceVideo *v) {
    pce_video_reset(v);
    v->reg[VPR] = (uint16_t)((17 << 8) | 2);  /* start = 2 + 1 + 17 + 2 = 22 */
    v->reg[VDW] = 239;                        /* end = 22 + 240 */
    v->reg[HDR] = 31;                         /* 256 dots */
    v->reg[CR] = 0x40 | 1;                    /* sprites, collision IRQ enabled */
    pce_video_line(v, 0);                     /* latch the layout */
    pattern(v, 0);
    pattern(v, 1);
    v->rgb[257] = 0x00FF00;                   /* sprite palette 0, colour 1 */
    v->rgb[273] = 0xFF0000;                   /* sprite palette 1, colour 1 */
    v->rgb[1] = 0x0000FF;                     /* background colour 1 */
}

static void draw(PceVideo *v) { pce_video_display_point(v, FIRST); }

int main(void) {
    int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)
    PceVideo v;

    setup(&v);
    sat(&v, 0, 64, 0, 0);
    draw(&v);
    CHECK(!(v.status & ST_CR));  /* sprite 0 alone */
    CHECK(v.frame[64] != 0);

    sat(&v, 1, 64, 1, 1);
    draw(&v);
    CHECK(v.status & ST_CR);     /* sprite 1 on sprite 0's pixel */
    CHECK(vdc_irq(&v));
    CHECK(pce_vdc_read(&v, 0) & ST_CR);  /* read through the VDC's status port */
    CHECK(!(v.status & ST_CR));
    CHECK(pce_vdc_read(&v, 0) == 0);
    CHECK(!vdc_irq(&v));

    setup(&v);
    sat(&v, 0, 64, 0, 0);
    v.vram[64] = 0;              /* sprite 1's pixel is transparent */
    sat(&v, 1, 64, 1, 1);
    draw(&v);
    CHECK(!(v.status & ST_CR));

    setup(&v);
    v.vram[0] = 0;               /* sprite 0's pixel is transparent */
    sat(&v, 0, 64, 0, 0);
    sat(&v, 1, 64, 1, 1);
    draw(&v);
    CHECK(!(v.status & ST_CR));

    setup(&v);
    sat(&v, 0, 64, 0, 0);
    sat(&v, 1, 100, 1, 1);       /* opaque, but not on the same pixel */
    draw(&v);
    CHECK(!(v.status & ST_CR));

    setup(&v);
    sat(&v, 1, 64, 0, 0);
    sat(&v, 2, 64, 1, 1);        /* two sprites, but not sprite 0 */
    draw(&v);
    CHECK(!(v.status & ST_CR));

    setup(&v);
    sat(&v, 0, 64, 0, 0x80);     /* sprite 0 in front: priority doesn't matter */
    sat(&v, 1, 64, 1, 0);
    draw(&v);
    CHECK(v.status & ST_CR);

    setup(&v);
    v.reg[CR] = 0x40;            /* collision IRQ disabled */
    sat(&v, 0, 64, 0, 0);
    sat(&v, 1, 64, 1, 1);
    draw(&v);
    CHECK(!(v.status & ST_CR));

    setup(&v);
    v.reg[CR] = 0x40 | 0x80 | 1; /* background on as well */
    v.vram[8] = 0x0100;          /* tile 0x100 in the column at x 64-71 */
    v.vram[0x1000] = 0x0080;     /* with an opaque first pixel */
    sat(&v, 0, 64, 0, 0x80);
    draw(&v);
    CHECK(!(v.status & ST_CR));  /* background is not sprite 0's overlap */
    CHECK(v.frame[64] != 0);

    setup(&v);
    sat(&v, 0, 64, 0, 0);
    sat(&v, 1, 64, 1, 1);
    draw(&v);
    pce_video_display_point(&v, FIRST + 1);
    CHECK(v.status & ST_CR);     /* stays set until the status is read */

    /* Two displayed scanlines with different dot clocks and widths. */
    setup(&v);
    static uint32_t picture[PCE_VIDEO_CLOCKS * PCE_HEIGHT];
    v.reg[HDR] = 46;  /* 376 dots */
    pce_vce_write(&v, 0, 1);
    v.rgb[256] = 0x112233;
    sat(&v, 0, 360, 0, 0);
    draw(&v);
    CHECK(v.row[0].dots == 376 && v.row[0].clocks_per_dot == 3);
    int left = (PCE_VIDEO_CLOCKS - 1024) / 2 - 128 + 2 * 8 * 3;  /* HDS 0: 16 dots after hblank */
    int clocked;
    CHECK(pce_video_capture_width(&v, &clocked) == 376 && !clocked);
    pce_video_copy(&v, picture, PCE_VIDEO_CLOCKS, 1);
    CHECK(picture[left - 1] == 0x112233 && picture[left + 375 * 3 + 2] == 0x00FF00);

    v.reg[HDR] = 31;  /* 256 dots */
    v.reg[HSR] = 0x0400;  /* HDS 4: 16 dots right of HDS 2's centred picture (Galaga '88, Mednafen) */
    pce_vce_write(&v, 0, 0);
    v.rgb[256] = 0x445566;
    sat(&v, 0, 0, 0, 0);
    v.sat[0]++;  /* sprite pattern row 0 on the next line */
    pce_video_display_point(&v, FIRST + 1);
    CHECK(v.row[1].dots == 256 && v.row[1].clocks_per_dot == 4);
    CHECK(pce_video_capture_width(&v, &clocked) == PCE_VIDEO_CLOCKS && clocked);
    pce_video_copy(&v, picture, PCE_VIDEO_CLOCKS, 1);
    const uint32_t *second = picture + PCE_VIDEO_CLOCKS;
    int second_left = (PCE_VIDEO_CLOCKS - 256 * 4) / 2 + 16 * 4;
    CHECK(second[second_left] == 0x00FF00 && second[second_left + 63] == 0x00FF00);
    CHECK(second[second_left + 64] == 0 && second[second_left - 1] == 0x445566 && picture[left - 1] == 0x112233);
    CHECK(picture[left + 375 * 3 + 2] == 0x00FF00);

    /* The scroll latch (Mednafen's HDS_PART2): Cratermaze's HSR $0202, HDR $041F at 5.37 MHz
     * latch 4 + 40 + 24 + 1 = 69 dots, 276 clocks, after the raster interrupt: 39 into the
     * line. A BYR write after it, before the line is drawn, waits for the next line. */
    setup(&v);
    v.reg[HSR] = 0x0202, v.reg[HDR] = 0x041F;
    pce_vce_write(&v, 0, 0);
    CHECK(pce_video_latch_at(&v) == RASTER_AT + 276 - PCE_LINE_CLOCKS);
    v.reg[HSR] = 0x1F1F, v.reg[HDR] = 0x7F1F;  /* a latch past the display point waits for none */
    CHECK(pce_video_latch_at(&v) == DISPLAY_AT);
    v.reg[HSR] = 0x0202, v.reg[HDR] = 0x041F;
    v.reg[CR] = 0x80;                          /* background only */
    v.vram[0] = 1;                             /* BAT row 0: tile 1; row 1: tile 0 (blank) */
    v.vram[16] = 0xFF;                         /* tile 1, line 0: colour 1 */
    v.bg_y = 0;
    pce_video_latch(&v);
    pce_vdc_write(&v, 0, 8), pce_vdc_write(&v, 2, 8), pce_vdc_write(&v, 3, 0);  /* BYR = 8, late */
    draw(&v);
    CHECK(v.frame[0] == v.rgb[1] && v.bg_y == 8);   /* drawn with the latched line 0 */
    pce_video_latch(&v);
    pce_video_display_point(&v, FIRST + 1);
    CHECK(v.frame[PCE_MAX_WIDTH] == v.rgb[0]);      /* the next line takes BYR: tile row 1 */

    if (!failures) puts("pce vdc: all checks passed");
    return failures != 0;
}
