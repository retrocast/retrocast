#include "gb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sm83_ops.h"    /* rd */
#include "input_log.h"  /* PAD_* */
#include "state_file.h"
#include "recomp_rt.h"

/* ---- timer (Pan Docs "Timer obscure behaviour") ---- */
static const uint16_t TIMER_BIT[4] = {1 << 9, 1 << 3, 1 << 5, 1 << 7};
enum { SPEED_SWITCH_CYCLES = 32768 };

static int timer_bit(uint16_t div, uint8_t tac) {
    return (tac & 4) && (div & TIMER_BIT[tac & 3]);
}
static void timer_inc(Gb *g) {
    if (++g->tima == 0) g->tima_reload = 1;  /* TIMA reads 0 for a cycle, then TMA */
}

/* WRAM: $C000-$CFFF bank 0, $D000-$DFFF the bank SVBK picks (0 = 1); $E000- echoes */
static unsigned wram_at(const Gb *g, uint16_t a) {
    unsigned o = a & 0x1FFF;
    return o < 0x1000 ? o : (g->svbk ? g->svbk : 1u) * 0x1000u + (o & 0xFFF);
}
static unsigned vram_at(const Gb *g, uint16_t a) { return g->vbk * 0x2000u + (a & 0x1FFF); }

/* A byte as the DMA units read it: no side effects; $E000-$FFFF reach WRAM. */
static uint8_t dma_peek(Gb *g, uint16_t a) {
    if (a < 0x8000 || (a >= 0xA000 && a < 0xC000)) return gb_cart_read(&g->cart, a);
    if (a < 0xA000) return g->vram[vram_at(g, a)];
    return g->wram[wram_at(g, a)];
}

/* DIV fell from `old` to `now`: the serial clock (SameBoy's GB_serial_master_edge)
 * toggles on each fall of bit 7 (bit 2 for the Color's fast clock) and an
 * internal-clock transfer shifts a bit in (1s, no partner) as it goes low. */
static void serial_edge(Gb *g) {
    if ((g->serial_clk ^= 1) || (g->sc & 0x81) != 0x81) return;
    g->sb = (uint8_t)(g->sb << 1 | 1);
    if (++g->serial_bits == 8) g->serial_bits = 0, g->sc &= 0x7F, g->ifl |= INT_SERIAL;
}
static void serial_div(Gb *g, uint16_t old, uint16_t now) {
    if (old & ~now & (g->cgb && !g->compat && (g->sc & 2) ? 4 : 0x80)) serial_edge(g);
}

static void tick(Gb *g);
static int dma_conflict(const Gb *g, uint16_t a);
/* A TAC write after its cycle's tick (d0: DIV before it, old: TAC before). Switching
 * the selected bit or disabling can make a falling edge; so does enabling a bit that
 * fell in this very cycle (mooneye rapid_toggle). */
static void timer_tac_write(Gb *g, uint8_t v, uint16_t d0, uint8_t old) {
    int before = timer_bit(g->div, old);
    int fell_now = !timer_bit(d0, old) && timer_bit(d0, v & 7);
    g->tac = v & 7;
    if ((before || fell_now) && !timer_bit(g->div, g->tac)) timer_inc(g);
}
/* HDMA: 16 bytes to VRAM; the CPU waits 8 M-cycles of normal speed (Pan Docs "VRAM DMA Transfers") */
static void hdma_block(Gb *g) {
    for (int i = 0; i < 16; i++) {
        uint8_t v = dma_peek(g, g->hdma_src++);
        g->vram[g->vbk * 0x2000u + (g->hdma_dst++ & 0x1FFF)] = v;
    }
    g->hdma_dst &= 0x1FFF;
    if (g->hdma_left-- == 0) g->hdma_left = 0x7F, g->hdma_on = 0;
    for (int i = 0; i < 8 << g->double_speed; i++) g->cpu.cycles++, tick(g);
}
static void hdma_poll(Gb *g) {  /* hblank began: a block, if the transfer still runs */
    if (!g->hdma_due) return;
    g->hdma_due = 0;
    if (g->hdma_on) hdma_block(g);
}

/* One M-cycle of everything but the CPU. In double speed the CPU, timer,
 * serial and OAM DMA run twice as fast; the PPU (2 dots), sound and the
 * cartridge clock (every other cycle) keep their pace. */
