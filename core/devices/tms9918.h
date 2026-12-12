/* The TMS9918A video chip (SG-1000, ColecoVision, MSX1): 16 KB of VRAM,
 * eight write-only registers, a status register, and four modes: Graphics I
 * and II, multicolour and text, with 32 sprites, 4 to a line. The system
 * calls tms9918_line at the start of each line; the active picture is 256x192
 * in the chip's 16 fixed colours. Sources: Texas Instruments, "TMS9918A/
 * TMS9928A/TMS9929A Video Display Processors" (1982); MAME's tms9928a.cpp
 * for the undocumented details (the fifth-sprite number, mode mixes). */
#ifndef RETROCAST_TMS9918_H
#define RETROCAST_TMS9918_H

#include <stdint.h>

#define TMS9918_WIDTH 256
#define TMS9918_HEIGHT 192

typedef struct {
    uint8_t vram[0x4000];
    uint8_t reg[8];
    uint8_t status;                 /* bit 7 frame, 6 fifth sprite, 5 collision, 4-0 a sprite number */
    uint8_t fifth;                  /* bits 4-0 after a status read: the last sprite looked at */
    uint8_t latch;                  /* the control port's second byte is expected */
    uint8_t buffer;                 /* the data port's read-ahead */
    uint16_t addr;
    uint8_t frame[TMS9918_WIDTH * TMS9918_HEIGHT];  /* colours 1-15; 0 is black (a transparent backdrop) */
} Tms9918;

void tms9918_reset(Tms9918 *v);
/* Cuts a loaded state's registers to the bits the chip keeps. */
void tms9918_fix(Tms9918 *v);
uint8_t tms9918_read_data(Tms9918 *v);
uint8_t tms9918_read_status(Tms9918 *v);
void tms9918_write_data(Tms9918 *v, uint8_t val);
void tms9918_write_ctrl(Tms9918 *v, uint8_t val);
/* A line's start, 0 at the first active line: lines 0-191 are drawn with the
 * registers of that moment; the frame flag rises at line 193. */
void tms9918_line(Tms9918 *v, unsigned line);
uint32_t tms9918_rgb(unsigned colour);  /* XRGB8888 of colour 0-15 */

/* The interrupt line: the frame flag, when register 1 enables it. */
static inline int tms9918_irq(const Tms9918 *v) { return (v->status & 0x80) && (v->reg[1] & 0x20); }

#endif
