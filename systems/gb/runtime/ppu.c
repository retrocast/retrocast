/* The PPU, DMG and CGB mode (Pan Docs "Rendering", "LCDC", "STAT", "Tile
 * Data", "Tile Maps", "OAM", "Palettes", "BG Map Attributes", "LCD Color
 * Palettes"): 456 dots a line, 154 lines; mode 2 (OAM scan) dots
 * 0-79, mode 3 (drawing) 172 dots and more for SCX, the window and
 * objects, then mode 0 (hblank); lines 144-153 mode 1 (vblank).
 * Mode 3 is drawn a dot at a time (stepped with the CPU's M-cycles), so a
 * register write in the middle of a line takes effect at its pixel.
 * OAM scan and pixel FIFOs after SameBoy's Core/display.c (MIT). */
#include <string.h>

#include "gb.h"

/* The game uses the Color's features (not a DMG game on a Color: compatibility mode) */
static int cgb_game(const Gb *g) { return g->cgb && !g->compat; }

int ppu_mode(const Gb *g) { return g->lcdc & 0x80 ? g->mode : 0; }
/* The mode a CPU read of STAT, or an access to VRAM, OAM or palette RAM,
 * finds: the one a dot before the end of the cycle (mooneye intr_2_*_timing);
 * interrupts use the real one. */
int ppu_vmode(const Gb *g) { return g->lcdc & 0x80 ? g->mode_seen : 0; }

static int ly_at_dot(const Gb *g, int dot) {
    return g->ly == 153 && g->dot >= dot ? 0 : g->ly;
}

int ppu_read_ly(const Gb *g) {
    /* The counter wraps early on the final VBlank line. */
    if (g->double_speed && g->dot == 455) return (g->ly + 1) % 154;
    return ly_at_dot(g, g->cgb ? 8 : 6);
}

static int ly_matches(const Gb *g) {
    /* The coincidence circuit reaches zero at dot 12, after FF44 does. */
    if (!g->cgb && g->ly == 153 && g->dot >= 8 && g->dot < 12) return 0;
    return ly_at_dot(g, 12) == g->lyc;
}

int ppu_coincidence(const Gb *g) {
    return g->lcdc & 0x80 ? g->ly_seen == g->ly && ly_matches(g) : g->coin_hold;
}

/* The STAT interrupt line is the OR of its enabled sources; it fires on a rising edge.
 * DMG: the mode 2 source also pulses as vblank begins, line 144's first cycle (mooneye vblank_stat_intr). */
static int stat_line(const Gb *g, uint8_t stat) {
    int mode = ppu_mode(g);
    /* SameBoy Core/display.c: the first line has no mode-0 STAT source. */
    if (mode == 0 && g->ly == 0 && g->dot < 82) mode = -1;
    return (g->lcdc & 0x80) && (((stat & 0x40) && ly_matches(g)) || ((stat & 0x20) && (mode == 2 || (!g->cgb && g->ly == 144 && g->dot < 4))) ||
                                ((stat & 0x10) && mode == 1) || ((stat & 0x08) && mode == 0));
}
void ppu_stat_update(Gb *g) {
    if (!(g->lcdc & 0x80)) return;  /* LCD off: the comparison clock stops, the line holds (mooneye stat_lyc_onoff) */
    uint8_t line = (uint8_t)stat_line(g, g->stat);
    if (line && !g->stat_line) g->ifl |= INT_STAT;
    g->stat_line = line;
}

/* DMG quirk: a write to STAT enables every source for a moment, so in
 * hblank, vblank or on LY = LYC it raises the interrupt (games rely on it,
 * Pan Docs "STAT"). Not on the CGB (a CGB game's STAT handler that writes
 * STAT would re-enter itself until the stack overran). */
void ppu_stat_write(Gb *g, uint8_t v) {
    if (!g->cgb && stat_line(g, 0x78) && !g->stat_line) g->ifl |= INT_STAT;
    g->stat = v & 0x78;
    ppu_stat_update(g);
}

