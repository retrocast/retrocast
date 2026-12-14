/* HuC6270 VDC and HuC6260 VCE (video.h). Registers, VRAM layout and the
 * sprite and background formats from the PC Engine developer documents
 * (HuC6270 manual as summarized by Charles MacDonald's pcetech.txt) and
 * Mesen2's PceVdc, from memory; checked by games reaching their titles. */
#include "video.h"

#include <string.h>

enum { MAWR, MARR, VWR, CR = 5, RCR, BXR, BYR, MWR, HSR, HDR, VPR, VDW, VCR, DCR, SOUR, DESR, LENR, DVSSR };
enum { ST_CR = 1, ST_OR = 2, ST_RR = 4, ST_DS = 8, ST_DV = 16, ST_VD = 32 };

static void set_rgb(PceVideo *v, unsigned i) {
    unsigned c = v->pal[i], g = c >> 6 & 7, r = c >> 3 & 7, b = c & 7;
    v->rgb[i] = (r * 255 / 7) << 16 | (g * 255 / 7) << 8 | (b * 255 / 7);
}

void pce_video_reset(PceVideo *v) {
    memset(v, 0, sizeof *v);
    for (unsigned i = 0; i < 512; i++) set_rgb(v, i);
    v->width = 256;
}

static unsigned increment(const PceVideo *v) {
    static const unsigned step[4] = {1, 32, 64, 128};
    return step[v->reg[CR] >> 11 & 3];
}

static void vram_dma(PceVideo *v) {
    uint16_t src = v->reg[SOUR], dst = v->reg[DESR], len = v->reg[LENR];
    int ds = v->reg[DCR] & 4 ? -1 : 1, dd = v->reg[DCR] & 8 ? -1 : 1;
    for (;;) {
        if (dst < 0x8000) v->vram[dst] = v->vram[src & 0x7FFF];
        src = (uint16_t)(src + ds), dst = (uint16_t)(dst + dd);
        if (!len--) break;
    }
    v->reg[SOUR] = src, v->reg[DESR] = dst, v->reg[LENR] = 0xFFFF;
    if (v->reg[DCR] & 2) v->status |= ST_DV;
}

uint8_t pce_vdc_read(PceVideo *v, unsigned port) {
    switch (port & 3) {
    case 0: {
        uint8_t s = v->status;
        v->status = 0;
        return s;
    }
    case 2: return (uint8_t)v->read_latch;
    case 3: {
        uint8_t hi = (uint8_t)(v->read_latch >> 8);
        if (v->ar == VWR) {
            v->reg[MARR] = (uint16_t)(v->reg[MARR] + increment(v));
            v->read_latch = v->vram[v->reg[MARR] & 0x7FFF];
        }
        return hi;
    }
    }
    return 0;
}

void pce_vdc_write(PceVideo *v, unsigned port, uint8_t value) {
    port &= 3;
    if (port == 0) { v->ar = value & 0x1F; return; }
    if (port == 1) return;
    uint16_t *r = &v->reg[v->ar];
    *r = port == 2 ? (uint16_t)((*r & 0xFF00) | value) : (uint16_t)((*r & 0x00FF) | value << 8);
    if (v->ar == BYR) v->bg_y = *r;
    if (port != 3) return;
    switch (v->ar) {
    case VWR:
        if (v->reg[MAWR] < 0x8000) v->vram[v->reg[MAWR]] = *r;
        v->reg[MAWR] = (uint16_t)(v->reg[MAWR] + increment(v));
        break;
    case MARR: v->read_latch = v->vram[*r & 0x7FFF]; break;
    case LENR: vram_dma(v); break;
    case DVSSR: v->satb_pending = 1; break;
    }
}

uint8_t pce_vce_read(PceVideo *v, unsigned port) {
    switch (port & 7) {
    case 4: return (uint8_t)v->pal[v->vce_addr];
    case 5: {
        uint8_t hi = (uint8_t)(v->pal[v->vce_addr] >> 8 | 0xFE);
        v->vce_addr = (v->vce_addr + 1) & 0x1FF;
        return hi;
    }
    }
    return 0xFF;
}

