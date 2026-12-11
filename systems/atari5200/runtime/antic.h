#ifndef ATARI5200_ANTIC_H
#define ATARI5200_ANTIC_H
#include "gtia.h"

enum { A52_WIDTH = 384, A52_HEIGHT = 240, A52_FIRST_LINE = 8, A52_LINES = 262, A52_CYCLES = 114, A52_DMA_END = 106 };

typedef struct {
    uint8_t reg[16];
    uint8_t status, instruction, row, remaining, waiting, scrolling, scroll_tail;
    uint16_t list, screen, row_address;
    uint8_t data[48];
    /* The line being drawn (a52_antic_draw): its mode, cells and character data
     * and the pixels drawn so far. */
    uint8_t row_on, row_mode, row_count, row_y, row_font_row, row_glyphs;
    uint8_t hires_lost, vblank_hires, row_load, dma_start, dma_stop, dma_carry;
    unsigned row_visible, row_start, drawn, row_fetch, row_rate; /* fetch: the first font byte's cycle */
    uint8_t letters[48];
    uint8_t frame[A52_HEIGHT][A52_WIDTH]; /* GTIA hue/luminance codes. */
} A52Antic;

typedef uint8_t (*A52DmaRead)(void *bus, uint16_t address);
/* A character line's font bytes, each at its own cycle (3 after its name,
 * Altirra Hardware Reference Manual 4.14): those before cycle, with CHBASE
 * and CHACTL as they are now (called before a write to either). */
void a52_antic_fetch(A52Antic *antic, A52DmaRead read, void *bus, unsigned cycle);
/* Past the DMA cutoff, ANTIC still latches the data bus for a glyph fetch. */
void a52_antic_virtual_fetch(A52Antic *antic, unsigned cycle, uint8_t value);
/* Update the current line's DMA edges after a DMACTL or HSCROL write. */
void a52_antic_retime(A52Antic *antic, A52DmaRead read, void *bus, unsigned cycle,
                      uint8_t steal[A52_CYCLES]);
/* Carry any playfield DMA clock pulses that survive the stop edge into the next line. */
void a52_antic_end_line(A52Antic *antic, unsigned line);
void a52_antic_vscroll(A52Antic *antic, uint8_t value, int update_tail);
/* Draw the line's pixels up to x (of A52_WIDTH) with GTIA's registers as they
 * are now: called before a GTIA write lands (its pixel) and at the line's end. */
void a52_antic_draw(A52Antic *antic, A52Gtia *gtia, A52DmaRead read, void *bus, unsigned x);
/* The cycles of the line ANTIC takes from the CPU, as a52_antic_line will
 * do them (called at the line's start, before it): steal[c] = 1 for cycle c.
 * After the Altirra Hardware Reference Manual, 4.14 Scan line timing:
 * missiles at 0, the display list at 1 (an address at 6 and 7), players at
 * 2-5, playfield fetches at their rate from where the width (and scroll)
 * puts them, never past 105, and nine refresh cycles from 25, every 4, a
 * blocked one moved to the next free cycle (one at a time, the rest dropped). */
void a52_antic_dma(const A52Antic *antic, unsigned line, A52DmaRead peek, void *bus, uint8_t steal[A52_CYCLES]);
unsigned a52_antic_line(A52Antic *antic, A52Gtia *gtia, unsigned line, A52DmaRead read,
                        void *bus, uint8_t triggers, uint8_t *nmi);
#endif
