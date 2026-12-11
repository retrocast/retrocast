#include "ppu.h"

#include <string.h>

#define RENDERING(p) ((p)->mask & 0x18)

static void spread_table(void);

void ppu_reset(Ppu *p, Cart *cart) {
    memset(p, 0, sizeof *p);
    p->cart = cart;
    spread_table();
    /* PAL and Dendy (nesdev "Cycle reference chart"): 312 lines (341 x 312
     * dots, so no odd-frame skip), 70 or 20 vblank lines after NMI (Dendy:
     * 51 post-render lines first). shortcut: the 2C07 refreshes OAM from
     * 24 lines after NMI, so later $2004 writes fail there; not modelled
     * (writes always land), add it if a PAL game's sprites need it */
    int ntsc = !cart || cart->region == REGION_NTSC;
    p->vbl_line = cart && cart->region == REGION_DENDY ? 291 : 241;
    p->pre_line = ntsc ? 261 : 311;
    p->scanline = p->pre_line;  /* start on the pre-render line */
}

/* $2001 bits 5-7 as stored in the frame buffer, in NTSC order (red, green,
 * blue): PAL and Dendy swap red and green ("Cycle reference chart") */
static inline uint16_t emphasis(const Ppu *p) {
    unsigned e = p->mask & 0xE0;
    if (p->pre_line != 261) e = (e & 0x80) | (e & 0x40) >> 1 | (e & 0x20) << 1;
    return (uint16_t)(e << 1);
}

/* ---- PPU address space ---- */
static uint8_t pal_index(uint16_t a) {
    uint8_t i = a & 0x1F;
    return ((i & 0x13) == 0x10) ? (uint8_t)(i & ~0x10) : i;  /* $3F10/14/18/1C mirror $3F00/04/08/0C */
}

/* Every PPU bus access drives A12 (MMC3 counts its rises, cart.c) and A13 (mapper 96). */
static inline void bus_address(Ppu *p, uint16_t a) {
    if (cart_is_mmc3(p->cart) || p->cart->mapper == 96) cart_ppu_address(p->cart, a, p->dots);
}

static uint8_t mem_read(Ppu *p, uint16_t a) {
    a &= 0x3FFF;
    if (p->ale_hold) { a = (uint16_t)((a & 0x3F00) | (p->ale_hold & 0xFF)); p->ale_hold = 0; }
    p->addr_lo = (uint8_t)a;
    bus_address(p, a);
    if (a < 0x2000) {
        uint8_t v = cart_chr_read(p->cart, a);
        if (p->cart->mapper == 9 || p->cart->mapper == 10) cart_chr_latch(p->cart, a);  /* MMC2/MMC4 */
        return p->bus_data = v;
    }
    if (a < 0x3F00) return p->bus_data = cart_custom_nt(p->cart) ? cart_nt_read(p->cart, p->nt, a) : p->nt[cart_nt_index(p->cart, a)];
    return p->pal[pal_index(a)];
}

static void mem_write(Ppu *p, uint16_t a, uint8_t v) {
    a &= 0x3FFF;
    bus_address(p, a);
    if (a < 0x2000) cart_chr_write(p->cart, a, v);
    else if (a < 0x3F00) {
        if (cart_custom_nt(p->cart)) cart_nt_write(p->cart, p->nt, a, v);
        else p->nt[cart_nt_index(p->cart, a)] = v;
    }
    else p->pal[pal_index(a)] = v & 0x3F;
}

/* ---- loopy scroll increments (nesdev "PPU scrolling") ---- */
static void inc_x(Ppu *p) {
    if ((p->v & 0x001F) == 31) { p->v &= ~0x001F; p->v ^= 0x0400; }
    else p->v++;
}

static void inc_y(Ppu *p) {
    if ((p->v & 0x7000) != 0x7000) { p->v += 0x1000; return; }
    p->v &= ~0x7000;
    int y = (p->v & 0x03E0) >> 5;
    if (y == 29) { y = 0; p->v ^= 0x0800; }
    else if (y == 31) y = 0;
    else y++;
    p->v = (uint16_t)((p->v & ~0x03E0) | (y << 5));
}

static void copy_x(Ppu *p) { p->v = (p->v & ~0x041F) | (p->t & 0x041F); }
static void copy_y(Ppu *p) { p->v = (p->v & ~0x7BE0) | (p->t & 0x7BE0); }

/* ---- background ---- */
static void load_shifters(Ppu *p) {
    p->bg_lo = (p->bg_lo & 0xFF00) | p->pt_lo;
    p->bg_hi = (p->bg_hi & 0xFF00) | p->pt_hi;
    p->at_lo = (p->at_lo & 0xFF00) | ((p->at_bits & 1) ? 0xFF : 0x00);
    p->at_hi = (p->at_hi & 0xFF00) | ((p->at_bits & 2) ? 0xFF : 0x00);
}

/* Background pattern bytes: MMC5 banks them apart from sprites (cart.c). */
static inline uint8_t bg_pattern(Ppu *p, uint16_t a) {
    uint8_t b;
    if (p->cart->mapper == 547) { mem_read(p, a); return cart_vrc5_bg_read(p->cart, a); }  /* the bus sees a; QTRAM picks the data */
    if (p->cart->mapper != 5) return mem_read(p, a);
    return cart_mmc5_split(p->cart, p->dot, 4, a, &b) ? b : cart_mmc5_bg_read(p->cart, a, p->v);
}