static void tick_with_ppu_write(Gb *g, int lcdc_write, int scx_write, int wx_write, int pal_write) {
    /* STOP holds DIV reset through the first halt cycle. The LCD
     * still consumes its speed-switch countdown during that cycle. */
    int divider_held = g->speed_wait > SPEED_SWITCH_CYCLES;
    g->cyc_dot = 0, g->if_late = 0;
    if (!divider_held) {
        if (g->tima_reload == 2) g->tima_reload = 0;
        else if (g->tima_reload == 1) g->tima = g->tma, g->ifl |= INT_TIMER, g->tima_reload = 2;
        int before = timer_bit(g->div, g->tac);
        uint16_t old = g->div;
        g->div += 4;
        if (before && !timer_bit(g->div, g->tac)) timer_inc(g);
        apu_div_changed(g, old, g->div);

        serial_div(g, (uint16_t)(old + g->serial_ofs), (uint16_t)(g->div + g->serial_ofs));
    }

    if (g->dma_start && !--g->dma_start) g->dma_on = 1, g->dma_pos = 0, g->dma_src = g->dma_next;
    if (g->dma_on) {  /* 160 cycles that each move a byte; the bus is free after the last */
        if (g->dma_pos == 0xA0) g->dma_on = 0;
        else {  /* the Color's DMA unit reads $FF from $E000 up; the DMG's reaches WRAM */
            uint16_t s = (uint16_t)(g->dma_src + g->dma_pos);
            g->oam[g->dma_pos++] = g->cgb && s >= 0xE000 ? 0xFF : dma_peek(g, s);
        }
    }

    /* SameBoy Core/timing.c and Core/sm83_cpu.c (MIT) keep the LCD
     * phase in 8 MHz clocks while STOP changes the CPU's clock. */
    unsigned ticks = g->double_speed ? 4 : 8;
    if (g->ppu_switch_tcycles || g->ppu_switch_freeze) {
        unsigned normal = g->double_speed ? g->ppu_switch_tcycles : 4;
        if (normal > 4) normal = 4;
        if (g->double_speed) g->ppu_switch_tcycles -= normal;
        unsigned frozen = g->ppu_switch_freeze < 4 ? g->ppu_switch_freeze : 4;
        g->ppu_switch_freeze -= frozen;
        ticks = 4 - frozen + (normal > frozen ? normal - frozen : 0);
    }
    unsigned previous_phase = g->double_speed_alignment & 1;
    if (g->lcdc & 0x80) g->double_speed_alignment = (uint8_t)(g->double_speed_alignment + ticks);
    int dots = (int)((ticks + previous_phase) / 2);
    if (!g->cgb && g->cpu.stopped) dots = 0;  /* the DMG's PPU stops in STOP */
    /* SameBoy Core/sm83_cpu.c: LCDC.2 reaches the PPU one dot before
     * the end of a DMG or double-speed write. CGB single-speed changes
     * it at the normal write boundary. */
    int last_dot_lcdc = g->lcdc;
    /* Apply the early sample only if the write reaches LCDC. */
    if (lcdc_write >= 0 && (!g->cgb || g->double_speed) && !dma_conflict(g, 0xFF40))
        last_dot_lcdc = lcdc_write;
    /* At double speed, the SCX write reaches the fetcher on the first
     * dot of the cycle, after SameBoy's Core/sm83_cpu.c (MIT). */
    int ppu_scx = g->scx;
    if (scx_write >= 0 && g->double_speed && !dma_conflict(g, 0xFF43)) ppu_scx = scx_write;
    /* The DMG window comparator can see WX on the write cycle's final dot.
     * SameBoy's Core/sm83_cpu.c (MIT) likewise handles WX at its own bus phase. */
    if (!g->cgb && lcdc_write >= 0 && dots == 4 && g->mode == 3 && !((g->lcdc ^ lcdc_write) & 0x80) && !dma_conflict(g, 0xFF40)) {
        /* DMG, mode 3: an LCDC write reaches the fetcher early, bits 2-6
         * three dots before the cycle ends, bits 0-1 two (Mealybug
         * m3_lcdc_*); the write itself lands as usual. */
        uint8_t old_lcdc = g->lcdc, v = (uint8_t)lcdc_write;
        ppu_tick(g, 1, old_lcdc & 4, ppu_scx, 0);
        /* Turning the window off reaches it with bits 2-6, turning it on a
         * dot later with bits 0-1 (Mealybug m3_lcdc_win_en_change_multiple_wx;
         * shortcut: 19 pixels of DocBoy's late-window glitches still differ,
         * model them if a game shows the window a pixel off). */
        g->lcdc = (uint8_t)((old_lcdc & ~0x7C) | (v & 0x5C) | (old_lcdc & v & 0x20));
        g->lcdc_x0 = 0x100 | v;  /* the first pixel sees bits 0-1 a dot sooner (DocBoy, MIT) */
        ppu_tick(g, 1, g->lcdc & 4, ppu_scx, 0);
        g->lcdc_x0 = 0;
        g->lcdc = (uint8_t)((g->lcdc & ~0x23) | (v & 0x23));
        ppu_tick(g, 2, g->lcdc & 4, ppu_scx, 0);
        g->lcdc = old_lcdc;
    } else if (!g->cgb && wx_write >= 0 && dots == 4 && g->mode == 3 && !dma_conflict(g, 0xFF4B)) {
        ppu_tick(g, 3, last_dot_lcdc & 4, ppu_scx, 0);
        uint8_t old_wx = g->wx;
        g->wx = (uint8_t)wx_write;
        ppu_tick(g, 1, last_dot_lcdc & 4, ppu_scx, 1);
        g->wx = old_wx;
    } else if (!g->cgb && scx_write >= 0 && dots == 4 && !dma_conflict(g, 0xFF43)) {
        /* After SameBoy's Core/sm83_cpu.c (MIT): DMG SCX writes reach
         * the fetcher two dots before the write cycle ends; the tile
         * column bits a dot earlier still (Mealybug m3_scx_high_5_bits). */
        ppu_tick(g, 1, last_dot_lcdc & 4, ppu_scx, 0);
        ppu_tick(g, 1, last_dot_lcdc & 4, (ppu_scx & 7) | (scx_write & ~7), 0);
        ppu_tick(g, 2, last_dot_lcdc & 4, scx_write, 0);
    } else if (pal_write >= 0 && dots == 4 && !g->double_speed && !dma_conflict(g, (uint16_t)(0xFF00 | pal_write >> 8))) {
        /* After SameBoy's Core/sm83_cpu.c (MIT): the LCD sees a palette
         * write early. The DMG shows old|new three dots before the cycle
         * ends, then the new value (Mealybug m3_bgp_change); CGB-E three dots early
         * (daid ppu_scanline_bgp, matching SameBoy's pixel), CGB-C one.
         * A DMG SCY write reaches the fetcher three dots early too (m3_scy_change). */
        int scy = (pal_write >> 8) == 0x42;
        uint8_t *r = scy ? &g->scy : &g->io[pal_write >> 8 & 0x7F], v = (uint8_t)pal_write, old = *r;
        int early = !g->cgb ? 3 : g->cgb == 2 ? 3 : 1;
        ppu_tick(g, 4 - early, last_dot_lcdc & 4, ppu_scx, 0);
        *r = g->cgb || scy ? v : (uint8_t)(*r | v);
        ppu_tick(g, 1, last_dot_lcdc & 4, ppu_scx, 0);
        *r = v;
        if (early > 1) ppu_tick(g, early - 1, last_dot_lcdc & 4, ppu_scx, 0);
        if (scy) *r = old;  /* the write itself lands as usual */
    } else if (dots) ppu_tick(g, dots, last_dot_lcdc & 4, ppu_scx, 0);
    if (g->cgb || !g->cpu.stopped) apu_cycle(g);  /* the DMG's APU clock stops in STOP (SameBoy) */
    if (divider_held) return;
    if (g->double_speed && (g->half ^= 1)) return;
    apu_tick(g);
    gb_cart_tick(&g->cart);
    if (g->cart.mbc == MBC_CAMERA && !g->cpu.halted && !g->cpu.stopped) gb_cart_camera_tick(&g->cart);  /* clocked by PHI, which halt stops */
}

static void tick(Gb *g) { tick_with_ppu_write(g, -1, -1, -1, -1); }