void pce_vce_write(PceVideo *v, unsigned port, uint8_t value) {
    switch (port & 7) {
    case 0: v->vce_ctrl = value; break;
    case 2: v->vce_addr = (uint16_t)((v->vce_addr & 0x100) | value); break;
    case 3: v->vce_addr = (uint16_t)((v->vce_addr & 0xFF) | (value & 1) << 8); break;
    case 4:
        v->pal[v->vce_addr] = (uint16_t)((v->pal[v->vce_addr] & 0x100) | value);
        set_rgb(v, v->vce_addr);
        break;
    case 5:
        v->pal[v->vce_addr] = (uint16_t)((v->pal[v->vce_addr] & 0xFF) | (value & 1) << 8);
        set_rgb(v, v->vce_addr);
        v->vce_addr = (v->vce_addr + 1) & 0x1FF;
        break;
    }
}

/* One displayed line (d: its number from the top of the display) as VCE
 * colour indexes. */
static void draw(PceVideo *v, int d, uint16_t *out, int w) {
    uint16_t bg[PCE_MAX_WIDTH] = {0}, spr[PCE_MAX_WIDTH] = {0};
    uint8_t front[PCE_MAX_WIDTH] = {0};
    uint8_t s0[PCE_MAX_WIDTH] = {0};  /* where sprite 0 has an opaque pixel */
    if (v->reg[CR] & 0x80) {
        static const int widths[4] = {32, 64, 128, 128};
        int mw = widths[v->reg[MWR] >> 4 & 3], mh = v->reg[MWR] & 0x40 ? 64 : 32;
        int y = v->latch_y & (mh * 8 - 1);
        for (int x = 0; x < w;) {  /* the rest of a tile's row at a time */
            int sx = (v->latch_x + x) & (mw * 8 - 1);
            uint16_t e = v->vram[((y >> 3) * mw + (sx >> 3)) & 0x7FFF];
            unsigned a = ((e & 0xFFF) * 16 + (y & 7)) & 0x7FFF;
            uint16_t p01 = v->vram[a], p23 = v->vram[(a + 8) & 0x7FFF];
            for (int k = sx & 7; k < 8 && x < w; k++, x++) {
                unsigned bit = 7 - (unsigned)k;
                unsigned c = (p01 >> bit & 1) | (p01 >> (bit + 8) & 1) << 1 | (p23 >> bit & 1) << 2 | (p23 >> (bit + 8) & 1) << 3;
                if (c) bg[x] = (uint16_t)((e >> 12) * 16 + c);
            }
        }
    }
    if (v->reg[CR] & 0x40) {
        static const int heights[4] = {16, 32, 64, 64};
        int count = 0;
        for (int i = 0; i < 64; i++) {
            const uint16_t *s = &v->sat[i * 4];
            uint16_t attr = s[3];
            int h = heights[attr >> 12 & 3], sw = attr & 0x100 ? 32 : 16;
            int row = d - ((s[0] & 0x3FF) - 64);
            if (row < 0 || row >= h) continue;
            if (++count > 16) {
                if (v->reg[CR] & 2) v->status |= ST_OR;
                break;
            }
            unsigned pattern = s[2] >> 1 & 0x3FF;
            if (sw == 32) pattern &= ~1u;
            if (h == 32) pattern &= ~2u;
            if (h == 64) pattern &= ~6u;
            if (attr & 0x8000) row = h - 1 - row;
            int sx = (s[1] & 0x3FF) - 32, cells = sw / 16;
            uint16_t colour = (uint16_t)(256 + (attr & 15) * 16);
            for (int cx = 0; cx < cells; cx++) {
                unsigned cell = attr & 0x800 ? (unsigned)(cells - 1 - cx) : (unsigned)cx;
                unsigned base = ((pattern + cell + (unsigned)(row >> 4) * 2) * 64 + (row & 15)) & 0x7FFF;
                uint16_t p0 = v->vram[base], p1 = v->vram[(base + 16) & 0x7FFF];
                uint16_t p2 = v->vram[(base + 32) & 0x7FFF], p3 = v->vram[(base + 48) & 0x7FFF];
                for (int px = 0; px < 16; px++) {
                    int x = sx + cx * 16 + px;
                    if (x < 0 || x >= w) continue;
                    unsigned bit = attr & 0x800 ? (unsigned)px : 15u - (unsigned)px;
                    unsigned c = (p0 >> bit & 1) | (p1 >> bit & 1) << 1 | (p2 >> bit & 1) << 2 | (p3 >> bit & 1) << 3;
                    if (!c) continue;
                    /* SATB entry 0 is drawn first. MAME 0.289's huc6270 and
                     * Mesen2's PceVdc set the collision flag (status bit 0)
                     * when another sprite's opaque pixel lands on sprite 0's,
                     * only with the collision IRQ enabled in CR bit 0. The
                     * sprites' priority bits don't matter here. */
                    if (i == 0) s0[x] = 1;
                    else if (s0[x] && (v->reg[CR] & 1)) v->status |= ST_CR;
                    if (spr[x]) continue;
                    spr[x] = (uint16_t)(colour + c), front[x] = attr & 0x80 ? 1 : 0;
                }
            }
        }
    }
    for (int x = 0; x < w; x++) out[x] = spr[x] && (front[x] || !bg[x]) ? spr[x] : bg[x];
}