static inline void fetch_step_at(Ppu *p, int phase) {
    uint16_t bg_table = (p->ctrl & 0x10) ? 0x1000 : 0;
    uint16_t fine_y = (p->v >> 12) & 7;
    switch (phase) {
    case 0:
        load_shifters(p);
        if (p->cart->mapper == 5 && cart_mmc5_split(p->cart, p->dot, 0, 0, &p->nt_byte)) break;
        p->nt_byte = mem_read(p, 0x2000 | (p->v & 0x0FFF));
        break;
    case 2: {
        if (p->cart->mapper == 5 && cart_mmc5_split(p->cart, p->dot, 2, 0, &p->at_bits)) break;
        uint8_t at = mem_read(p, 0x23C0 | (p->v & 0x0C00) | ((p->v >> 4) & 0x38) | ((p->v >> 2) & 0x07));
        if (p->v & 0x40) at >>= 4;  /* coarse Y bit 1 */
        if (p->v & 0x02) at >>= 2;  /* coarse X bit 1 */
        p->at_bits = at & 3;
        if (p->cart->mapper == 5) p->at_bits = (uint8_t)cart_mmc5_attr(p->cart, p->v, p->at_bits);
        break;
    }
    case 4: p->pt_lo = bg_pattern(p, (uint16_t)(bg_table + p->nt_byte * 16 + fine_y)); break;
    case 6: p->pt_hi = bg_pattern(p, (uint16_t)(bg_table + p->nt_byte * 16 + fine_y + 8)); break;
    case 7: inc_x(p); break;
    }
}

static void fetch_step(Ppu *p) { fetch_step_at(p, (p->dot - 1) & 7); }

/* ---- sprites (nesdev "PPU sprite evaluation") ----
 * Dots 1-64 clear secondary OAM; dots 65-256 copy up to 8 in-range sprites,
 * one OAM read on odd dots and one secondary-OAM write on even dots. With 8
 * found, the overflow search increments both n and m (the hardware bug), so
 * it can miss or falsely detect overflow. Dots 257-320 fetch the patterns,
 * 8 dots per slot (garbage nametable/attribute reads, then pattern low/high;
 * empty slots fetch tile $FF), as the MMC3 IRQ counter sees on A12. */