/* WY comparison is latched for the frame. Writes schedule a fresh
 * comparison at the display clock phase, after SameBoy's Core/display.c (MIT). */
static void wy_check(Gb *g) {
    if ((g->lcdc & 0x20) && g->ly == g->wy) g->wy_hit = 1;
}

void ppu_wy_write(Gb *g, uint8_t v) {
    g->wy = v;
    g->wy_pending = !g->wy_hit && (g->lcdc & 0x80);
}

void ppu_lcdc_write(Gb *g, uint8_t v) {
    /* Restart the LCD clock phase after SameBoy's Core/memory.c (MIT). */
    if ((g->lcdc ^ v) & 0x80) g->double_speed_alignment = 0;
    if ((g->lcdc & 0x80) && !(v & 0x80)) {  /* LCD off: line 0, a blank screen; the LY=LYC flag stays as it is */
        g->coin_hold = (uint8_t)ppu_coincidence(g);
        g->ly = 0, g->dot = 0, g->mode = 0;
        for (int i = 0; i < 160 * 144; i++) g->frame[i] = g->cgb ? 0x7FFF : 0;  /* white */
        g->frame_count++;
    }
    /* turned on: line 0 has no mode 2, starts in mode 0 and 4 dots in (452 long), mode 3 two dots late (mooneye lcdon_timing) */
    if (!(g->lcdc & 0x80) && (v & 0x80)) g->ly = g->ly_seen = 0, g->dot = 4, g->mode = 0, g->wy_hit = 0, g->win_line = 0;
    /* LCDC.4 changed in mode 3: for 5 dots the tile data read finds the tile number instead (cgb-acid-hell) */
    if (g->mode == 3 && ((g->lcdc ^ v) & 0x10) && (v & 0x80)) g->m3.glitch = 5;
    g->lcdc = v;
    g->wy_pending = !g->wy_hit && (v & 0x80);
    if (g->wy_pending && g->cgb && !g->double_speed && !(g->dot & 3)) wy_check(g);
    ppu_stat_update(g);
}

/* CGB: colour ci of palette p, RGB555 */
static uint16_t cgb_colour(const uint8_t *pal, int p, int ci) {
    return (uint16_t)(pal[p * 8 + ci * 2] | (pal[p * 8 + ci * 2 + 1] & 0x7F) << 8);
}

/* The 2-bit colour of pixel x of the tile row at `row` (VRAM offset, bank 1 from $2000). */
static unsigned tile_row(const Gb *g, uint8_t tile, int y) {  /* BG/window: LCDC bit 4 picks the addressing */
    return g->lcdc & 0x10 ? tile * 16u + y * 2u : (unsigned)(0x1000 + (int8_t)tile * 16 + y * 2);
}

/* Mode 2 latches one OAM entry per two dots. Keep the first ten matches
 * in OAM order, then dequeue by X in mode 3. */
static void scan_object(Gb *g, int index, int obj_size) {
    /* shortcut: reads OAM directly during DMA, model the DMA byte or $FF when scan bus timing is covered. */
    const uint8_t *o = g->oam + index * 4;
    int row = g->ly - o[0] + 16;
    int h = obj_size ? 16 : 8;
    if (g->m3.nobj == 10 || row < 0 || row >= h) return;
    int at = g->m3.nobj++;
    while (at > 0 && o[1] < g->m3.objs[at - 1].x) {
        g->m3.objs[at] = g->m3.objs[at - 1];
        at--;
    }
    g->m3.objs[at].index = (uint8_t)index;
    g->m3.objs[at].x = o[1];
    g->m3.objs[at].y = o[0];
}

/* The next 8 background (or window) pixels, in three steps like the
 * hardware: the map entry (tile number, attributes), then the row's two
 * bytes; each reads the registers as they are at that dot. */