/* ---- registers ---- */
static uint8_t io_read(Gb *g, uint16_t a) {
    switch (a) {
    case 0xFF00: {  /* buttons pressed read 0 in the selected group(s) */
        uint8_t low = 0x0F, p = g->pad;
        if (!(g->p1 & 0x10)) low &= (uint8_t)~((p >> 7 & 1) | (p >> 6 & 1) << 1 | (p >> 4 & 1) << 2 | (p >> 5 & 1) << 3);
        if (!(g->p1 & 0x20)) low &= (uint8_t)~(p & 0x0F);
        return (uint8_t)(0xC0 | g->p1 | low);
    }
    case 0xFF01: return g->sb;
    case 0xFF02: return g->sc | 0x7C | (g->cgb && !g->compat ? 0 : 2);
    case 0xFF04: return (uint8_t)(g->div >> 8);
    case 0xFF05: return g->tima;
    case 0xFF06: return g->tma;
    case 0xFF07: return g->tac | 0xF8;
    case 0xFF0F: return g->ifl | 0xE0;
    case 0xFF40: return g->lcdc;
    case 0xFF41: return (uint8_t)(0x80 | g->stat | (ppu_coincidence(g) ? 4 : 0) | ppu_vmode(g));
    case 0xFF42: return g->scy;
    case 0xFF43: return g->scx;
    case 0xFF44: return (uint8_t)ppu_read_ly(g);
    case 0xFF45: return g->lyc;
    case 0xFF46: return g->dma_reg;
    case 0xFF47: case 0xFF48: case 0xFF49: return g->io[a & 0x7F];
    case 0xFF4A: return g->wy;
    case 0xFF4B: return g->wx;
    }
    if (a >= 0xFF10 && a < 0xFF40) return apu_read(g, a);
    if (!g->cgb) return 0xFF;
    switch (a) {  /* CGB */
    case 0xFF4D: return g->compat ? 0xFF : (uint8_t)(0x7E | g->double_speed << 7 | g->key1);
    case 0xFF4F: return 0xFE | g->vbk;
    case 0xFF55: return (uint8_t)((g->hdma_on ? 0 : 0x80) | g->hdma_left);
    case 0xFF68: return g->bcps | 0x40;
    case 0xFF69: return ppu_vmode(g) == 3 ? 0xFF : g->bg_pal[g->bcps & 0x3F];  /* palette RAM: the PPU owns it in mode 3 */
    case 0xFF6A: return g->ocps | 0x40;
    case 0xFF6B: return ppu_vmode(g) == 3 ? 0xFF : g->obj_pal[g->ocps & 0x3F];
    case 0xFF6C: return 0xFE | g->opri;
    case 0xFF70: return g->compat ? 0xFF : 0xF8 | g->svbk;
    /* undocumented (Pan Docs "Undocumented registers"): $FF72-$FF73 read
     * and write, $FF74 only in Color mode, $FF75 bits 4-6 (ashiepaws bully) */
    case 0xFF72: case 0xFF73: return g->io[a & 0x7F];
    case 0xFF74: return g->compat ? 0xFF : g->io[0x74];
    case 0xFF75: return 0x8F | (g->io[0x75] & 0x70);
    case 0xFF76: case 0xFF77: return apu_read(g, a);
    }
    return 0xFF;
}

static void io_write(Gb *g, uint16_t a, uint8_t v) {
    switch (a) {
    case 0xFF00: g->p1 = v & 0x30; return;
    case 0xFF01: g->sb = v; return;
    case 0xFF02:
        g->serial_bits = 0;
        if (g->cgb && g->serial_clk) serial_edge(g);  /* Color: the clock goes low now, with the old SC (SameBoy); the DMG's keeps its phase (mooneye boot_sclk_align) */
        g->sc = v & (g->cgb && !g->compat ? 0x83 : 0x81);
        if ((v & 0x81) == 0x81 && g->serial_n < (int)sizeof g->serial_out - 1)  /* internal clock: send SB */
            g->serial_out[g->serial_n++] = (char)g->sb;
        return;
    case 0xFF04: {  /* reset the counter; a falling edge on the way counts */
        int before = timer_bit(g->div, g->tac);
        g->during_div_write = 1;
        apu_div_changed(g, g->div, 0);
        g->during_div_write = 0;
        serial_div(g, (uint16_t)(g->div + g->serial_ofs), 0);
        g->div = 0, g->serial_ofs = 0;
        if (before) timer_inc(g);
        return;
    }
    case 0xFF05:
        if (g->tima_reload == 1) g->tima_reload = 0;  /* cancels the reload and the interrupt */
        if (g->tima_reload != 2) g->tima = v;           /* in the reload cycle TMA wins */
        return;
    case 0xFF06:
        g->tma = v;
        if (g->tima_reload == 2) g->tima = v;
        return;
    case 0xFF07: return;  /* gb_write: the tick comes first */
    case 0xFF0F:
        /* A TIMA reload requests its interrupt even when the CPU writes IF
         * in the same M-cycle (Gambatte tc00_irq_ifw). */
        g->ifl = (v & 0x1F) | (g->tima_reload == 2 ? INT_TIMER : 0);
        return;
    case 0xFF40: {
        /* SameBoy Core/display.c: disabling the LCD enters mode 0. */
        int enter_hblank = !(v & 0x80) && ppu_vmode(g) != 0;
        ppu_lcdc_write(g, v);
        if (enter_hblank && g->hdma_on) hdma_block(g);
        return;
    }
    case 0xFF41: ppu_stat_write(g, v); return;
    case 0xFF42: g->scy = v; return;
    case 0xFF43: g->scx = v; return;
    case 0xFF44: return;  /* LY is read-only */
    case 0xFF45: ppu_lyc_write(g, v); return;
    case 0xFF46: g->dma_reg = v, g->dma_next = (uint16_t)(v << 8), g->dma_start = 2; return;  /* mooneye oam_dma_start: the next cycle still free */
    case 0xFF4A: ppu_wy_write(g, v); return;
    case 0xFF4B: g->wx = v; return;
    }
    if (a >= 0xFF10 && a < 0xFF40) gb_apu_write(g, a, v);
    else if (a >= 0xFF47 && a <= 0xFF49) g->io[a & 0x7F] = v;
    if (!g->cgb) return;
    switch (a) {  /* CGB */
    case 0xFF4D: g->key1 = v & 1; return;
    case 0xFF4F: g->vbk = v & 1; return;
    case 0xFF51: g->hdma_src = (uint16_t)((g->hdma_src & 0xFF) | v << 8); return;
    case 0xFF52: g->hdma_src = (uint16_t)((g->hdma_src & 0xFF00) | (v & 0xF0)); return;
    case 0xFF53: g->hdma_dst = (uint16_t)((g->hdma_dst & 0xFF) | (v & 0x1F) << 8); return;
    case 0xFF54: g->hdma_dst = (uint16_t)((g->hdma_dst & 0x1F00) | (v & 0xF0)); return;
    case 0xFF55:
        g->hdma_left = v & 0x7F;  /* a stop loads the length too (SameBoy Core/memory.c) */
        if (g->hdma_on && !(v & 0x80)) { g->hdma_on = 0; return; }  /* stops an HBlank transfer */
        if (v & 0x80) {
            g->hdma_on = 1;
            /* SameBoy Core/memory.c: started while STAT shows mode 0 (LCD
             * off included), a block goes at once (SameSuite hdma_mode0),
             * unless the line is about to end (Gambatte hdma_late_enable).
             * shortcut: the end is dot 448, fitted to Gambatte; HALT wake
             * transfers (hdma_late_m0halt) are not modelled. */
            if (!(g->lcdc & 0x80) || (ppu_vmode(g) == 0 && g->dot < 448)) hdma_block(g);
            return;
        }
        g->hdma_on = 1;  /* general purpose: every block now (the last one ends it) */
        while (g->hdma_on) hdma_block(g);
        return;
    case 0xFF68: g->bcps = v & 0xBF; return;
    case 0xFF6A: g->ocps = v & 0xBF; return;
    case 0xFF69: case 0xFF6B: {  /* a palette byte; the index steps on if asked */
        uint8_t *ps = a == 0xFF69 ? &g->bcps : &g->ocps;
        if (ppu_vmode(g) != 3) (a == 0xFF69 ? g->bg_pal : g->obj_pal)[*ps & 0x3F] = v;  /* lost in mode 3, the index still steps */
        if (*ps & 0x80) *ps = (uint8_t)(0x80 | ((*ps + 1) & 0x3F));
        return;
    }
    case 0xFF6C: g->opri = v & 1; return;
    case 0xFF70: g->svbk = v & 7; return;
    case 0xFF72: case 0xFF73: case 0xFF74: case 0xFF75: g->io[a & 0x7F] = v; return;
    }
}

