/* The TMS9918A (tms9918.h). The control port takes two bytes: the address's
 * low byte, then its high six bits with bit 6 set for a write; bit 7 set
 * writes the first byte to register (second & 7) instead. Data reads go
 * through a one-byte read-ahead, refilled after each access. */
#include <stdbool.h>
#include <string.h>

#include "tms9918.h"

void tms9918_reset(Tms9918 *v) { memset(v, 0, sizeof *v); }

/* ---- ports ---- */
uint8_t tms9918_read_data(Tms9918 *v) {
    uint8_t r = v->buffer;
    v->buffer = v->vram[v->addr];
    v->addr = (v->addr + 1) & 0x3FFF;
    v->latch = 0;
    return r;
}

void tms9918_write_data(Tms9918 *v, uint8_t val) {
    v->vram[v->addr] = val;
    v->buffer = val;
    v->addr = (v->addr + 1) & 0x3FFF;
    v->latch = 0;
}

/* Reading the status clears the flags; bits 4-0 keep the last sprite looked at. */
uint8_t tms9918_read_status(Tms9918 *v) {
    uint8_t r = v->status;
    v->status = v->fifth;
    v->latch = 0;
    return r;
}

static const uint8_t used[8] = {0x03, 0xFB, 0x0F, 0xFF, 0x07, 0x7F, 0x07, 0xFF};  /* the bits each register keeps */

void tms9918_fix(Tms9918 *v) {
    for (int i = 0; i < 8; i++) v->reg[i] &= used[i];
    v->addr &= 0x3FFF, v->latch &= 1, v->fifth &= 31;
}

static void remap_vram(Tms9918 *v, bool mode16k) {
    uint8_t previous[sizeof v->vram];
    memcpy(previous, v->vram, sizeof previous);
    /* On 16 KiB DRAM the row and column each have seven pins. In 4K
     * mode the column's seventh pin gets A12 instead of A6. Keep VRAM
     * in the current logical order for both port access and rendering. */
    for (unsigned row = 0; row < 128; ++row) {
        for (unsigned column_half = 0; column_half < 2; ++column_half) {
            unsigned addr16 = row * 128 + column_half * 64;
            unsigned addr4 = (row % 64) * 64 + column_half * 4096 + (row / 64) * 8192;
            memcpy(v->vram + (mode16k ? addr16 : addr4),
                   previous + (mode16k ? addr4 : addr16), 64);
        }
    }
}

void tms9918_write_ctrl(Tms9918 *v, uint8_t val) {
    if (!v->latch) {
        v->addr = (uint16_t)((v->addr & 0x3F00) | val);
        v->latch = 1;
        return;
    }
    v->latch = 0;
    v->addr = (uint16_t)((val & 0x3F) << 8 | (v->addr & 0xFF));
    if (val & 0x80) {
        unsigned reg = val & 7;
        uint8_t data = (uint8_t)(v->addr & used[reg]);
        if (reg == 1 && ((v->reg[1] ^ data) & 0x80))
            remap_vram(v, (data & 0x80) != 0);
        v->reg[reg] = data;
    } else if (!(val & 0x40)) tms9918_read_data(v);  /* a read address: the read-ahead is filled at once */
}

/* The 16 colours (MAME's, from the data sheet's voltages); 0 is transparent, shown black. */
uint32_t tms9918_rgb(unsigned colour) {
    static const uint32_t rgb[16] = {
        0x000000, 0x000000, 0x21C842, 0x5EDC78, 0x5455ED, 0x7D76FC, 0xD4524D, 0x42EBF5,
        0xFC5554, 0xFF7978, 0xD4C154, 0xE6CE80, 0x21B03B, 0xC95BBA, 0xCCCCCC, 0xFFFFFF};
    return 0xFF000000u | rgb[colour & 15];
}

/* ---- drawing ---- */
/* Two colours from a colour byte: the high nibble for set bits, the low for clear; 0 shows the backdrop. */
static void pattern8(uint8_t *out, uint8_t bits, uint8_t colour, unsigned backdrop) {
    unsigned fg = colour >> 4 ? colour >> 4 : backdrop, bg = colour & 15 ? colour & 15 : backdrop;
    for (unsigned i = 0; i < 8; i++) out[i] = (uint8_t)(bits >> (7 - i) & 1 ? fg : bg);  /* not bits <<= 1: MSVC 19.51 /O2 got that loop wrong */
}

/* The background of one line in the mode set by M1 (reg 1 bit 4), M2 (reg 1
 * bit 3) and M3 (reg 0 bit 1). With M3, the colour and pattern tables are
 * split in three for the screen's thirds and their addresses are masks. */