static void fetch_step(Gb *g) {
    if (g->m3.phase == 1) {
        unsigned map, tx, ty;
        if (g->m3.win) map = g->lcdc & 0x40 ? 0x1C00 : 0x1800, tx = g->m3.wcol++ & 31u, ty = (uint8_t)(g->win_line - 1);
        else map = g->lcdc & 0x08 ? 0x1C00 : 0x1800, tx = ((g->scx >> 3) + g->m3.col++) & 31u, ty = (g->scy + g->ly) & 255u;
        unsigned at = map + (ty / 8) * 32 + tx;
        g->m3.ntile = g->vram[at];
        /* CGB: bank 1 holds each map entry's attributes: palette, tile bank, flips, priority */
        g->m3.nattr = cgb_game(g) ? g->vram[0x2000 + at] : 0;
        g->m3.ny = (uint8_t)(g->m3.nattr & 0x40 ? 7 - (ty & 7) : ty & 7);
    } else {
        unsigned row = tile_row(g, g->m3.ntile, g->m3.ny) + (g->m3.nattr & 8 ? 0x2000u : 0);
        if (g->m3.phase == 3) g->m3.nlo = g->vram[row];
        else g->m3.nhi = g->m3.glitch ? g->m3.ntile : g->vram[row + 1], g->m3.glitch = 0;
    }
}

/* The background FIFO holds one row. The fetcher waits at push until
 * the LCD has consumed that row. */
static void fetch_dot(Gb *g) {
    switch (g->m3.phase) {
    case 0:
        if (!(g->lcdc & 0x20)) g->m3.win = 0;
        break;
    case 1: case 3: case 5: fetch_step(g); break;
    }
    if (g->m3.phase >= 5 && g->m3.pos == 8) {
        g->m3.lo = g->m3.nlo;
        g->m3.hi = g->m3.nhi;
        g->m3.attr = g->m3.nattr;
        g->m3.pos = g->m3.phase = 0;
    } else if (g->m3.phase < 6) {
        g->m3.phase++;
    }
}

static unsigned object_row(const Gb *g, int obj_size) {
    int h = obj_size ? 16 : 8;
    int y = (g->ly - g->m3.obj_y + 16) & (h - 1);
    uint8_t tile = g->m3.obj_tile;
    if (g->m3.obj_flags & 0x40) y ^= h - 1;
    if (h == 16) tile &= 0xFE;
    return tile * 16u + y * 2u + (cgb_game(g) && (g->m3.obj_flags & 8) ? 0x2000u : 0);
}

/* An object's row into the line's object pixels. Priority (Pan Docs "OAM"):
 * DMG: the lowest X wins, then the lowest OAM index (the fetch order);
 * CGB: the lowest OAM index. Only opaque pixels count. */
static void push_object(Gb *g, uint8_t hi) {
    int idx = g->m3.objs[g->m3.next - 1].index;
    int sx = g->m3.obj_x - 8;
    uint8_t flags = g->m3.obj_flags;
    for (int p = 0; p < 8; p++) {
        int x = sx + p;
        if (x < g->m3.x || x >= 160) continue;
        x &= 7;
        int bit = flags & 0x20 ? p : 7 - p;
        int ci = (g->m3.obj_lo >> bit & 1) | (hi >> bit & 1) << 1;
        if (ci && (!g->m3.ob_ci[x] || (cgb_game(g) && !g->opri && idx < g->m3.ob_ix[x])))
            g->m3.ob_ci[x] = (uint8_t)ci, g->m3.ob_fl[x] = flags, g->m3.ob_ix[x] = (uint8_t)idx;
    }
}