static uint8_t bus_read(Gb *g, uint16_t a) {
    if (a < 0x8000) return gb_cart_read(&g->cart, a);
    if (a < 0xA000) return g->vram[vram_at(g, a)];
    if (a < 0xC000) return gb_cart_read(&g->cart, a);
    if (a < 0xFE00) return g->wram[wram_at(g, a)];   /* $E000-$FDFF: echo of WRAM */
    if (a < 0xFEA0) return g->oam[a - 0xFE00];
    if (a < 0xFF00) return 0x00;                  /* unusable area (DMG reads 0) */
    if (a == 0xFFFF) return g->ie;
    if (a >= 0xFF80) return g->hram[a - 0xFF80];
    return io_read(g, a);
}

static void bus_write(Gb *g, uint16_t a, uint8_t v) {
    if (a < 0x8000) gb_cart_write(&g->cart, a, v);
    else if (a < 0xA000) g->vram[vram_at(g, a)] = v;
    else if (a < 0xC000) gb_cart_write(&g->cart, a, v);
    else if (a < 0xFE00) g->wram[wram_at(g, a)] = v;
    else if (a < 0xFEA0) g->oam[a - 0xFE00] = v;
    else if (a < 0xFF00) return;
    else if (a == 0xFFFF) g->ie = v;
    else if (a >= 0xFF80) g->hram[a - 0xFF80] = v;
    else io_write(g, a, v);
}

/* ---- the CPU's bus: each call is one M-cycle; the rest of the machine runs first ---- */
/* During OAM DMA the unit owns one bus: the video bus ($8000-$9FFF) or
 * the external one (cartridge, WRAM). A CPU access on that bus gets the
 * byte the DMA is moving (writes are lost); OAM reads $FF; the other bus,
 * I/O and HRAM work as usual. The CGB has WRAM on a bus of its own: a DMA
 * from WRAM leaves the cartridge free (a game's STAT handler in ROM runs
 * while it waits for one in HRAM) and the other way round. */
static int video_bus(uint16_t a) { return a >= 0x8000 && a < 0xA000; }
static int bus_of(const Gb *g, uint16_t a) { return video_bus(a) ? 1 : g->cgb && a >= 0xC000 ? 2 : 0; }
/* After SameBoy's is_addr_in_dma_use: src is the next byte the DMA reads. */
static int dma_conflict(const Gb *g, uint16_t a) {
    if (!g->dma_on || a >= 0xFE00 || g->dma_pos == 0) return 0;
    uint16_t src = (uint16_t)(g->dma_src + g->dma_pos);
    if (src == a || (src >= 0xE000 && (src & ~0x2000) == a)) return 0;
    if (g->cgb) {
        if (a >= 0xC000) return !video_bus(src);
        if (src >= 0xE000) return !video_bus(a);
    }
    return bus_of(g, a) == bus_of(g, src);
}
/* The address a conflicting access reaches instead, or -1: no access. */
static int dma_redirect(const Gb *g, uint16_t a) {
    uint16_t src = (uint16_t)(g->dma_src + g->dma_pos);
    if (g->cgb && bus_of(g, a) == 0 && src >= 0xE000) return -1;  /* reads $FF (cartridge-specific) */
    if (g->cgb && a >= 0xC000 && (bus_of(g, src) != 2 || src >= 0xE000))
        return ((src - 1) & 0x1000) | (a & 0xFFF) | 0xC000;
    return (uint16_t)(src - 1);
}
/* The PPU owns VRAM in mode 3 and OAM in modes 2 and 3: the CPU reads $FF
 * and its writes are lost (Pan Docs "Accessing VRAM and OAM"). Reads are
 * blocked as the mode begins and free a dot late; writes see the mode a dot
 * late at both ends, and OAM is free for one cycle as mode 3 begins (mooneye
 * lcdon_timing, lcdon_write_timing). */