static void background(Tms9918 *v, uint8_t *out, unsigned y) {
    const uint8_t *r = v->reg;
    unsigned backdrop = r[7] & 15, m3 = r[0] & 2, mode = (r[1] & 0x10 ? 1 : 0) | (r[1] & 8 ? 4 : 0) | m3;
    unsigned colour = m3 ? (r[3] & 0x80) << 6 : r[3] << 6, pattern = m3 ? (r[4] & 4) << 11 : r[4] << 11;
    unsigned cmask = (r[3] & 0x7F) << 3 | 7, pmask = (r[4] & 3) << 8 | 0xFF, third = (y >> 6) << 8;
    if (mode & 1) {  /* text: 40 columns of 6 pixels, between 6 and 10 pixels of backdrop */
        const uint8_t *names = &v->vram[(r[2] << 10) + (y >> 3) * 40];
        unsigned fg = r[7] >> 4 ? r[7] >> 4 : backdrop;
        memset(out, (int)backdrop, TMS9918_WIDTH);
        for (unsigned c = 0; c < 40; c++) {
            unsigned n = mode == 3 ? (names[c] + third) & pmask : names[c];
            uint8_t bits = mode & 4 ? 0xF0 : v->vram[(pattern + n * 8 + (y & 7)) & 0x3FFF];  /* M1 with M2: stripes */
            for (unsigned i = 0; i < 6; i++) out[6 + c * 6 + i] = (uint8_t)(bits >> (7 - i) & 1 ? fg : backdrop);  /* as pattern8 */
        }
        return;
    }
    const uint8_t *names = &v->vram[(r[2] << 10) + (y >> 3) * 32];
    for (unsigned c = 0; c < 32; c++) {
        unsigned n = names[c];
        if (mode == 4)  /* multicolour: a 4x4 block of each nibble's colour */
            pattern8(out + c * 8, 0xF0, v->vram[(pattern + n * 8 + (y >> 2 & 7)) & 0x3FFF], backdrop);
        else if (mode == 6)
            pattern8(out + c * 8, 0xF0, v->vram[(pattern + ((n + (y >> 2 & 7) + third) & pmask) * 8) & 0x3FFF], backdrop);
        else if (mode == 2)  /* Graphics II: a colour byte for each pattern row */
            pattern8(out + c * 8, v->vram[pattern + ((n + third) & pmask) * 8 + (y & 7)],
                     v->vram[colour + ((n + third) & cmask) * 8 + (y & 7)], backdrop);
        else  /* Graphics I: a colour byte for each 8 patterns */
            pattern8(out + c * 8, v->vram[(pattern + n * 8 + (y & 7)) & 0x3FFF], v->vram[(colour + (n >> 3)) & 0x3FFF], backdrop);
    }
}

/* Sprites, 8x8 or 16x16 (reg 1 bit 1), doubled by bit 0. The attribute table
 * holds Y, X, the pattern and the colour (bit 7 moves the sprite 32 pixels
 * left); Y 208 ends the list, and Y + 1 is the first line. A fifth sprite
 * on a line is not drawn and raises the fifth-sprite flag; two sprites'
 * pixels meeting raise the collision flag, transparent ones included. */
static void sprites(Tms9918 *v, uint8_t *out, unsigned y) {
    const uint8_t *r = v->reg;
    unsigned size = r[1] & 2 ? 16 : 8, mag = r[1] & 1, height = size << mag, found = 0;
    uint8_t drawn[TMS9918_WIDTH] = {0};  /* 1 a sprite's pixel, 2 a coloured one */
    const uint8_t *sat = &v->vram[r[5] << 7];
    int fifth = 0;
    for (unsigned i = 0; i < 32; i++, sat += 4) {
        v->fifth = (uint8_t)i;
        if (sat[0] == 208) break;
        int top = (sat[0] > 0xE0 ? (int)sat[0] - 256 : sat[0]) + 1;
        if ((int)y < top || (int)y >= top + (int)height) continue;
        if (++found == 5) { fifth = 1; break; }
        unsigned row = ((unsigned)((int)y - top) >> mag) & 15, colour = sat[3] & 15;
        unsigned name = size == 16 ? sat[2] & 0xFC : sat[2];
        int x0 = sat[1] - (sat[3] & 0x80 ? 32 : 0);
        for (unsigned px = 0; px < height; px++) {
            unsigned p = px >> mag;  /* columns 8-15 come from the pattern 16 bytes on */
            uint8_t bits = v->vram[((r[6] << 11) + name * 8 + row + (p & 8) * 2) & 0x3FFF];
            int x = x0 + (int)px;
            if (x < 0 || x >= TMS9918_WIDTH || !(bits << (p & 7) & 0x80)) continue;
            if (drawn[x]) v->status |= 0x20;
            drawn[x] |= 1;
            if (colour && !(drawn[x] & 2)) drawn[x] |= 2, out[x] = (uint8_t)colour;
        }
    }
    if (!(v->status & 0x40)) {
        v->status = (uint8_t)((v->status & 0xE0) | v->fifth);
        if (fifth && !(v->status & 0x80)) v->status |= 0x40;
    }
}

void tms9918_line(Tms9918 *v, unsigned line) {
    if (line == 193) v->status |= 0x80;
    if (line >= TMS9918_HEIGHT) return;
    uint8_t *out = v->frame + line * TMS9918_WIDTH;
    if (!(v->reg[1] & 0x40)) { memset(out, v->reg[7] & 15, TMS9918_WIDTH); return; }  /* blanked */
    background(v, out, line);
    if (v->reg[1] & 0x10) v->fifth = 31;  /* no sprites in text mode */
    else sprites(v, out, line);
}