static void put_pixel(Gb *g) {
    int x = g->m3.x, ci = 0, attr = g->m3.attr;
    if (cgb_game(g) || (g->lcdc & 1)) {  /* DMG and compatibility mode: bit 0 off blanks background and window */
        int bit = attr & 0x20 ? g->m3.pos : 7 - g->m3.pos;
        ci = (g->m3.lo >> bit & 1) | (g->m3.hi >> bit & 1) << 1;
    }
    g->m3.pos++;
    uint16_t *out = g->fb + g->ly * 160 + x;
    const int shade = g->io[0x47] >> (ci * 2) & 3;
    if (!g->cgb) *out = (uint16_t)shade;
    else *out = g->compat ? cgb_colour(g->bg_pal, 0, shade) : cgb_colour(g->bg_pal, attr & 7, ci);
    /* an object's priority bit decides against background colours 1-3 (CGB:
     * so does the map's; LCDC bit 0 off: the objects are always in front) */
    int oc = g->m3.ob_ci[x & 7];
    if (!oc || !(g->lcdc & 2)) return;
    int fl = g->m3.ob_fl[x & 7];
    if (g->cgb) {
        if ((g->lcdc & 1) && ci && ((fl & 0x80) || (attr & 0x80))) return;
        *out = g->compat ? cgb_colour(g->obj_pal, fl >> 4 & 1, g->io[fl & 0x10 ? 0x49 : 0x48] >> (oc * 2) & 3)
                         : cgb_colour(g->obj_pal, fl & 7, oc);
    } else {
        if ((fl & 0x80) && ci) return;  /* behind background colours 1-3 */
        *out = (uint8_t)(g->io[fl & 0x10 ? 0x49 : 0x48] >> (oc * 2) & 3);
    }
}

static void mode3_start(Gb *g) {
    wy_check(g);
    if (g->mode != 2) g->m3.nobj = 0;  /* LCD startup skips OAM scan */
    g->m3.next = 0;
    g->m3.x = -16;
    g->m3.win = g->m3.col = g->m3.wcol = 0;
    g->m3.phase = g->m3.pos = 0;
    g->m3.lo = g->m3.hi = g->m3.attr = 0;
    g->wy_just_checked = 0;
    g->m3.startup = 4;  /* four idle dots, then eight dummy pixels plus fine SCX */
    g->m3.stall = 0;
    memset(g->m3.ob_ci, 0, sizeof g->m3.ob_ci);
}

static void object_dot(Gb *g, int obj_size) {
    switch (g->m3.stall) {
    case 5: {
        const uint8_t *o = g->oam + g->m3.objs[g->m3.next - 1].index * 4;
        fetch_dot(g);
        g->m3.obj_tile = o[2];
        g->m3.obj_flags = o[3];
        break;
    }
    case 3: g->m3.obj_lo = g->vram[object_row(g, obj_size)]; break;
    case 1: push_object(g, g->vram[object_row(g, obj_size) + 1]); break;
    }
    g->m3.stall--;
}

static void mode3_dot(Gb *g, int obj_size) {
    if (g->m3.glitch) g->m3.glitch--;
    if (g->m3.startup) {
        g->m3.startup--;
        return;
    }
    if (g->m3.stall) {
        object_dot(g, obj_size);
        return;
    }
    int x = g->m3.x;
    /* The WX comparator acts on the FIFO's logical X, including pre-roll,
     * after SameBoy's Core/display.c (MIT). */
    int wx_match = g->wx == 0 ? (x == -7 || (x < -8 && (x != -16 || (g->scx & 7))))
                              : (g->wx <= 166 && x == g->wx - 7);
    int wy_just_checked = g->wy_just_checked;
    g->wy_just_checked = 0;
    if (!wy_just_checked && !g->m3.win && g->wy_hit && (g->lcdc & 0x20) &&
        (cgb_game(g) || (g->lcdc & 1)) && wx_match) {
        g->m3.win = 1;
        g->win_line++;
        g->m3.wcol = 0;
        g->m3.phase = 0;
        g->m3.pos = 8;
    }
    int match = x < -8 ? 0 : x + 8;
    while (g->m3.next < g->m3.nobj) {
        int ox = g->m3.objs[g->m3.next].x;
        if (ox > match) break;
        if (ox == match && ((g->lcdc & 2) || g->cgb)) {
            /* shortcut: DMG WX=166 keeps the final-pixel object ready across
             * the window reload, replace when the right-edge window is modeled. */
            int right_edge = !g->cgb && g->m3.win && g->wx == 166;
            if (g->m3.pos == 8 || (!right_edge && g->m3.phase < 5)) {
                fetch_dot(g);
                return;
            }
            fetch_dot(g);
            g->m3.obj_x = (uint8_t)ox;
            g->m3.obj_y = g->m3.objs[g->m3.next++].y;
            g->m3.stall = 5;
            return;
        }
        g->m3.next++;
    }
    if (g->m3.pos < 8) {
        if (x < -8 && (x & 7) == (g->scx & 7)) x = -8;
        if (x < 0) g->m3.pos++;
        else put_pixel(g);
        g->m3.ob_ci[x & 7] = 0;
        g->m3.x = x + 1;
    }
    fetch_dot(g);
    if (g->m3.x == 160) {
        g->mode = 0, g->hdma_due = g->hdma_on;
    }
}