static int ppu_owns(const Gb *g, uint16_t a, int write) {
    int mode = ppu_mode(g), seen = ppu_vmode(g);
    int oam = a >= 0xFE00 && a < 0xFEA0;
    if (!video_bus(a) && !oam) return 0;
    if (write) return seen == 3 || (oam && seen == 2 && mode == 2);
    return mode == 3 || seen == 3 || (oam && mode == 2);
}
/* The DMG's OAM corruption bug, after SameBoy's Core/memory.c (MIT): a
 * CPU access or a 16-bit increment on $FE00-$FEFF during the OAM scan
 * glitches the row the PPU is reading. The scan reads object i's row from
 * dot 2i+2. shortcut: DMG-B formulas only (no MGB or SGB2 variants). */
static int oam_row(const Gb *g) {
    if (g->cgb || ppu_mode(g) != 2 || g->dot < 2 + 0) return -1;
    return ((g->dot - 2 - 0) / 2 & ~1) * 4 + 8;
}
static uint16_t oam_word(const Gb *g, int at) { return (uint16_t)(g->oam[at] | g->oam[at + 1] << 8); }
static void set_oam_word(Gb *g, int at, uint16_t v) { g->oam[at] = (uint8_t)v, g->oam[at + 1] = (uint8_t)(v >> 8); }
static void oam_bug_write(Gb *g, uint16_t a) {
    int r = oam_row(g);
    if (a < 0xFE00 || a >= 0xFF00 || r < 8) return;
    uint16_t x = oam_word(g, r), b = oam_word(g, r - 8), c = oam_word(g, r - 4);
    set_oam_word(g, r, (uint16_t)(((x ^ c) & (b ^ c)) ^ c));
    memcpy(g->oam + r + 2, g->oam + r - 6, 6);
}
static void oam_bug_read(Gb *g, uint16_t a) {
    int r = oam_row(g);
    if (a < 0xFE00 || a >= 0xFF00 || r < 8) return;
    uint16_t w0 = oam_word(g, r), w2 = oam_word(g, r - 4), w4 = oam_word(g, r - 8);
    if ((r & 0x18) == 0x08 || (r & 0x18) == 0x18) {
        uint16_t v = (uint16_t)(w4 | (w0 & w2));
        set_oam_word(g, r - 8, v), set_oam_word(g, r, v);
    } else if (r < 0x98) {
        uint16_t w8 = oam_word(g, r - 16), v;
        if ((r & 0x18) == 0x10) v = (uint16_t)((w4 & (w8 | w0 | w2)) | (w8 & w0 & w2));
        else {
            uint16_t w16 = oam_word(g, r - 32);
            if (r == 0x40) {
                uint16_t d = oam_word(g, r - 6), f = oam_word(g, r - 14);
                v = (uint16_t)((w4 & (w16 | w8 | (~d & f) | w2 | w0)) | (w2 & w8 & w16));
            } else if (r == 0x20) v = (uint16_t)((w4 & (w0 | w2 | w8 | w16)) | (w0 & w2 & w8 & w16));
            else if (r == 0x60) v = (uint16_t)((w4 & (w0 | w2 | w8 | w16)) | (w2 & w8 & w16));
            else v = (uint16_t)(w4 | (w0 & w2 & w8 & w16));
        }
        set_oam_word(g, r - 8, v);
        memcpy(g->oam + r - 16, g->oam + r - 8, 8);
        if ((r & 0x18) == 0x00) memcpy(g->oam + r - 32, g->oam + r - 8, 8);
    }
    memcpy(g->oam + r, g->oam + r - 8, 8);
}
void gb_idle_at(GbCpu *c, uint16_t a) {
    Gb *g = c->bus;
    g->address_bus = a;
    tick(g);
    hdma_poll(g);
    oam_bug_write(g, a);
}

/* An HBlank HDMA block is moved in the first CPU cycle after hblank began
 * (the CPU waits), in recompiled code as in the interpreter. */
uint8_t gb_read(GbCpu *c, uint16_t a) {
    Gb *g = c->bus;
    g->address_bus = a;
    tick(g);
    hdma_poll(g);
    oam_bug_read(g, a);
    if (g->dma_on && a >= 0xFE00 && a < 0xFF00) return 0xFF;
    if (dma_conflict(g, a)) {
        int r = dma_redirect(g, a);
        if (r < 0) return 0xFF;
        a = (uint16_t)r;
    }
    if (ppu_owns(g, a, 0)) return 0xFF;
    return bus_read(g, a);
}
void gb_write(GbCpu *c, uint16_t a, uint8_t v) {
    Gb *g = c->bus;
    g->address_bus = a;
    if (a == 0xFF07) {  /* TAC takes effect at the end of the cycle; see timer_tac_write */
        uint16_t d0 = g->div;
        uint8_t old = g->tac;
        tick(g);
        hdma_poll(g);
        timer_tac_write(g, v, d0, old);
        return;
    }
    if (a == 0xFF02) {  /* SC takes effect before the cycle's serial clock edge */
        io_write(g, a, v);
        tick(g);
        hdma_poll(g);
        return;
    }
    tick_with_ppu_write(g, a == 0xFF40 ? v : -1, a == 0xFF43 ? v : -1, a == 0xFF4B ? v : -1,
                        (a >= 0xFF47 && a <= 0xFF49) || (a == 0xFF42 && !g->cgb) ? (a & 0xFF) << 8 | v : -1);
    hdma_poll(g);
    oam_bug_write(g, a);
    if (g->dma_on && a >= 0xFE00 && a < 0xFF00) return;
    if (dma_conflict(g, a)) {  /* SameBoy's GB_write_memory for CGB C/E and DMG */
        int r = dma_redirect(g, a);
        uint16_t src = (uint16_t)(g->dma_src + g->dma_pos);
        if (r < 0) return;
        if (g->cgb && a >= 0xC000 && src < 0xC000) { a = (uint16_t)r; goto write; }
        a = (uint16_t)r;
        if (g->cgb || a >= 0xA000) {
            if (a < 0xA000) g->oam[g->dma_pos - 1] = 0;
            else if (!g->cgb) g->oam[g->dma_pos - 1] &= v;
            if (g->cgb < 2 || a >= 0xA000) return;
        }
    }
write:
    if (!ppu_owns(g, a, 1)) bus_write(g, a, v);
}
void gb_idle(GbCpu *c) {
    Gb *g = c->bus;
    tick(g);
    hdma_poll(g);
}