static uint8_t reverse8(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

static int y_in_range(Ppu *p, uint8_t y) {
    int row = p->scanline - y;
    return row >= 0 && row < ((p->ctrl & 0x20) ? 16 : 8);
}

/* Sprite evaluation, one dot of a visible line (MesenCE NesPpu::ProcessSpriteEvaluation).
 * It walks primary OAM through OAMADDR itself, so a nonzero or misaligned
 * OAMADDR changes which sprite counts as sprite 0 and how entries line up
 * (AccuracyCoin "Misaligned OAM", "Arbitrary Sprite Zero"). ev_found is the
 * secondary OAM address, ev_buf the byte read (what $2004 returns), ev_copying
 * "sprite in range", ev_n the overflow realign counter, ev_done "all of OAM seen". */
static void evaluation_dot(Ppu *p, int dot) {
    /* cleared at dots 63, 255 and 339 with rendering on */
    if (dot == 63 || dot == 255) p->oam2_full = 0;
    if (dot < 65) {  /* clear secondary OAM */
        p->ev_buf = 0xFF;
        p->sec_oam[p->ev_found & 31] = 0xFF;
        p->ev_found += !(dot & 1);
        return;
    }
    if (dot & 1) {  /* read cycle */
        if (dot == 65) {
            p->sp_zero_next = 0;
            p->ev_copying = p->ev_found = p->ev_n = p->ev_done = 0;
        }
        p->ev_buf = p->oam[p->oamaddr];
        if ((p->oamaddr & 3) == 2) p->ev_buf &= 0xE3;  /* attribute bits 2-4 don't exist */
        if (p->ev_found >= 32 && !p->ev_done && !p->ev_copying && y_in_range(p, p->ev_buf))
            p->status |= 0x20;  /* overflow shows from the read of the 9th Y (AccuracyCoin "$2002 flag timing") */
        return;
    }
    int h = p->oamaddr >> 2, l = p->oamaddr & 3;
    if (p->ev_done) {  /* writes to secondary OAM turn into reads */
        h = (h + 1) & 63;
        p->ev_buf = p->sec_oam[p->ev_found & 31];
    } else {
        if (!p->ev_copying && y_in_range(p, p->ev_buf)) p->ev_copying = 1;
        if (p->ev_found < 32) {
            p->sec_oam[p->ev_found] = p->ev_buf;
            if (p->ev_copying) {
                if (dot == 66) p->sp_zero_next = 1;  /* the first Y read, whatever OAMADDR was */
                l++;
                if (++p->ev_found == 32) p->oam2_full = 1;
                if (l >= 4) {
                    h = (h + 1) & 63;
                    l = 0;
                    if (!h) p->ev_done = 1;
                }
                if (!(p->ev_found & 3)) {  /* 4 bytes copied */
                    p->ev_copying = 0;
                    if (l && !y_in_range(p, p->ev_buf)) l = 0;  /* realigns unless the last byte is "in range" */
                }
            } else {
                h = (h + 1) & 63;
                l = 0;
                if (!h) p->ev_done = 1;
            }
        } else {  /* 8 found: the overflow search, with its diagonal bug */
            p->ev_buf = p->sec_oam[p->ev_found & 31];
            if (p->ev_copying) {
                p->status |= 0x20;
                if (++l == 4) { h = (h + 1) & 63; l = 0; }
                if (p->ev_n == 0) p->ev_n = 3;
                else if (--p->ev_n == 0) { p->ev_done = 1; l = 0; }
            } else {
                h = (h + 1) & 63;
                l = (l + 1) & 3;
                if (!h) p->ev_done = 1;
            }
        }
    }
    p->oamaddr = (uint8_t)(l | h << 2);
}

int ppu_all_sprites;

/* pattern address of a sprite's row (8x8: $2000 bit 3 picks the table; 8x16: tile bit 0) */
static uint16_t sprite_addr(const Ppu *p, uint8_t tile, int row, int h) {
    if (h == 16) return (uint16_t)(((tile & 1) ? 0x1000 : 0) + (tile & 0xFE) * 16 + (row >= 8 ? 16 : 0) + (row & 7));
    return (uint16_t)(((p->ctrl & 0x08) ? 0x1000 : 0) + tile * 16 + row);
}

static void sprite_to_line(Ppu *p, uint8_t x0, uint8_t lo, uint8_t hi, uint8_t attr, int zero) {
    for (int off = 0; off < 8 && x0 + off < 256; off++) {
        uint8_t px = (uint8_t)(((lo >> (7 - off)) & 1) | (((hi >> (7 - off)) & 1) << 1));
        if (px && !p->sp_line[x0 + off]) p->sp_line[x0 + off] = (uint8_t)(px | ((attr & 3) + 4) << 2 | (attr & 0x20) | (zero ? 0x40 : 0));
    }
}

/* ppu_all_sprites: the in-range sprites after the first 8, behind them (OAM
 * order), read without bus side effects: evaluation, overflow and the
 * mapper's view of the fetches stay as on hardware */
static void extra_sprites(Ppu *p, int h) {
    int idx[64], m = 0, seen = 0;
    for (int k = 0; k < 64; k++)
        if (y_in_range(p, p->oam[k * 4]) && ++seen > 8) idx[m++] = k;
    for (int j = 0; j < m; j++) {
        const uint8_t *o = &p->oam[idx[j] * 4];
        int row = p->scanline - o[0];
        if (o[2] & 0x80) row = h - 1 - row;
        uint16_t a = sprite_addr(p, o[1], row, h);
        uint8_t lo = cart_chr_read(p->cart, a), hi = cart_chr_read(p->cart, (uint16_t)(a + 8));
        if (o[2] & 0x40) lo = reverse8(lo), hi = reverse8(hi);
        sprite_to_line(p, o[3], lo, hi, o[2], 0);
    }
}

static void sprite_fetch_dot(Ppu *p) {
    p->oamaddr = 0;  /* held at 0 through the sprite fetches (nesdev "PPU registers", OAMADDR) */
    /* secondary OAM address: 0 at 257, then up on the first 4 dots of each 8 (MesenCE) */
    p->ev_found = p->dot == 257 ? 0 : (uint8_t)(p->ev_found + (!((p->dot - 1) & 4) && !p->oam2_full));
    p->sp_zero_on_line = p->sp_zero_next;  /* kept from the last evaluation, even across F-blank (MesenCE) */
    int i = (p->dot - 257) >> 3, phase = (p->dot - 257) & 7;
    if (phase == 0 || phase == 2) {  /* garbage nametable / attribute fetch */
        mem_read(p, 0x2000 | (p->v & 0x0FFF));
        return;
    }
    if (phase != 4 && phase != 6) return;
    int h = (p->ctrl & 0x20) ? 16 : 8;
    /* every slot is loaded; the in-range check uses the line's low 8 bits,
     * so the pre-render line acts as line 5 (261) and its sprites show on
     * line 0 (AccuracyCoin "Sprites On Scanline 0"; MesenCE LoadSprite) */
    uint8_t frozen[4] = {p->sec_oam[0], p->sec_oam[0], p->sec_oam[0], p->sec_oam[0]};
    const uint8_t *s = p->oam2_full ? frozen : &p->sec_oam[i * 4];  /* the address stuck at 0 */
    uint8_t y = s[0], tile = s[1], attr = s[2];
    int row = (uint8_t)p->scanline - y;
    int in_range = row >= 0 && row < h;
    if (attr & 0x80) row ^= h - 1;
    uint16_t addr = sprite_addr(p, tile, row & (h - 1), h);
    if (phase == 4) {
        p->sp_fetch_lo = mem_read(p, addr);
        return;
    }
    uint8_t lo = p->sp_fetch_lo, hi = mem_read(p, addr + 8);
    if (!in_range) lo = hi = 0;
    else if (attr & 0x40) { lo = reverse8(lo); hi = reverse8(hi); }
    p->sp_x[i] = s[3];
    p->sp_attr[i] = attr;
    p->sp_lo[i] = lo;
    p->sp_hi[i] = hi;
    /* slots are drawn as they load (lower slot wins), so a line whose
     * fetches stop early (rendering turned off) keeps the ones loaded */
    if (i == 0) { p->sp_in = 0; p->sp_first = 256; memset(p->sp_line, 0, sizeof p->sp_line); }
    p->sp_in |= (uint8_t)(in_range << i);
    if (in_range && s[3] < p->sp_first) p->sp_first = s[3];
    int n = 0;
    for (int k = 0; k < 8; k++) n += (p->sp_in >> k) & 1;
    p->sp_count = n;
    sprite_to_line(p, s[3], lo, hi, attr, i == 0);
    if (i == 7 && ppu_all_sprites && n == 8) extra_sprites(p, h);
}

/* rendering off at dot 339: the sprite X counters never load, every sprite
 * starts at once (AccuracyCoin "Stale BG Shift Registers" 4) */
static void sprites_at_x0(Ppu *p) {
    memset(p->sp_line, 0, sizeof p->sp_line);
    p->sp_first = 0;
    for (int k = 0; k < 8; k++) sprite_to_line(p, 0, p->sp_lo[k], p->sp_hi[k], p->sp_attr[k], k == 0);
}

static void render_pixel(Ppu *p) {
    int x = p->dot - 1;
    uint8_t bg = 0, bg_pal = 0, sp = 0, sp_pal = 0, sp_behind = 0, sp_is_zero = 0;

    if ((p->mask & 0x08) && (x >= 8 || (p->mask & 0x02))) {
        uint16_t bit = 0x8000 >> p->fine_x;
        bg = (uint8_t)(((p->bg_lo & bit) ? 1 : 0) | ((p->bg_hi & bit) ? 2 : 0));
        bg_pal = (uint8_t)(((p->at_lo & bit) ? 1 : 0) | ((p->at_hi & bit) ? 2 : 0));
    }
    if (p->sp_count && (p->mask & 0x10) && (x >= 8 || (p->mask & 0x04))) {
        uint8_t s = x >= p->sp_lag ? p->sp_line[x - p->sp_lag] : 0;
        sp = s & 3;
        sp_pal = (s >> 2) & 7;
        sp_behind = s & 0x20;
        sp_is_zero = (s & 0x40) && p->sp_zero_on_line;
    }
    if (sp_is_zero && bg && x != 255) p->status |= 0x40;  /* sprite 0 hit */

    uint8_t idx;
    if (!bg && !sp) idx = 0;
    else if (!bg) idx = (uint8_t)(sp_pal * 4 + sp);
    else if (!sp || sp_behind) idx = (uint8_t)(bg_pal * 4 + bg);
    else idx = (uint8_t)(sp_pal * 4 + sp);

    uint8_t color;
    if (!RENDERING(p) && (p->v & 0x3F00) == 0x3F00) color = p->pal[pal_index(p->v)];  /* palette hack */
    else color = p->pal[idx ? idx : 0];
    if (p->mask & 0x01) color &= 0x30;  /* greyscale */
    p->fb[p->scanline * 256 + x] = (uint16_t)(color | emphasis(p));
}

/* OAM row corruption (nesdev "Errata"; AccuracyCoin "OAM corruption", after
 * R2NESV2's notes): rendering turned off while secondary OAM is being cleared
 * leaves that row address; when the PPU next uses OAM with rendering on, the
 * row at OAMADDR is copied over it. NTSC only. */
static void oam_corruption(Ppu *p) {
    int line = p->scanline, rendered = line < 240 || line == p->pre_line;
    if (p->pre_line != 261) return;
    if ((p->corrupt_row & 0x80) && RENDERING(p) && !p->mask_delay && rendered) {
        int src = p->oamaddr >> 3, dst = p->corrupt_row & 31;
        if (src != dst) {
            memmove(&p->oam[dst * 8], &p->oam[src * 8], 8);
            p->sec_oam[dst] = p->sec_oam[src];
        }
        p->corrupt_row = 0;
    }
}

void ppu_step(Ppu *p) {
    int line = p->scanline, dot = p->dot;
    p->dots++;
    int visible = line < 240, pre = line == p->pre_line;
    /* the $2007 read lands on a fetch's address cycle: the latch keeps the
     * last data byte, so the fetch (and the buffer) read from that low byte */
    if (p->buf_fill == 1 && (visible || pre) && RENDERING(p) && (dot & 1)) p->ale_hold = 0x100 | p->bus_data;
    if (dot == 0 && line <= 240 && p->cart->mapper == 5) cart_mmc5_scanline(p->cart, line, RENDERING(p) != 0);

    if ((visible || pre) && RENDERING(p)) {
        if (dot == 321 && !p->oam2_full && ++p->ev_found == 32) p->oam2_full = 1;  /* the last increment (AccuracyCoin "Misaligned OAM2 address") */
        if ((dot >= 2 && dot <= 257) || (dot >= 322 && dot <= 337)) {
            /* the background shifters run with only sprites on, too (AccuracyCoin "Rendering Flag Behavior") */
            p->bg_lo <<= 1; p->bg_hi = (uint16_t)(p->bg_hi << 1 | 1);  /* fills with 1s (MesenCE; AccuracyCoin "Stale BG Shift Registers") */ p->at_lo <<= 1; p->at_hi <<= 1;
        }
        if ((dot >= 1 && dot <= 256) || (dot >= 321 && dot <= 336)) fetch_step(p);
        if (dot == 256) inc_y(p);
        if (visible && dot >= 1 && dot <= 256) evaluation_dot(p, dot);
        if (dot >= 257 && dot <= 320) sprite_fetch_dot(p);  /* dot 257's nametable fetch still sees the old v (AccuracyCoin "$2007 stress test") */
        if (dot == 257) { load_shifters(p); copy_x(p); }
        if (pre && dot >= 280 && dot <= 304) copy_y(p);
        if (dot == 337 || dot == 339) mem_read(p, 0x2000 | (p->v & 0x0FFF));  /* unused NT fetches */
        if (dot == 339 || (pre && (dot == 63 || dot == 255))) p->oam2_full = 0;
    }
    if (visible && dot >= 1 && dot <= 256) {
        render_pixel(p);
        /* the X counters count in F-blank too; a sprite already started stops
         * shifting (AccuracyCoin "Stale Sprite Shift Registers", "BG Serial In").
         * shortcut: one lag for the line from the leftmost sprite on; per-sprite if a game needs it */
        if (!RENDERING(p) && dot - 1 >= p->sp_first) p->sp_lag++;
    }
    if (dot == 339 && (visible || pre) && !RENDERING(p) && p->sp_count) sprites_at_x0(p);
    if (dot == 340) {  /* sprites fetched on this line are drawn on the next */
        p->sp_lag = 0;
        if (!(visible || pre)) p->sp_count = 0;
    }

    if (line == p->vbl_line && dot == 1) {
        if (!p->vbl_suppress) p->status |= 0x80;
        p->vbl_suppress = 0;
        p->frame_done = 1;
    }
    if (pre && dot == 1) p->status &= 0x1F;  /* clear vblank, sprite 0 hit, overflow */
    if (p->mask_delay && !--p->mask_delay) p->mask = (uint8_t)((p->mask & ~0x18) | p->mask_next);
    if (p->v_delay && !--p->v_delay) {
        /* v changes between a nametable fetch's address and read cycles: the
         * read takes v's new high byte and the latched low byte (AccuracyCoin "Hybrid Addresses") */
        int hybrid = (visible || pre) && RENDERING(p) && ((dot >= 1 && dot <= 256) || (dot >= 321 && dot <= 336)) && !((dot - 1) & 7);
        p->v = p->t;
        if (hybrid) p->nt_byte = mem_read(p, (uint16_t)(0x2000 | (p->v & 0x0F00) | p->addr_lo));
        bus_address(p, p->v & 0x3FFF);
    }
    if (p->buf_fill && !--p->buf_fill) {
        if (RENDERING(p) && (visible || pre)) {
            p->read_buf = p->bus_data;
            inc_x(p);  /* while rendering: coarse X and Y both step, v += $1001 (AccuracyCoin "$2007 read w/ rendering") */
            inc_y(p);
        } else {  /* rendering turned off meanwhile: an ordinary read */
            p->read_buf = mem_read(p, (p->v & 0x3FFF) < 0x3F00 ? p->v : p->v - 0x1000);
            p->v = (p->v + ((p->ctrl & 0x04) ? 32 : 1)) & 0x7FFF;
        }
    }
    p->nmi_out = (p->status & 0x80) && (p->ctrl & 0x80);

    /* advance; odd frames skip the last dot of the pre-render line when rendering */
    /* the skip uses the rendering-enable state as of the previous dot (blargg 10-even_odd_timing) */
    /* it reads $2001 itself: an enable still on its way to the pipeline counts once written a dot ago */
    int was_on = (p->mask_delay && p->mask_delay < 3) ? p->mask_next != 0 : p->rendering_prev;
    if (pre && dot == 339 && p->odd_frame && was_on && p->pre_line == 261) p->dot = 340;
    p->rendering_prev = RENDERING(p) != 0;
    if (++p->dot > 340) {
        p->dot = 0;
        if (++p->scanline > p->pre_line) {
            p->scanline = 0;
            p->odd_frame ^= 1;
            p->frame++;
        }
    }
}

/* Dots 1-256 of a visible line with rendering on: what ppu_step does there,
 * without its checks for other lines and dots. Nothing the checks guard can
 * change inside one ppu_run call (no CPU access in between): mask, ctrl and
 * the vblank flag stay as they are. */
/* SPREAD[b]: byte j = bit 7 - j of b (pixel j of a tile row in byte j) */
static uint64_t SPREAD[256];

static void spread_table(void) {
    if (SPREAD[1]) return;  /* built */
    for (int b = 0; b < 256; b++)
        for (int j = 0; j < 8; j++) SPREAD[b] |= (uint64_t)((b >> (7 - j)) & 1) << (8 * j);
}

static void visible_dots(Ppu *p, int n) {
    /* render_pixel with the mask decoded once; pixels go to a local line
     * first (stores into p->fb could alias every PPU field) */
    const uint8_t mask = p->mask;
    const int bg_on = mask & 0x08, bg_left = mask & 0x02;
    const int sp_on = (mask & 0x10) && p->sp_count, sp_left = mask & 0x04;
    const uint8_t grey = (mask & 0x01) ? 0x30 : 0x3F;
    const uint16_t emph = emphasis(p);
    const int first = p->dot - 1;
    uint16_t line[256];
    /* tile path: the palette with greyscale and emphasis applied; sprite 0
     * hits collected here (a store to p->status would make the compiler
     * reload every PPU field each pixel) */
    static const uint8_t no_sprites[8];
    uint16_t pal[32];
    for (int i = 0; i < 32; i++) pal[i] = (uint16_t)((p->pal[i] & grey) | emph);
    const int fine_x = p->fine_x;
    int hit = 0;
    /* no mapper watches or changes the PPU's background fetches */
    const Cart *cart = p->cart;
    const int plain = !cart_is_mmc3(cart) && cart->mapper != 5 && cart->mapper != 9 && cart->mapper != 10 && cart->mapper != 96 &&
                      !cart_custom_nt(cart);
    /* sprite evaluation touches nothing the fetches and pixels use: run it
     * for the whole span first */
    for (int dot = p->dot, end = p->dot + n; dot < end; dot++) evaluation_dot(p, dot);
    for (; n > 0; n--) {
        int dot = p->dot, x = dot - 1;
        if (n >= 8 && !(x & 7)) {
            /* a whole tile: the fetches at their dots (p->dots as the
             * mapper sees them), then 8 pixels from the shifters as loaded */
            uint64_t dots = p->dots;
            if (dot >= 2) { p->bg_lo <<= 1; p->bg_hi = (uint16_t)(p->bg_hi << 1 | 1); p->at_lo <<= 1; p->at_hi <<= 1; }
            if (plain) {  /* what fetch_step does, without the mapper hooks */
                Cart *c = p->cart;
                load_shifters(p);
                p->nt_byte = p->nt[cart_nt_index(c, p->v)];
                uint8_t at = p->nt[cart_nt_index(c, 0x23C0 | (p->v & 0x0C00) | ((p->v >> 4) & 0x38) | ((p->v >> 2) & 0x07))];
                if (p->v & 0x40) at >>= 4;
                if (p->v & 0x02) at >>= 2;
                p->at_bits = at & 3;
                uint16_t row = (uint16_t)(((p->ctrl & 0x10) ? 0x1000 : 0) + p->nt_byte * 16 + ((p->v >> 12) & 7));
                p->pt_lo = cart_chr_read(c, row);
                p->pt_hi = cart_chr_read(c, (uint16_t)(row + 8));
            } else {
                p->dots = dots + 1;
                fetch_step_at(p, 0);
                p->dots = dots + 3;
                fetch_step_at(p, 2);
                p->dots = dots + 5;
                fetch_step_at(p, 4);
                p->dots = dots + 7;
                fetch_step_at(p, 6);
            }
            p->dots = dots + 8;
            inc_x(p);
            if (dot + 7 == 256) inc_y(p);
            /* the tile's 8 pixels, bit 7 first: bit 15 - fine_x - j of each shifter */
            const int keep = bg_on && (x >= 8 || bg_left), shift = 8 - fine_x;
            const unsigned blo = keep ? (uint8_t)(p->bg_lo >> shift) : 0, bhi = keep ? (uint8_t)(p->bg_hi >> shift) : 0;
            const unsigned alo = (uint8_t)(p->at_lo >> shift), ahi = (uint8_t)(p->at_hi >> shift);
            const uint8_t *sl = (sp_on && (x >= 8 || sp_left)) ? p->sp_line + x - p->sp_lag : no_sprites;
            uint64_t sprites;
            memcpy(&sprites, sl, 8);
            if (!sprites) {  /* background only: the 8 palette indices at once, a byte each */
                uint64_t idx = SPREAD[blo] | SPREAD[bhi] << 1 | SPREAD[alo] << 2 | SPREAD[ahi] << 3;
                idx &= SPREAD[blo | bhi] * 0xFF;  /* transparent: index 0 */
                for (int j = 0; j < 8; j++) line[x + j] = pal[(idx >> (8 * j)) & 0x1F];
            } else for (int j = 0; j < 8; j++) {
                int k = 7 - j;
                unsigned bg = ((blo >> k) & 1) | ((bhi >> k) & 1) << 1, bg_pal = ((alo >> k) & 1) | ((ahi >> k) & 1) << 1;
                unsigned s = sl[j], sp = s & 3;
                hit |= (s & 0x40) && bg && x + j != 255;  /* sprite 0 hit */
                unsigned idx = (!sp || (bg && (s & 0x20))) ? (bg ? bg_pal * 4 + bg : 0) : ((s >> 2) & 7) * 4 + sp;
                line[x + j] = pal[idx];
            }
            { p->bg_lo <<= 7; p->bg_hi = (uint16_t)(p->bg_hi << 7 | 0x7F); p->at_lo <<= 7; p->at_hi <<= 7; }
            p->dot = dot + 8;
            n -= 7;
            continue;
        }
        p->dots++;
        if (dot >= 2) {
            p->bg_lo <<= 1; p->bg_hi = (uint16_t)(p->bg_hi << 1 | 1); p->at_lo <<= 1; p->at_hi <<= 1;
        }
        fetch_step(p);
        if (dot == 256) inc_y(p);
        uint8_t bg = 0, bg_pal = 0;
        if (bg_on && (x >= 8 || bg_left)) {
            uint16_t bit = 0x8000 >> p->fine_x;
            bg = (uint8_t)(((p->bg_lo & bit) ? 1 : 0) | ((p->bg_hi & bit) ? 2 : 0));
            bg_pal = (uint8_t)(((p->at_lo & bit) ? 1 : 0) | ((p->at_hi & bit) ? 2 : 0));
        }
        uint8_t s = (sp_on && (x >= 8 || sp_left)) ? p->sp_line[x - p->sp_lag] : 0, sp = s & 3;
        if ((s & 0x40) && p->sp_zero_on_line && bg && x != 255) p->status |= 0x40;  /* sprite 0 hit */
        uint8_t idx = (!sp || (bg && (s & 0x20))) ? (uint8_t)(bg ? bg_pal * 4 + bg : 0)
                                                    : (uint8_t)(((s >> 2) & 7) * 4 + sp);
        line[x] = (uint16_t)((p->pal[idx] & grey) | emph);
        p->dot = dot + 1;
    }
    if (hit && p->sp_zero_on_line) p->status |= 0x40;
    memcpy(p->fb + p->scanline * 256 + first, line + first, (size_t)(p->dot - 1 - first) * sizeof line[0]);
    p->rendering_prev = 1;
    p->nmi_out = (p->status & 0x80) && (p->ctrl & 0x80);
}

/* Lines 241 to 260 (PAL, Dendy: to 310) have no per-dot effects but the
 * vblank flag at (vbl_line, 1): no rendering, no fetches, the flag clears at
 * (pre_line, 1), and the end-of-line sprite reset is a no-op after line 240.
 * Skip them in one step, up to the vblank dot and from just past it. */
void ppu_run(Ppu *p, int k) {
    while (k > 0) {
        if (p->corrupt_row) oam_corruption(p);
        int line = p->scanline;
        int idle = !p->mask_delay && !p->v_delay && line > 240 && line < p->pre_line && !(line == p->vbl_line && p->dot < 2);
        if (idle) {
            int end = line < p->vbl_line ? p->vbl_line * 341 + 1 : p->pre_line * 341;  /* (vbl, 1) or (pre, 0) */
            int left = end - line * 341 - p->dot;
            int n = k < left ? k : left;
            int pos = line * 341 + p->dot + n;
            p->scanline = pos / 341;
            p->dot = pos % 341;
            p->rendering_prev = RENDERING(p) != 0;
            p->nmi_out = (p->status & 0x80) && (p->ctrl & 0x80);
            p->dots += (uint64_t)n;
            k -= n;
            continue;
        }
        if ((line < 240 || line == p->pre_line) && p->dot >= 258 && p->dot <= 320 && RENDERING(p) && !p->buf_fill && !p->mask_delay && !p->v_delay) {
            /* sprite fetches: what ppu_step does at these dots (and copy_y on the
             * pre-render line); no shifts, no background fetches, no pixels */
            int n = 321 - p->dot;
            if (n > k) n = k;
            for (int i = 0; i < n; i++) {
                p->dots++;
                if (line == p->pre_line && p->dot >= 280 && p->dot <= 304) copy_y(p);
                sprite_fetch_dot(p);
                p->dot++;
            }
            p->rendering_prev = 1;
            p->nmi_out = (p->status & 0x80) && (p->ctrl & 0x80);
            k -= n;
            continue;
        }
        if (line < 240 && p->dot >= 1 && p->dot <= 256 && RENDERING(p) && !p->buf_fill && !p->mask_delay && !p->v_delay) {
            int n = 257 - p->dot;
            if (n > k) n = k;
            visible_dots(p, n);
            k -= n;
            continue;
        }
        ppu_step(p);
        k--;
    }
}

/* PPU open bus: each latch bit decays to 0 when not driven for ~600 ms
 * (nesdev "Open bus behavior"; blargg ppu_open_bus). Reads drive only some bits. */
enum { LATCH_DECAY_FRAMES = 36 };

static void latch_drive(Ppu *p, uint8_t v, uint8_t bits) {
    p->latch = (uint8_t)((p->latch & ~bits) | (v & bits));
    for (int b = 0; b < 8; b++)
        if (bits >> b & 1) p->latch_frame[b] = p->frame;
}

static uint8_t latch_value(Ppu *p) {
    for (int b = 0; b < 8; b++)
        if (p->frame - p->latch_frame[b] > LATCH_DECAY_FRAMES) p->latch &= (uint8_t)~(1 << b);
    return p->latch;
}

uint8_t ppu_reg_read(Ppu *p, uint16_t reg) {
    switch (reg & 7) {
    case 2:
        /* Races at vblank start (nesdev "PPU frame timing", blargg 06-suppression):
         * read one dot early -> flag reads clear and is never set, no NMI;
         * read on the set dot or the next one -> flag reads set, but no NMI. */
        if (p->scanline == p->vbl_line && p->dot == 1) p->vbl_suppress = 1;
        if (p->scanline == p->vbl_line && (p->dot == 2 || p->dot == 3)) p->nmi_cancel = 1;
        {   /* VBlank is read at the start, the sprite bits 2 dots later: a read
             * just before the pre-render clear sees them clear (AccuracyCoin
             * "$2002 flag clear timing"; R2NESV2 notes) */
            uint8_t st = p->status;
            int at_clear = p->scanline == p->pre_line && p->dot <= 1;
            if (at_clear) st &= 0x9F;
            latch_drive(p, (uint8_t)((st & 0xE0) | (latch_value(p) & 0x1F)), 0xE0);
        }
        p->status &= ~0x80;
        p->w = 0;
        break;
    case 4: {
        /* while rendering, the byte the sprite logic is using (MesenCE): the
         * evaluation's read on dots 1-256 ($FF while clearing), secondary OAM
         * through the sprite fetches */
        if (p->scanline < 240 && RENDERING(p)) {
            /* the read takes the bus a dot after p->dot's update (nes.c), so each
             * phase shows a dot late (AccuracyCoin "$2004 stress test") */
            int d = p->dot - 1, i = (d - 257) >> 3, ph = (d - 257) & 7;
            uint8_t v = (d >= 1 && d <= 256) ? p->ev_buf
                      : p->sec_oam[(d >= 257 && d <= 320) ? (i * 4 + (ph < 3 ? ph : 3)) & 31 : p->ev_found & 31];
            latch_drive(p, v, 0xFF);
            break;
        }
        uint8_t v = p->oam[p->oamaddr];
        if ((p->oamaddr & 3) == 2) v &= 0xE3;  /* unused attribute bits read as 0 */
        latch_drive(p, v, 0xFF);
        break;
    }
    case 7: {
        uint16_t a = p->v & 0x3FFF;
        int rendered = RENDERING(p) && (p->scanline < 240 || p->scanline == p->pre_line);
        if (a < 0x3F00) latch_drive(p, p->read_buf, 0xFF);
        else latch_drive(p, mem_read(p, a) & ((p->mask & 0x01) ? 0x30 : 0x3F), 0x3F);  /* palette: not buffered; top 2 bits stay open bus; greyscale reads too */
        if (rendered) {
            /* the buffer fills (and v steps) 6 dots later, with whatever the
             * rendering fetch read on that dot (AccuracyCoin "$2007 stress test") */
            p->buf_fill = 6;
        } else {
            p->read_buf = mem_read(p, a < 0x3F00 ? a : a - 0x1000);  /* palette: the nametable below */
            p->v = (p->v + ((p->ctrl & 0x04) ? 32 : 1)) & 0x7FFF;
            bus_address(p, p->v & 0x3FFF);  /* the bus then shows the new address (MMC3 A12) */
        }
        break;
    }
    default: break;  /* write-only registers return the latch */
    }
    return latch_value(p);
}

void ppu_reg_write(Ppu *p, uint16_t reg, uint8_t v) {
    latch_drive(p, v, 0xFF);
    switch (reg & 7) {
    case 0:
        /* disabling NMI right after vblank starts still prevents it (blargg 08) */
        if (!(v & 0x80) && p->scanline == p->vbl_line && (p->dot == 2 || p->dot == 3)) p->nmi_cancel = 1;
        p->ctrl = v;
        if (p->cart->mapper == 5) cart_mmc5_ppuctrl(p->cart, v);  /* MMC5 snoops the sprite size */
        p->t = (uint16_t)((p->t & 0xF3FF) | ((v & 3) << 10));
        p->nmi_out = (p->status & 0x80) && (p->ctrl & 0x80);
        break;
    case 1: {
        /* turning rendering on or off reaches the pipeline 4 dots later (nesdev
         * "PPU registers": 3-4 dots; AccuracyCoin "Frozen OAM2 Increment",
         * "Stale BG Shift Registers", "BG Serial In"); the other bits act now */
        int on = (v & 0x18) != 0, was = p->mask_delay ? p->mask_next != 0 : (p->mask & 0x18) != 0;
        if (on != was) {
            /* turned off in dots 1-64: the row secondary OAM is clearing gets corrupted (oam_corruption) */
            if (!on && p->scanline < 240 && p->dot >= 1 && p->dot <= 64 && p->pre_line == 261)
                p->corrupt_row = (uint8_t)(0x80 | (p->ev_found & 31));
            p->mask_delay = 4;
        }
        p->mask_next = v & 0x18;
        p->mask = (uint8_t)(p->mask_delay ? (p->mask & 0x18) | (v & ~0x18) : v);
        break;
    }
    case 3: p->oamaddr = v; break;
    case 4:
        if ((p->scanline < 240 || p->scanline == p->pre_line) && RENDERING(p))
            p->oamaddr = (uint8_t)((p->oamaddr + 4) & 0xFC);  /* rendering: no write, a glitchy +4 (MesenCE) */
        else
            p->oam[p->oamaddr++] = v;
        break;
    case 5:
        if (!p->w) { p->t = (p->t & 0xFFE0) | (v >> 3); p->fine_x = v & 7; }
        else p->t = (uint16_t)((p->t & 0x8C1F) | ((v & 7) << 12) | ((v & 0xF8) << 2));
        p->w ^= 1;
        break;
    case 6:
        if (!p->w) p->t = (uint16_t)((p->t & 0x00FF) | ((v & 0x3F) << 8));
        else {
            p->t = (p->t & 0xFF00) | v;
            if ((p->scanline < 240 || p->scanline == p->pre_line) && RENDERING(p))
                p->v_delay = 3;  /* while rendering, v takes t 3 dots later (as MesenCE's VRAM address delay) */
            else { p->v = p->t; p->v_delay = 0; bus_address(p, p->v & 0x3FFF); }
        }
        p->w ^= 1;
        break;
    case 7:
        mem_write(p, p->v, v);
        p->v = (p->v + ((p->ctrl & 0x04) ? 32 : 1)) & 0x7FFF;
        bus_address(p, p->v & 0x3FFF);
        break;
    default: break;
    }
}

void ppu_oam_dma_write(Ppu *p, uint8_t v) { p->oam[p->oamaddr++] = v; }