void pce_video_line(PceVideo *v, int line) {
    if (line == 0) {  /* the frame's vertical layout */
        int vsw = v->reg[VPR] & 0x1F, vds = v->reg[VPR] >> 8, vdw = (v->reg[VDW] & 0x1FF) + 1;
        v->start = vsw + 1 + vds + 2;
        v->end = v->start + vdw;
    }
    /* The HuC6270 latches 64 one line before the display starts. */
    v->raster++;
    if (v->satb_countdown && !--v->satb_countdown) v->status |= ST_DS;
    if (line >= v->start && line < v->end) v->bg_y++;
    if (line + 2 == v->start) v->raster = 64;
    if (line + 1 == v->start) v->bg_y = v->reg[BYR];
}

/* Mednafen's HuC6270 copies the scroll at HDS_PART2: from the raster
 * interrupt (4 dots before HDW ends) through HDE and HSW to 1 dot into HDS
 * (HDS > 2: (HDS + 1) * 8 - 21). Measured from our RASTER_AT, so a game's
 * interrupt handler has the time it has on the console. */
unsigned pce_video_latch_at(const PceVideo *v) {
    unsigned hsw = v->reg[HSR] & 0x1F, hds = v->reg[HSR] >> 8 & 0x7F, hde = v->reg[HDR] >> 8 & 0x7F;
    unsigned dots = 4 + (hde + 1) * 8 + (hsw + 1) * 8 + (hds <= 2 ? 1 : (hds + 1) * 8 - 21);
    unsigned clocks = dots * (v->vce_ctrl & 2 ? 2u : v->vce_ctrl & 1 ? 3u : 4u);
    long at = (long)RASTER_AT + (long)clocks - PCE_LINE_CLOCKS;
    return at < 0 ? 0 : at > DISPLAY_AT ? DISPLAY_AT : (unsigned)at;
}

void pce_video_latch(PceVideo *v) {
    v->latch_x = v->reg[BXR];
    v->latch_y = v->bg_y;
}

static int line_width(const PceVideo *v, int line) {
    if (line < v->start || line >= v->end) return 0;
    int dots = ((v->reg[HDR] & 0x7F) + 1) * 8;
    return dots > PCE_MAX_WIDTH ? PCE_MAX_WIDTH : dots;
}