/* Interrupt entry asks after pushing PC's high byte: that push can change
 * IE (SP = $0000), and then no interrupt is taken (PC = 0). */
uint16_t gb_irq_ack(GbCpu *c) {
    Gb *g = c->bus;
    uint8_t p = g->ie & g->ifl & 0x1F;
    if (!p) return 0x0000;
    int bit = 0;
    while (!(p & 1 << bit)) bit++;
    g->ifl &= (uint8_t)~(1 << bit);
    return (uint16_t)(0x40 + 8 * bit);
}

/* A step: interrupt entry, a halted cycle, or code: a recompiled block when
 * there is one for this PC and bank, else one instruction interpreted. */
void gb_step(Gb *g) {
    if (g->speed_wait) {
        g->cpu.cycles++;
        tick(g);
        g->speed_wait--;
        return;
    }
    GbCpu *c = &g->cpu;
    uint8_t pending = g->ie & g->ifl & 0x1F;
    if (c->halted && !(g->ie & (g->ifl & ~g->if_late) & 0x1F)) {
        /* halted, the CPU keeps reading the opcode at PC; an interrupt that
         * turns up in that cycle wakes it: with IME on the entry follows at
         * once, with IME off the next instruction is fetched in the next
         * cycle (mooneye halt_ime0_nointr_timing, halt_ime1_timing) */
        rd(c, c->pc);
        uint8_t seen = g->ifl & ~g->if_late;
        if (!(g->ie & seen & 0x1F)) return;
        c->halted = 0;
        if (c->ime) gb_cpu_interrupt(c);
        return;
    }
    if (c->halted) c->halted = 0;  /* any enabled interrupt wakes HALT, IME or not */
    if (c->ime && pending) {
        gb_cpu_interrupt(c);
        return;
    }
    uint64_t before = c->cycles;
    int was_stopped = c->stopped;
    GbRecompFn f = NULL;
    if (g->recomp_on && c->pc < 0x8000 && !c->halt_bug && !c->stopped && !c->jammed)
        f = gb_recomp_program->lookup(c->pc, gb_cart_bank(&g->cart, c->pc));
    if (f) {
        if (c->ei) c->ei = 0, c->ime = 1;  /* as gb_cpu_step: EI ends blocks, so only here */
        f(c);
        g->cycles_native += c->cycles - before;
    } else {
        if (g->misses && c->pc < 0x8000 && !c->stopped && !c->jammed)
            g->misses[gb_cart_bank(&g->cart, c->pc) * 0x8000 + c->pc] = 1;
        gb_cpu_step(c);
        g->cycles_interp += c->cycles - before;
    }
    /* HALT with IME off and an interrupt already pending does not halt; the
     * next opcode byte is read twice (the "HALT bug") */
    if (c->halted && !c->ime && (g->ie & g->ifl & 0x1F)) c->halted = 0, c->halt_bug = 1;
    /* STOP without a speed switch, after SameBoy's Core/sm83_cpu.c and
     * Core/display.c (MIT): the DMG's PPU stops and the LCD shows white;
     * the CGB's keeps running but, unless STOP came in mode 3, its VRAM
     * and palette reads are blocked and it draws black (daid stop_instr). */
    if (c->stopped && !was_stopped && !(g->cgb && g->key1)) {
        g->stop_blank = g->cgb && ppu_vmode(g) != 3;
        if (!g->cgb && (g->lcdc & 0x80)) {
            for (int i = 0; i < 160 * 144; i++) g->frame[i] = 0;
            g->frame_count++;
        }
    }
    /* CGB: STOP resets DIV, then the CPU waits at the new speed. */
    if (c->stopped && g->cgb && g->key1) {
        /* With IF & IE pending, SameBoy executes the byte after STOP
         * at the new speed and skips the speed-switch halt. */
        int pending = g->ie & g->ifl & 0x1F;
        if (!pending) {
            idle(c);  /* STOP padding byte and divider-reset cycle */
            idle(c);
        }
        unsigned select = g->tac & 3;
        unsigned bit = TIMER_BIT[select];
        /* Some CGB revisions miss the reset edge on the first high cycle. */
        int late_edge = g->cgb == 2 ? select != 1 : select == 0;
        if (timer_bit(g->div, g->tac) && (!late_edge || (g->div & (bit * 2 - 1)) != bit))
            timer_inc(g);
        g->during_div_write = 1;  /* STOP writes DIV (SameBoy enter_stop_mode) */
        apu_div_changed(g, g->div, 0);
        g->during_div_write = 0;
        if (g->frame_end > c->cycles) {
            uint64_t left = g->frame_end - c->cycles;
            g->frame_end = c->cycles + (g->double_speed ? (left + 1) / 2 : left * 2);
        }
        serial_div(g, g->div, 0);
        g->ppu_switch_tcycles = g->double_speed ? 0 : 6;
        if (!pending) {
            /* shortcut: account for the STOP boundary in whole M-cycles,
             * replace with the five-T-cycle hold when STOP is T-cycle stepped. */
            g->ppu_switch_freeze = g->double_speed ? 4 : 6;
        } else if (!g->double_speed) {
            g->ppu_switch_freeze = 1;
        } else {
            g->ppu_switch_freeze = (g->lcdc & 0x80) && (g->double_speed_alignment & 7) ? 2 : 0;
        }
        g->double_speed ^= 1, g->half = 0, g->div = 0;
        apu_speed_switched(g);
        g->key1 = 0, c->stopped = 0;
        if (!pending) {
            c->pc++;
            g->speed_wait = SPEED_SWITCH_CYCLES + 1;
        }
    }
}

void gb_run_frame(Gb *g) {
    g->frame_end += gb_frame_cycles(g);
    while (g->cpu.cycles < g->frame_end) gb_step(g);
}

void gb_set_pad(Gb *g, uint8_t pad) {
    if (pad & ~g->pad) g->ifl |= INT_JOYPAD, g->cpu.stopped = 0;  /* a new press */
    g->pad = pad;
    if (g->cart.mbc == MBC_7) {
        /* shortcut: one g from digital directions, use continuous input if a motion device is added. */
        g->cart.tilt_dx = (int8_t)(!!(pad & PAD_LEFT) - !!(pad & PAD_RIGHT));
        g->cart.tilt_dy = (int8_t)(!!(pad & PAD_UP) - !!(pad & PAD_DOWN));
    }
}