void ppu_tick(Gb *g, int step, int last_dot_obj_size, int ppu_scx) {
    if (!(g->lcdc & 0x80)) {
        g->mode_seen = 0;
        return;
    }
    int next = g->dot + step;
    if (!g->wy_pending && g->mode != 3 && g->mode != 2 && next < 456 && !(g->mode == 0 && g->ly == 0 && g->dot < 82 && next >= 82)) {
        g->mode_seen = g->mode, g->ly_seen = g->ly, g->dot = next;  /* nothing happens inside this cycle */
        ppu_stat_update(g);
        return;
    }
    uint8_t saved_scx = g->scx;
    g->scx = (uint8_t)ppu_scx;
    for (int n = step; n--;) {
        if (!n) g->mode_seen = g->mode, g->ly_seen = g->ly;  /* a read finds the mode and LY a dot before the cycle's end */
        g->dot++;
        int obj_size = n ? g->lcdc & 4 : last_dot_obj_size;
        if (g->wy_pending && g->double_speed && (g->dot & 3) == 1) {
            g->wy_pending = 0;
            wy_check(g);
        }
        if (g->mode == 3) mode3_dot(g, obj_size);
        /* CGB samples at the start of each pair, DMG at its end. */
        if (g->mode == 2 && (g->dot & 1) == !!g->cgb)
            scan_object(g, (g->dot - 1) / 2, obj_size);
        if (g->dot == 456) {
            g->dot = 0;
            if (++g->ly == 154) g->ly = 0, g->wy_hit = 0, g->win_line = 0;
            if (g->ly == 144) {
                g->mode = 1;
                g->ifl |= INT_VBLANK;
                /* The CGB also samples the mode-2 source at VBlank entry,
                 * after SameBoy's Core/display.c (MIT). */
                if (g->cgb && !g->stat_line && (g->stat & 0x20)) g->ifl |= INT_STAT;
                memcpy(g->frame, g->fb, sizeof g->frame);
                g->frame_count++;
            } else if (g->ly < 144) {
                g->mode = 2;
                g->m3.nobj = 0;
                if (g->cgb && !g->double_speed) wy_check(g);
            }
        } else if ((g->mode == 2 && g->dot == 80) || (g->mode == 0 && g->ly == 0 && g->dot == 82)) {
            mode3_start(g);
            g->mode = 3;
        }
        if (g->mode == 2 && g->dot == 1 && (!g->cgb || g->double_speed)) wy_check(g);
        int wy_phase = g->double_speed ? 1 : g->cgb ? 0 : 3;
        if (g->wy_pending && (g->dot & 3) == wy_phase) {
            g->wy_pending = 0;
            wy_check(g);
            g->wy_just_checked = g->mode == 3 && g->cgb && !g->double_speed;
        }
    }
    g->scx = saved_scx;
    ppu_stat_update(g);
}