static void display_point(PceVideo *v, PceVideo *second, const uint8_t *vpc, int line) {
    int row = (line - PCE_FIRST_LINE + PCE_LINES) % PCE_LINES;
    if (row >= 0 && row < PCE_HEIGHT) {
        uint32_t *out = &v->frame[row * PCE_MAX_WIDTH];
        PceVideoRow *geometry = &v->row[row];
        geometry->border = v->rgb[256];
        geometry->clocks_per_dot = v->vce_ctrl & 2 ? 2 : v->vce_ctrl & 1 ? 3 : 4;
        geometry->dots = 0;
        geometry->hds = v->reg[HSR] >> 8 & 0x7F;
        int width = line_width(v, line), other_width = second ? line_width(second, line) : 0;
        if (width || other_width) {
            /* The first VDC supplies the output geometry when both are active. */
            v->width = width ? width : other_width;
            geometry->dots = (uint16_t)v->width;
            uint16_t idx[PCE_MAX_WIDTH] = {0};
            uint16_t other[PCE_MAX_WIDTH] = {0};
            if (width) draw(v, line - v->start, idx, width);
            if (other_width) draw(second, line - second->start, other, other_width);
            unsigned w1 = second ? vpc[2] | (unsigned)vpc[3] << 8 : 0;
            unsigned w2 = second ? vpc[4] | (unsigned)vpc[5] << 8 : 0;
            for (int x = 0; x < v->width; x++) {
                unsigned pixel = idx[x];
                if (second) {
                    unsigned region = ((unsigned)x + 64 >= w1) | (((unsigned)x + 64 >= w2) << 1);
                    unsigned control = vpc[region >> 1] >> ((region & 1) * 4);
                    unsigned a = control & 1 ? pixel : 0, b = control & 2 ? other[x] : 0;
                    unsigned mode = control >> 2 & 3;
                    int behind = !(a & 15) || (mode == 1 && a < 256 && b >= 256) ||
                                 (mode == 2 && a >= 256 && b < 256 && (b & 15));
                    pixel = behind ? b : a;
                }
                out[x] = v->rgb[pixel];
            }
        }
        for (int x = geometry->dots; x < PCE_MAX_WIDTH; x++) out[x] = geometry->border;
    }
}

static void display_irq(PceVideo *v, int line) {
    if (line != v->end && !(v->end >= PCE_LINES && line == PCE_LINES - 1)) return;
    if (v->reg[CR] & 8) v->status |= ST_VD;
    if (v->satb_pending || (v->reg[DCR] & 0x10)) {
        for (int i = 0; i < 256; i++) v->sat[i] = v->vram[(v->reg[DVSSR] + i) & 0x7FFF];
        v->satb_pending = 0;
        if (v->reg[DCR] & 1) v->satb_countdown = 4;
    }
}

void pce_video_display_point(PceVideo *v, int line) {
    display_point(v, NULL, NULL, line);
    display_irq(v, line);
}

void pce_video_mix_line(PceVideo *a, PceVideo *b, const uint8_t vpc[7], int line) {
    display_point(a, b, vpc, line);
    display_irq(a, line);
    display_irq(b, line);
}

int pce_video_capture_width(const PceVideo *v, int *clocked) {
    unsigned dots = 0, clocks = 0;
    *clocked = 0;
    for (int y = 0; y < PCE_HEIGHT; y++) {
        const PceVideoRow *row = &v->row[y];
        if (!row->dots) continue;
        if (dots && (row->dots != dots || row->clocks_per_dot != clocks)) {
            *clocked = 1;
            return PCE_VIDEO_CLOCKS;
        }
        dots = row->dots;
        clocks = row->clocks_per_dot;
    }
    return dots ? (int)dots : v->width;
}

void pce_video_copy(const PceVideo *v, uint32_t *rgb, int width, int clocked) {
    for (int y = 0; y < PCE_HEIGHT; y++) {
        const PceVideoRow *row = &v->row[y];
        const uint32_t *src = &v->frame[y * PCE_MAX_WIDTH];
        int dot = clocked ? row->clocks_per_dot : 1;
        /* Clocked: placed by HDS, as Mednafen (whose window opens 32 dots after hblank at
         * 5.37 MHz, 46 at 7.16); HBLANK_END puts HDS 2 at 5.37 MHz in the middle. */
        enum { HBLANK_END = (PCE_VIDEO_CLOCKS - 1024) / 2 - 4 * 8 * 4 };
        int left = clocked ? HBLANK_END + (row->hds + 2) * 8 * dot : (width - row->dots * dot) / 2;
        if (left + row->dots * dot > width) left = width - row->dots * dot;
        int right = left + row->dots * dot;
        int x = 0;
        for (; x < left; x++) rgb[x] = row->border;
        for (; x < right && x < width; x++) rgb[x] = src[(x - left) / dot];
        for (; x < width; x++) rgb[x] = row->border;
        rgb += width;
    }
}

void pce_video_raster_point(PceVideo *v) {
    if ((v->raster & 0x3FF) == (v->reg[RCR] & 0x3FF) && (v->reg[CR] & 4)) v->status |= ST_RR;
}