int gb_load(Gb *g, const uint8_t *rom, size_t size, char *err, size_t errlen) {
    return gb_load_model(g, rom, size, GB_MODEL_AUTO, err, errlen);
}
/* The DMG boot ROM leaves the header's logo in tiles $01-$18, its (R) in
 * tile $19 and both in the map at $9904 (Pan Docs "Power Up Sequence");
 * Mealybug's sprite tests draw with tile $19. */
static void boot_logo(Gb *g) {
    static const uint8_t R[8] = {0x3C, 0x42, 0xB9, 0xA5, 0xB9, 0xA5, 0x42, 0x3C};
    uint8_t *t = g->vram + 0x10;
    for (int i = 0; i < 48; i++) {
        uint8_t b = g->cart.rom_size > 0x133 ? g->cart.rom[0x104 + i] : 0;
        for (int n = 4; n >= 0; n -= 4) {  /* each nibble, each bit doubled, makes two rows */
            uint8_t v = 0;
            for (int k = 3; k >= 0; k--) v = (uint8_t)(v << 2 | ((b >> (n + k)) & 1) * 3);
            t[0] = t[2] = v, t += 4;
        }
    }
    for (int i = 0; i < 8; i++) g->vram[0x190 + 2 * i] = R[i];
    g->vram[0x1910] = 0x19;
    for (int i = 0; i < 12; i++) g->vram[0x1904 + i] = (uint8_t)(1 + i), g->vram[0x1924 + i] = (uint8_t)(13 + i);
}


int gb_load_model(Gb *g, const uint8_t *rom, size_t size, int model, char *err, size_t errlen) {
    memset(g, 0, sizeof *g);
    if (gb_cart_load(&g->cart, rom, size, err, errlen) != 0) return -1;
    GbCpu *c = &g->cpu;
    c->bus = g;
    int color = model == GB_MODEL_CGB || model == GB_MODEL_CGB0 || model == GB_MODEL_AGB || model == GB_MODEL_CGB_E;
    g->cgb = (uint8_t)(color || (model == GB_MODEL_AUTO && (g->cart.rom[0x143] & 0x80)));
    g->compat = (uint8_t)(color && !(g->cart.rom[0x143] & 0x80));
    if (model == GB_MODEL_CGB_E) g->cgb = 2;
    /* what the boot ROM of the model leaves (Pan Docs "Power Up Sequence"): the registers A F B C D E H L, and the
     * DIV counter (mooneye boot_div and boot_regs tests). DMG: F = $B0 with a correct header checksum, else H and C too.
     * div_compat: the counter when the Color boots a DMG game (mooneye's boot_div-A, -cgb0, -cgbABCDE are DMG games). A
     * Color game's DIV is unchecked (no test ROM is a Color game), so it stays what it was. */
    static const struct { uint8_t r[8]; uint16_t div, div_compat; } BOOT[] = {
        [GB_MODEL_DMG]  = {{0x01, 0xB0, 0x00, 0x13, 0x00, 0xD8, 0x01, 0x4D}, 0xABC8, 0},
        [GB_MODEL_MGB]  = {{0xFF, 0xB0, 0x00, 0x13, 0x00, 0xD8, 0x01, 0x4D}, 0xABC8, 0},
        [GB_MODEL_DMG0] = {{0x01, 0x00, 0xFF, 0x13, 0x00, 0xC1, 0x84, 0x03}, 0x182C, 0},
        [GB_MODEL_SGB]  = {{0x01, 0x00, 0x00, 0x14, 0x00, 0x00, 0xC0, 0x60}, 0xD85C, 0},
        [GB_MODEL_SGB2] = {{0xFF, 0x00, 0x00, 0x14, 0x00, 0x00, 0xC0, 0x60}, 0xD84C, 0},
        [GB_MODEL_CGB]  = {{0x11, 0x80, 0x00, 0x00, 0xFF, 0x56, 0x00, 0x0D}, 0x1EA0, 0x2674},
        [GB_MODEL_CGB0] = {{0x11, 0x80, 0x00, 0x00, 0xFF, 0x56, 0x00, 0x0D}, 0x1EA0, 0x2880},
        [GB_MODEL_AGB]  = {{0x11, 0x00, 0x01, 0x00, 0xFF, 0x56, 0x00, 0x0D}, 0x1EA0, 0x2678},
    };
    int m = model == GB_MODEL_CGB_E ? GB_MODEL_CGB : model;
    if (m == GB_MODEL_AUTO) m = g->cgb ? GB_MODEL_CGB : GB_MODEL_DMG;
    c->a = BOOT[m].r[0], c->f = BOOT[m].r[1], c->b = BOOT[m].r[2], c->c = BOOT[m].r[3];
    c->d = BOOT[m].r[4], c->e = BOOT[m].r[5], c->h = BOOT[m].r[6], c->l = BOOT[m].r[7];
    c->sp = 0xFFFE, c->pc = 0x0100;
    g->div = g->compat ? BOOT[m].div_compat : BOOT[m].div;
    /* shortcut: the DMG's serial clock runs a cycle ahead of DIV until DIV is
     * written (mooneye boot_sclk_align vs boot_div and Gambatte's serial tests);
     * replace with the real counters' relation if one is found. */
    g->serial_ofs = g->cgb ? 0 : 4;
    g->serial_clk = (uint16_t)(g->div + g->serial_ofs) >> 8 & 1;
    if (g->cgb) memset(g->bg_pal, 0xFF, sizeof g->bg_pal);  /* the boot ROM leaves the background white */
    if (g->compat) {  /* the boot ROM picked the palettes; B = title checksum (AGB: + 1), DE = $0008, HL = $007C */
        memset(g->obj_pal, 0xFF, sizeof g->obj_pal);
        uint8_t sum = gb_compat_palettes(g);
        c->b = (uint8_t)(sum + (m == GB_MODEL_AGB)), c->d = 0x00, c->e = 0x08, c->h = 0x00, c->l = 0x7C;
        g->opri = 1, g->p1 = 0x30, g->bcps = 0x88, g->ocps = 0x90;  /* the boot ROM wrote 8 and 16 palette bytes */
    }
    g->hdma_left = 0x7F;
    g->tac = 0x00;
    g->ifl = INT_VBLANK;
    g->lcdc = 0x91;
    g->mode = 2;
    /* SameBoy CGB-E reaches the cartridge entry point in VBlank. */
    if (m == GB_MODEL_CGB && !g->compat) {
        g->ly = g->ly_seen = 146;
        g->dot = 177;
        g->mode = g->mode_seen = 1;
    }
    g->dma_reg = 0xFF;
    apu_boot(g);
    g->recomp_on = g->cart.mbc != MBC_6 && gb_recomp_program && gb_recomp_program->rom_hash == gb_rom_hash(g);
    g->io[0x47] = 0xFC, g->io[0x48] = 0xFF, g->io[0x49] = 0xFF;
    /* DMG0 starts in vblank (LY $91); mooneye boot_hwio-dmg0 passes for dots 84-252 of that line, 168 is a pick */
    if (m == GB_MODEL_DMG0) g->ly = 145, g->dot = 168, g->mode = 1;
    if (m == GB_MODEL_SGB || m == GB_MODEL_SGB2) g->p1 = 0x30, g->apu.is_active[0] = 0;  /* the SGB's boot ends on a joypad write, with no boot sound */
    if (!g->cgb) boot_logo(g);
    return 0;
}

void gb_free(Gb *g) { gb_cart_free(&g->cart); }

/* ---- save states: a header, then the Gb struct as it is in memory (the
 * same build reads it back; a field-wise format when states must outlive
 * program updates) ---- */
enum { GB_STATE_VERSION = 3 };  /* raised when what a state holds changes */
uint32_t gb_rom_hash(const Gb *g) {  /* FNV-1a */
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < g->cart.rom_size; i++) h = (h ^ g->cart.rom[i]) * 16777619u;
    return h;
}

int gb_state_save(const Gb *g, const char *path) {
    static Gb copy;  /* without this process's pointers (gb_state_load puts them back): the same moment, the same file */
    copy = *g;
    copy.cart.rom = copy.misses = NULL, copy.cpu.bus = NULL;
    int flash = g->cart.mbc == MBC_6;
    StatePart parts[2] = {{&copy, sizeof copy}, {flash ? gb_mbc6_flash(&g->cart) : NULL, GB_MBC6_STATE_SIZE}};
    return state_file_save(path, "GB", GB_STATE_VERSION + flash, gb_rom_hash(g), parts, flash ? 2 : 1);
}

/* Why the loaded state s cannot run on g's game, or NULL. A state is the
 * machine's struct as saved, so a crafted file can hold any value: what the
 * game and model fix is taken from g, registers are cut to their bits, and
 * positions and clocks are checked (tests/fuzz: fuzz_state_gb). */
static const char *state_bad(const Gb *g, Gb *s) {
    GbCart *c = &s->cart;
    c->rom_size = g->cart.rom_size, c->ram_size = g->cart.ram_size, c->type = g->cart.type, c->mbc = g->cart.mbc;
    c->battery = g->cart.battery, c->has_rtc = g->cart.has_rtc, c->multicart = g->cart.multicart;
    s->cgb = g->cgb, s->compat = g->compat;
    s->double_speed &= 1, s->vbk &= 1, s->svbk &= 7, s->mode &= 3;
    apu_state_fix(&s->apu);
    if (s->dma_pos < 0 || s->dma_pos > 0xA0) return "the OAM DMA out of range";
    if (s->dot < 0 || s->dot > 455 || s->ly > 153) return "the picture's position out of range";
    uint64_t frame = gb_frame_cycles(s);  /* the frame runs to frame_end */
    if (s->cpu.cycles >= 1ull << 56) return "the clocks out of range";  /* centuries: the sum below cannot overflow */
    if (s->frame_end > s->cpu.cycles + 2 * frame) return "the clocks out of step";
    return NULL;
}

int gb_state_load(Gb *g, const char *path, char *err, size_t errlen) {
    int flash = g->cart.mbc == MBC_6;
    Gb *s = malloc(sizeof *s + (flash ? GB_MBC6_STATE_SIZE : 0));
    uint8_t *flash_data = flash && s ? (uint8_t *)(s + 1) : NULL;
    StatePart parts[2] = {{s, sizeof *s}, {flash_data, GB_MBC6_STATE_SIZE}};
    int ok = s && !state_file_load(path, "GB", GB_STATE_VERSION + flash, gb_rom_hash(g), parts, flash ? 2 : 1, err, errlen);
    if (!s) snprintf(err, errlen, "out of memory");
    const char *bad = ok ? state_bad(g, s) : NULL;
    if (bad) ok = 0, snprintf(err, errlen, "a damaged state: %s", bad);
    if (ok) {  /* everything but what belongs to this process: the ROM copy, the CPU's link to its bus,
                * this program's recompiled code and the misses being recorded */
        if (flash) memcpy(gb_mbc6_flash(&g->cart), flash_data, GB_MBC6_STATE_SIZE);
        s->cart.rom = g->cart.rom;
        s->recomp_on = g->recomp_on, s->misses = g->misses;
        *g = *s;
        g->cpu.bus = g;
    }
    free(s);
    return ok ? 0 : -1;
}

void gb_misses_write(const Gb *g, FILE *f) {
    for (size_t i = 0; g->misses && i < gb_miss_slots(g); i++)
        if (g->misses[i]) fprintf(f, "MISS $%04X bank %u\n", (unsigned)(i & 0x7FFF), (unsigned)(i / 0x8000));
}

long gb_misses_merge(Gb *g, const char *path) {
    size_t slots = gb_miss_slots(g);
    uint8_t *listed = calloc(slots, 1);
    FILE *f = fopen(path, "r");
    char line[128];
    unsigned pc, bank;
    while (listed && f && fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x bank %u", &pc, &bank) == 2 && pc < 0x8000 && (size_t)bank * 0x8000 + pc < slots)
            listed[bank * 0x8000 + pc] = 1;
    if (f) fclose(f);
    long fresh = 0;
    for (size_t i = 0; listed && i < slots; i++) {
        fresh += g->misses[i] && !listed[i];
        g->misses[i] |= listed[i];
    }
    free(listed);
    return fresh;
}
