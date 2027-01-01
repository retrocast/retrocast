/* The VDP (vdp.h). Sources: Charles MacDonald's genvdp.txt, plutiedev.com,
 * the Sega Retro wiki and Genesis Plus GX's behaviour, from memory
 * (docs/sources.md); checked by systems/genesis/tests/md_tests.c and the contact
 * sheet of the licensed set, and by Nemesis' VDP test ROM. */
#include <stdint.h>
#include <string.h>

#include "md.h"

#define R(n) (m->vdp.reg[n])

static int h40(const Md *m) { return R(12) & 1; }
int vdp_height(const Md *m) { return m->pal && (R(1) & 8) ? 240 : 224; }
static int display_on(const Md *m) { return R(1) & 0x40; }

static uint16_t vram16(const Vdp *d, uint32_t a) {
    a &= 0xFFFE;
    return (uint16_t)(d->vram[a] << 8 | d->vram[a + 1]);
}

/* ---- interrupts: VINT level 6, HINT level 4 ---- */
static void update_ipl(Md *m) {
    Vdp *d = &m->vdp;
    m->cpu.ipl = (uint8_t)(d->vint && !d->vint_at && (R(1) & 0x20) ? 6 : d->hint && (R(0) & 0x10) ? 4 : 0);
}
/* The acknowledge clears what is asserted then, V before H, whatever level
 * the 68000 took (BlastEm's vdp_int_ack; Fatal Rewind depends on it). */
void vdp_iack(Md *m, int level) {
    (void)level;
    if (m->vdp.vint && !m->vdp.vint_at && (R(1) & 0x20)) m->vdp.vint = 0;
    else if (m->vdp.hint && (R(0) & 0x10)) m->vdp.hint = 0;
    update_ipl(m);
}

/* ---- the timeline: line and position in it ---- */
static int line_now(const Md *m) { return (int)((md_now(m) - m->frame_start) / MD_LINE_CLOCKS); }
/* Mode 5 counts, relative to H=0. H40's HSYNC uses a slower pixel clock. */
static const uint16_t sync_end[] = {
    19, 39, 59, 79, 97, 117, 137, 157, 175,
    195, 215, 235, 253, 273, 293, 313
};

static unsigned h_pos(int wide, unsigned p) {
    if (!wide) {
        unsigned i = p / 20;
        return i < 148 ? i : i - 148 + 233;
    }
    if (p < 183 * 16) return p / 16;
    if (p < 184 * 16) return 229;
    if (p >= MD_LINE_CLOCKS - 9 * 16) return 247 + (p - (MD_LINE_CLOCKS - 9 * 16)) / 16;
    p -= 184 * 16;
    unsigned slot = 0;
    while (slot < sizeof sync_end / sizeof *sync_end && p >= sync_end[slot]) slot++;
    return 230 + slot;
}

static int h_now(const Md *m) {
    return (int)h_pos(h40(m), (unsigned)((md_now(m) - m->frame_start) % MD_LINE_CLOCKS));
}

static unsigned h_start(int wide, unsigned slot) {
    if (!wide) return (slot >= 233 ? slot - 233 + 148 : slot) * 20;
    if (slot < 183) return slot * 16;
    if (slot == 229) return 183 * 16;
    if (slot == 230) return 184 * 16;
    if (slot < 247) return 184 * 16 + sync_end[slot - 231];
    return MD_LINE_CLOCKS - (256 - slot) * 16;
}
/* the V counter steps MD_LINE_CHANGE clocks before our line boundary, with HINT */
static int v_line(const Md *m) { return (int)((md_now(m) + MD_LINE_CHANGE - m->frame_start) / MD_LINE_CLOCKS); }
static int v_count(const Md *m, int line) {
    if (m->pal) return (line <= (vdp_height(m) == 240 ? 0x10A : 0x102) ? line : line + 0xC7) & 0xFF;
    return (line <= 0xEA ? line : line - 6) & 0xFF;  /* shortcut: interlace counts are not modelled */
}

static void raster_run(Md *m, uint64_t until);
static void raster_changed(Md *m);
static void cram_dot(Md *m, uint16_t color, uint64_t at);

/* ---- the data port ---- */
static void put(Md *m, uint16_t addr, uint8_t code, uint16_t v, uint64_t at) {
    Vdp *d = &m->vdp;
    unsigned i = addr >> 1 & 0x3F;
    switch (code & 0xF) {
    case 3:
        raster_run(m, at);
        d->cram[i] = v & 0x0EEE;
        cram_dot(m, d->cram[i], at);
        break;
    case 5:
        if (i < 40 && d->vsram[i] != (v & 0x07FF)) { raster_run(m, at); d->vsram[i] = v & 0x07FF; raster_changed(m); }
        break;
    }
}
static unsigned sat_base(const Md *m) {
    return (unsigned)(R(5) & (h40(m) ? 0x7E : 0x7F)) << 9;
}

static void put_vram_byte(Md *m, uint16_t addr, uint8_t v, uint64_t at) {
    raster_run(m, at);
    m->vdp.vram[addr] = v;
    unsigned offset = addr - sat_base(m);
    if (offset < sizeof m->vdp.sat_cache * 2 && !(offset & 4))
        m->vdp.sat_cache[(offset >> 3) * 4 + (offset & 3)] = v;
    raster_changed(m);
}

static uint64_t fifo_slot(const Md *m, uint64_t after);
static unsigned dma_length(const Md *m) { unsigned n = R(19) | R(20) << 8; return n ? n : 0x10000; }

static void copy_slot(Md *m) {
    Vdp *d = &m->vdp;
    unsigned src = R(21) | R(22) << 8;
    if (!d->copy_write) {
        d->copy_byte = d->vram[src ^ 1];
        d->copy_write = 1;
    } else {
        raster_run(m, d->copy_next);
        d->vram[d->addr ^ 1] = d->copy_byte;  /* internal writes bypass the SAT cache */
        raster_changed(m);
        d->copy_write = 0;
        d->addr = (uint16_t)(d->addr + R(15));
        if (++R(21) == 0) ++R(22);
        unsigned left = dma_length(m) - 1;
        R(19) = (uint8_t)left;
        R(20) = (uint8_t)(left >> 8);
        if (!left) {
            d->copy_next = 0;
            d->code &= 0xF;
            return;
        }
    }
    d->copy_next = fifo_slot(m, d->copy_next);
}

static void copy_run(Md *m, uint64_t until) {
    while (m->vdp.copy_next && m->vdp.copy_next <= until) copy_slot(m);
}

static void fill_slot(Md *m) {
    Vdp *d = &m->vdp;
    unsigned last = (d->fifo_w - 1) & 3;
    uint8_t code = d->fifo[last].code;
    if ((code & 0xF) == 1) {
        put_vram_byte(m, d->addr ^ 1, (uint8_t)(d->fifo[last].value >> 8), d->fill_next);
    } else put(m, d->addr, code, d->fifo[d->fifo_w].value, d->fill_next);
    d->addr = (uint16_t)(d->addr + R(15));
    if (++R(21) == 0) ++R(22);
    unsigned left = dma_length(m) - 1;
    R(19) = (uint8_t)left;
    R(20) = (uint8_t)(left >> 8);
    if (!left) {
        d->fill_next = 0;
        d->code &= 0xF;
    } else {
        d->fill_next = fifo_slot(m, d->fill_next);
    }
}

/* The FIFO (BlastEm's fifo_entry): a data port write waits in it, with the
 * address and code it was written with, until its access slot; the 68000
 * waits when all 4 are taken. Its words stay after they are written: a CRAM,
 * VSRAM or 8-bit VRAM read fills the bits memory lacks from the entry
 * written next (Nemesis' FIFO Buffer Size test). */
static void fifo_run(Md *m, uint64_t until) {
    Vdp *d = &m->vdp;
    while (d->fifo_n) {
        unsigned o = (d->fifo_w - d->fifo_n) & 3;
        uint64_t at = d->fifo[o].done;
        uint64_t low_at = d->fifo[o].low_at;
        if (low_at) {
            if (low_at > until) break;
            copy_run(m, low_at - 1);
            if (d->copy_next == low_at) d->copy_next = fifo_slot(m, low_at);
            put_vram_byte(m, d->fifo[o].addr ^ 1, (uint8_t)d->fifo[o].value, low_at);
            d->fifo[o].low_at = 0;
        }
        if (at > until) break;
        if (at) copy_run(m, at - 1);
        if (d->copy_next && d->copy_next == at) d->copy_next = fifo_slot(m, at);
        if ((d->fifo[o].code & 0xF) == 1)
            put_vram_byte(m, d->fifo[o].addr, (uint8_t)(d->fifo[o].value >> 8), at);
        else put(m, d->fifo[o].addr, d->fifo[o].code, d->fifo[o].value, at);
        d->fifo_n--;
        if (!d->fifo_n && (d->fill || d->fill_next)) {
            d->fill = 0;
            d->fill_next = fifo_slot(m, at);
        }
    }
    copy_run(m, until);
    if (!d->fifo_n)
        while (d->fill_next && d->fill_next <= until) fill_slot(m);
}

/* The 68000 waits for the FIFO to empty. */
static void fifo_wait(Md *m) {
    Vdp *d = &m->vdp;
    fifo_run(m, md_now(m));
    if (!d->fifo_n) return;
    uint64_t last = d->fifo[(d->fifo_w - 1) & 3].done;
    if (last > md_now(m)) m->cpu.cycles = (last + 6) / 7;
    fifo_run(m, last);
}

/* External access slots between the display fetches (BlastEm's mode 5 schedule). */
static uint64_t fifo_slot(const Md *m, uint64_t after) {
    static const uint16_t h32_slots[] = {
        40, 200, 360, 680, 840, 1000, 1320, 1480, 1640, 1960, 2120, 2280,
        2580, 2600, 2900, 3160
    };
    static const uint16_t h40_slots[] = {
        32, 160, 288, 544, 672, 800, 1056, 1184, 1312, 1568, 1696, 1824,
        2080, 2208, 2336, 2576, 2592, 2983
    };
    int wide = h40(m);
    const uint16_t *slots = wide ? h40_slots : h32_slots;
    unsigned count = wide ? sizeof h40_slots / sizeof *h40_slots : sizeof h32_slots / sizeof *h32_slots;
    uint64_t elapsed = after - m->frame_start;
    unsigned pos = (unsigned)(elapsed % MD_LINE_CLOCKS);
    uint64_t start = after - pos;
    unsigned lines = m->pal ? 313 : 262;
    unsigned line = (unsigned)(elapsed / MD_LINE_CLOCKS % lines);
    for (;;) {
        if (display_on(m) && line < (unsigned)vdp_height(m)) {
            for (unsigned i = 0; i < count; i++)
                if (slots[i] > pos) return start + slots[i];
        } else {
            for (unsigned slot = h_pos(wide, pos); slot < 256; slot++) {
                if (slot == (wide ? 183u : 148u)) slot = wide ? 229 : 233;
                int refresh = wide ? slot == 26 || slot == 59 || slot == 90 || slot == 122 || slot == 154 || slot == 250
                                   : slot == 19 || slot == 51 || slot == 83 || slot == 115 || slot == 243;
                unsigned at = h_start(wide, slot);
                if (!refresh && at > pos) return start + at;
            }
        }
        start += MD_LINE_CLOCKS;
        line = (line + 1) % lines;
        /* Slot 0 also accepts a transfer in blanking. */
        if (!display_on(m) || line >= (unsigned)vdp_height(m)) return start;
        pos = 0;
    }
}

static void fifo_push(Md *m, uint16_t v, uint64_t now) {
    Vdp *d = &m->vdp;
    /* VRAM words occupy two external slots. */
    fifo_run(m, now);
    if (d->fifo_n == 4) {
        uint64_t t = d->fifo[d->fifo_w].done;
        uint64_t wait = (t + 6) / 7;
        if (wait > m->cpu.cycles) m->cpu.cycles = wait;
        now = wait * 7;
        fifo_run(m, now);
    }
    uint64_t last = d->fifo_n ? d->fifo[(d->fifo_w - 1) & 3].done : 0;
    uint64_t done = fifo_slot(m, last > now ? last : now);
    d->fifo[d->fifo_w].low_at = 0;
    if ((d->code & 0xF) == 1) {
        d->fifo[d->fifo_w].low_at = done;
        done = fifo_slot(m, done);
    }
    d->fifo[d->fifo_w].done = done;
    d->fifo[d->fifo_w].addr = d->addr, d->fifo[d->fifo_w].value = v, d->fifo[d->fifo_w].code = d->code;
    d->fifo_w = (d->fifo_w + 1) & 3, d->fifo_n++;
    d->addr = (uint16_t)(d->addr + R(15));
}

static uint16_t data_read(Md *m) {
    Vdp *d = &m->vdp;
    fifo_wait(m);
    unsigned i = d->addr >> 1 & 0x3F;
    uint16_t v, rest = d->fifo[d->fifo_w].value;  /* the bits memory lacks */
    switch (d->code & 0xF) {
    case 0: v = vram16(d, d->addr); break;
    case 4: v = (uint16_t)((i < 40 ? d->vsram[i] : d->vsram[0]) | (rest & 0xF800)); break;
    case 8: v = (uint16_t)(d->cram[i] | (rest & ~0x0EEE)); break;
    case 0xC: v = (uint16_t)(d->vram[d->addr ^ 1] | (rest & 0xFF00)); break;  /* 8-bit VRAM read (undocumented) */
    default: v = 0;
    }
    d->addr = (uint16_t)(d->addr + R(15));
    return v;
}

/* ---- DMA ---- */
static void dma_68k(Md *m) {
    Vdp *d = &m->vdp;
    uint32_t src = (uint32_t)(R(23) & 0x7F) << 17 | R(22) << 9 | R(21) << 1;
    unsigned n = dma_length(m);
    for (unsigned k = 0; k < n; k++) {
        m->cpu.cycles += 3;  /* one source word per VDP slot, rounded to 68000 clocks */
        uint16_t value = md_read16(m, src);
        fifo_push(m, value, md_now(m));
        src = (src & 0xFE0000) | ((src + 2) & 0x1FFFF);  /* the source wraps within 128 KB */
    }
    R(19) = R(20) = 0;
    R(21) = (uint8_t)(src >> 1), R(22) = (uint8_t)(src >> 9);
    /* The CPU gets its bus back while the queued words finish writing. */
    d->code &= 0xF;
}

/* ---- the ports ---- */
uint16_t vdp_port_read(Md *m, uint32_t a) {
    Vdp *d = &m->vdp;
    a &= 0x1E;
    if (a < 4) {
        d->pending = 0;
        return data_read(m);
    }
    int line = line_now(m), h = h_now(m);
    if (a < 8) {  /* status; the upper 6 bits are open bus */
        int hblank = h40(m) ? h >= 0xB3 || h < 0x06 : h >= 0x93 || h < 0x05;
        fifo_run(m, md_now(m));
        raster_run(m, md_now(m));
        uint16_t s = (uint16_t)((m->cpu.irc & 0xFC00) | (d->fifo_n == 0) << 9 | (d->fifo_n == 4) << 8 | d->vint << 7 | d->spr_status | d->odd << 4 |
                                (line >= vdp_height(m) || !display_on(m)) << 3 | hblank << 2 |
                                (d->fill_next || d->fill || d->copy_next) << 1 | m->pal);
        d->pending = 0;
        d->spr_status = 0;
        return s;
    }
    if ((R(1) & 4) && (R(0) & 2)) return d->hv_latch;
    return (uint16_t)(v_count(m, v_line(m)) << 8 | h);
}

void vdp_port_write(Md *m, uint32_t a, uint16_t v, uint64_t now) {
    Vdp *d = &m->vdp;
    a &= 0x1E;
    if (a < 4) {
        fifo_push(m, v, now);
        d->pending = 0;
        return;
    }
    if (a >= 8) return;
    fifo_run(m, now);
    if (d->pending) {  /* the second word: address bits 15-14, code bits 5-2 (5 only with DMA enabled) */
        d->pending = 0;
        d->addr_latch = (uint16_t)((v & 3) << 14);
        d->addr = (uint16_t)((d->addr & 0x3FFF) | d->addr_latch);
        uint8_t keep = R(1) & 0x10 ? 0x03 : 0x23;
        d->code = (uint8_t)((d->code & keep) | (v >> 2 & 0x3C & ~keep));
        if (!(d->code & 0x20)) d->fill = 0;
        if ((d->code & 0x20) && (R(1) & 0x10)) {
            unsigned mode = R(23) >> 6;
            d->fill = mode == 2;
            d->fill_next = d->copy_next = 0;
            switch (mode) {
            case 2: break;
            case 3:
                d->copy_write = 0;
                d->copy_next = fifo_slot(m, now);
                break;
            default: dma_68k(m);
            }
        }
    } else {  /* the first word: address bits 13-0, code bits 1-0; a register write sets them too
               * (BlastEm's vdp_control_port_write; Nemesis' Register Writes and Code Reg) */
        d->addr = (uint16_t)(d->addr_latch | (v & 0x3FFF));
        d->code = (uint8_t)((d->code & 0x3C) | v >> 14);
        if ((v & 0xC000) != 0x8000) {
            d->pending = (R(1) & 4) != 0;  /* mode 4 takes one word */
            return;
        }
        unsigned r = v >> 8 & 0x1F;
        if (r == 0 && (v & 2) && !(R(0) & 2))
            d->hv_latch = (uint16_t)(v_count(m, v_line(m)) << 8 | h_now(m));
        if (r < (R(1) & 4 ? 24u : 11u)) {  /* mode 4: the SMS registers only */
            const unsigned video_regs = 0x738BF;  /* R0-5, R7, R11-13 and R16-18 */
            int changed = R(r) != (uint8_t)v && (video_regs & (1u << r));
            if (changed) raster_run(m, now);
            R(r) = (uint8_t)v;
            if (changed && r != 7) raster_changed(m);  /* R7, the backdrop, is read as pixels are emitted */
        }
        uint8_t was = m->cpu.ipl;
        update_ipl(m);
        if (m->cpu.ipl > was && !m->cpu.ipl_late) m->cpu.ipl_late = (uint8_t)(was + 1);  /* a raise is seen one instruction later */
    }
}

/* ---- drawing ---- */
/* A tile row's 8 pixels as decode_row gives them, kept while the next pixel
 * is in the same row of the same name table entry. */
typedef struct { uint32_t key; uint8_t px[8]; } Row;

/* Row y of name table entry e (flips applied), x 0-7, from its 4 bytes. A
 * pixel as the layers give it: bit 7 priority, bits 5-4 palette, 3-0 colour
 * (0: transparent). */
/* Interlace mode 2 (Sonic 2's two players): tiles are 8x16, 64 bytes, and
 * planes, the window and sprites count lines of both fields (th 16). */
static int th(const Md *m) { return (R(12) & 6) == 6 ? 16 : 8; }

static void decode_row(const Vdp *d, uint16_t e, int y, int h, uint8_t px[8]) {
    if (e & 0x1000) y ^= h - 1;
    uint32_t at = (e & 0x7FFu) * (uint32_t)h * 4 + (uint32_t)y * 4;
    uint8_t high = (uint8_t)((e >> 8 & 0x80) | (e >> 9 & 0x30));
    for (int k = 0; k < 4; k++) {
        uint8_t b = d->vram[(at + (uint32_t)k) & 0xFFFF];
        int x = e & 0x0800 ? 7 - 2 * k : 2 * k, step = e & 0x0800 ? -1 : 1;
        px[x] = (uint8_t)(high | b >> 4);
        px[x + step] = (uint8_t)(high | (b & 0xF));
    }
}

static const uint8_t *tile_row(const Vdp *d, Row *r, uint16_t e, int y, int h) {
    uint32_t key = (uint32_t)e << 4 | (uint32_t)y;
    if (r->key != key) {
        r->key = key;
        decode_row(d, e, y, h, r->px);
    }
    return r->px;
}

static int cells(int code) { return code == 3 ? 128 : code == 1 ? 64 : 32; }  /* 2 is not valid: 32 */

static void plane(const Md *m, int line, int b, uint8_t *out, int from, int w) {
    const Vdp *d = &m->vdp;
    int pw = cells(R(16) & 3), ph = cells(R(16) >> 4 & 3);
    uint32_t nt = b ? (uint32_t)(R(4) & 7) << 13 : (uint32_t)(R(2) & 0x38) << 10;
    int hs = m->scan.hscroll[b] & 0x3FF;
    int h = th(m), sh = h == 16 ? 4 : 3, fl = h == 16 ? line * 2 + d->odd : line;  /* fl: the line in the field's units */
    /* Whole-plane scroll keeps the same name table row for the full span.
     * Decode complete tiles straight into the scanline, clipping only the edges. */
    if (!(R(11) & 4)) {
        int py = (fl + m->scan.vscroll[b]) & (ph * h - 1);
        uint32_t base = nt + (uint32_t)((py >> sh) * pw) * 2;
        int offset = (from - hs) & 7;
        for (int x = from - offset; x < w; x += 8) {
            unsigned column = (unsigned)(x - hs) >> 3 & (unsigned)(pw - 1);
            uint16_t entry = vram16(d, base + column * 2);
            if (x >= from && x + 8 <= w) {
                decode_row(d, entry, py & (h - 1), h, out + x);
            } else {
                uint8_t row[8];
                decode_row(d, entry, py & (h - 1), h, row);
                int start = x < from ? from : x;
                int end = x + 8 > w ? w : x + 8;
                memcpy(out + start, row + (start - x), (size_t)(end - start));
            }
        }
        return;
    }
    for (int x = from; x < w;) {  /* a run of pixels from one tile row */
        /* per 2-cell column of the screen. shortcut: the partly shown column of a fine scroll is not special */
        int vs = d->vsram[(x >> 4) * 2 + b] & (h == 16 ? 0x7FF : 0x3FF);
        int px = (x - hs) & (pw * 8 - 1), py = (fl + vs) & (ph * h - 1);
        uint8_t row[8];
        decode_row(d, vram16(d, nt + (uint32_t)((py >> sh) * pw + (px >> 3)) * 2), py & (h - 1), h, row);
        int n = 8 - (px & 7);
        if (n > 16 - (x & 15)) n = 16 - (x & 15);  /* the next column's scroll */
        if (n > w - x) n = w - x;
        memcpy(out + x, row + (px & 7), (size_t)n);
        x += n;
    }
}

static void window(const Md *m, int line, uint8_t *a, int from, int w) {
    const Vdp *d = &m->vdp;
    int wv = (R(18) & 0x1F) * 8, wh = (R(17) & 0x1F) * 16;
    int all = R(18) & 0x80 ? line >= wv : line < wv;
    if (!all) {
        if (R(17) & 0x80) {
            if (from < wh) from = wh;
        } else if (w > wh) w = wh;
    }
    if (from >= w) return;
    int wide = h40(m);
    uint32_t nt = (uint32_t)(R(3) & (wide ? 0x3C : 0x3E)) << 10;
    int h = th(m), fl = h == 16 ? line * 2 + d->odd : line;
    uint32_t row_addr = nt + (uint32_t)(fl / h) * (wide ? 128u : 64u);
    for (int x = from; x < w;) {
        uint8_t row[8];
        decode_row(d, vram16(d, row_addr + (unsigned)(x >> 3) * 2), fl & (h - 1), h, row);
        int n = 8 - (x & 7);
        if (n > w - x) n = w - x;
        memcpy(a + x, row + (x & 7), (size_t)n);
        x += n;
    }
}

static void sprites(Md *m, int line, uint8_t *out, int w) {
    Vdp *d = &m->vdp;
    unsigned sat = sat_base(m);
    int max = h40(m) ? 80 : 64, per_line = h40(m) ? 20 : 16, dots = w;  /* dots: sprite pixels a line can fetch */
    int n = 0, masked = 0, shown = 0, idx = 0;
    int h = th(m), fl = h == 16 ? line * 2 + d->odd : line;  /* interlace 2: Y has 10 bits, 256 above the top */
    memset(out, 0, (size_t)w);
    for (int count = 0; count < max; count++) {
        uint32_t e = sat + (uint32_t)idx * 8;
        const uint8_t *cached = d->sat_cache + idx * 4;
        int yraw = cached[0] << 8 | cached[1], size = cached[2];
        int y = h == 16 ? (yraw & 0x3FF) - 256 : (yraw & 0x1FF) - 128;
        int wc = (size >> 2 & 3) + 1, hc = (size & 3) + 1, link = cached[3] & 0x7F;
        if (fl >= y && fl < y + hc * h) {
            if (++n > per_line) { d->spr_status |= 0x40; break; }
            uint16_t attr = vram16(d, e + 4);
            int x = vram16(d, e + 6) & 0x1FF;
            if (x == 0) masked |= shown;  /* x = 0 hides the rest of the line, after another sprite */
            else shown = 1;
            int row = fl - y;
            if (attr & 0x1000) row = hc * h - 1 - row;
            Row r = {UINT32_MAX, {0}};
            for (int i = 0; i < wc * 8; i++) {
                if (dots-- <= 0) { d->spr_status |= 0x40; return; }
                int col = attr & 0x0800 ? wc * 8 - 1 - i : i, sx = x - 128 + i;
                if (masked || sx < 0 || sx >= w) continue;
                uint16_t t = (uint16_t)((attr & 0xF800) | ((attr + (col >> 3) * hc + row / h) & 0x7FF));
                uint8_t p = tile_row(d, &r, t & 0xE7FF, row & (h - 1), h)[col & 7];  /* flips already applied */
                if (!(p & 0xF)) continue;
                if (out[sx] & 0xF) d->spr_status |= 0x20;  /* the first sprite in the list stays in front */
                else out[sx] = p;
            }
        }
        if (!link || link >= max) break;
        idx = link;
    }
}

/* Mode 5 uses a 15-level DAC. Normal selects every other level;
 * shadow and highlight select the lower and upper eight, respectively. */
static uint32_t level_rgb(uint16_t c, int shade) {
    static const uint8_t level[] = {0, 27, 49, 71, 87, 103, 119, 130, 146, 157, 174, 190, 206, 228, 255};
    uint32_t out = 0;
    for (int i = 0; i < 3; i++) {
        unsigned v = c >> (1 + 4 * i) & 7;
        unsigned index = shade == 1 ? 2 * v : shade == 0 ? v : 7 + v;
        out |= (uint32_t)level[index] << (16 - 8 * i);
    }
    return out;
}

static uint32_t rgb(uint16_t c, int shade) {
    static uint32_t table[3][512];  /* level_rgb of each 9-bit colour, worked out once */
    if (!table[1][511])
        for (int s = 0; s < 3; s++)
            for (unsigned i = 0; i < 512; i++)
                table[s][i] = level_rgb((uint16_t)((i & 7) << 1 | (i >> 3 & 7) << 5 | (i >> 6) << 9), s);
    return table[shade][(c >> 1 & 7) | (c >> 5 & 7) << 3 | (c >> 9 & 7) << 6];
}

static void emit_pixels(Md *m, int line, int from, int w) {
    Vdp *d = &m->vdp;
    VdpScanline *scan = &m->scan;
    uint32_t *out = d->fb + line * 320;
    uint8_t bg = R(7) & 0x3F;
    if (!display_on(m)) {
        uint32_t color = rgb(d->cram[bg], 1);
        for (int x = from; x < w; x++) out[x] = m->expansion ?
            m->expansion->pixel(m->expansion->context, (unsigned)x, scan->width, color, 1) : color;
        return;
    }
    const uint8_t *a = scan->a, *b = scan->b, *s = scan->sprites;
    int sh = R(12) & 8;
    if (!sh) {  /* no shadow or highlight: this line's 64 colours, looked up once */
        uint32_t color[64];
        for (int i = 0; i < 64; i++) color[i] = rgb(d->cram[i], 1);
        for (int x = from; x < w; x++) {
            uint8_t A = a[x], B = b[x], S = s[x];
            uint8_t top = S & 0xF && S & 0x80 ? S : A & 0xF && A & 0x80 ? A : B & 0xF && B & 0x80 ? B
                        : S & 0xF ? S : A & 0xF ? A : B & 0xF ? B : bg;
            int blanked = x < 8 && (R(0) & 0x20);
            if (blanked) top = bg;
            out[x] = m->expansion ?
                m->expansion->pixel(m->expansion->context, (unsigned)x, scan->width,
                                    color[top & 0x3F], blanked || !((A | B | S) & 15)) : color[top & 0x3F];
        }
        return;
    }
    for (int x = from; x < w; x++) {
        uint8_t A = a[x], B = b[x], S = s[x];
        int op = sh && (S & 0x3E) == 0x3E ? S & 0x3F : 0;  /* palette 3, colours 14 and 15: highlight, shadow */
        if (op) S = 0;
        uint8_t top = S & 0xF && S & 0x80 ? S : A & 0xF && A & 0x80 ? A : B & 0xF && B & 0x80 ? B
                    : S & 0xF ? S : A & 0xF ? A : B & 0xF ? B : bg;
        int blanked = x < 8 && (R(0) & 0x20);
        if (blanked) top = bg;
        int shade = 1;
        if (sh) {
            shade = (A | B) & 0x80 ? 1 : 0;  /* low-priority planes are shadowed */
            if (top == S && (S & 0x80 || (S & 0xF) == 0xE)) shade = 1;  /* nor are high sprites and colour 14 */
            if (op) shade = op == 0x3E ? (shade < 2 ? shade + 1 : 2) : 0;
        }
        uint32_t color = rgb(d->cram[top & 0x3F], shade);
        out[x] = m->expansion ?
            m->expansion->pixel(m->expansion->context, (unsigned)x, scan->width,
                                color, blanked || !((A | B | S) & 15)) : color;
    }
}

/* Advance the raster before changing a register or committing a memory write.
 * Use the active-pixel rate (8/10 master clocks) and the left edge after the
 * left border. Fetch each two-cell column once, independently of palette
 * changes, and keep whole-plane scroll and the sprite row for the line. */
/* The line's whole-plane scroll and sprite row; hscroll and vscroll go to scan's
 * fields given (the line's own or the next line's). */
static void sample(Md *m, int line, uint16_t *hscroll, uint16_t *vscroll, uint8_t *spr, int width) {
    unsigned mode = R(11) & 3;
    unsigned mask = mode == 3 ? 255 : mode == 2 ? 248 : mode == 1 ? 7 : 0;
    uint32_t table = (uint32_t)(R(13) & 0x3F) << 10;
    for (unsigned p = 0; p < 2; p++) {
        hscroll[p] = vram16(&m->vdp, table + ((unsigned)line & mask) * 4 + p * 2);
        vscroll[p] = m->vdp.vsram[p];
    }
    if (display_on(m)) sprites(m, line, spr, width);
    else memset(spr, 0, (size_t)width);
}
static void line_sample(Md *m, int line, VdpScanline *scan, int width) {
    scan->width = (uint16_t)width;
    sample(m, line, scan->hscroll, scan->vscroll, scan->sprites, width);
}

static void raster_run(Md *m, uint64_t until) {
    VdpScanline *scan = &m->scan;
    int line = m->line;
    if (line >= vdp_height(m)) return;
    uint64_t start = m->frame_start + (uint64_t)line * MD_LINE_CLOCKS;
    int wide = scan->width ? scan->width == 320 : h40(m);
    unsigned dot = wide ? 8 : 10;
    start += 25 * dot;
    if (until <= start) return;
    unsigned width = wide ? 320 : 256;
    uint64_t elapsed = until - start;
    unsigned end = elapsed >= width * dot ? width : (unsigned)(elapsed + dot - 1) / dot;
    if (end <= scan->x) return;
    if (!scan->width) line_sample(m, line, scan, (int)width);  /* an older state: no fetch made at the V step */
    unsigned fetch = (end + 15) & ~15u;
    if (fetch > scan->fetched) {
        plane(m, line, 1, scan->b, scan->fetched, (int)fetch);
        plane(m, line, 0, scan->a, scan->fetched, (int)fetch);
        window(m, line, scan->a, scan->fetched, (int)fetch);
        scan->fetched = (uint16_t)fetch;
    }
    emit_pixels(m, line, scan->x, (int)end);
    scan->x = (uint16_t)end;
}

/* A CRAM write drives the colour bus for one visible dot, independent
 * of which palette entry the planes are using (BlastEm's write_cram). */
static void cram_dot(Md *m, uint16_t color, uint64_t at) {
    VdpScanline *scan = &m->scan;
    unsigned width = scan->width ? scan->width : h40(m) ? 320 : 256;
    unsigned dot = width == 320 ? 8 : 10;
    uint64_t start = m->frame_start + (uint64_t)m->line * MD_LINE_CLOCKS + 25 * dot;
    if (m->line >= vdp_height(m) || at < start || at - start >= width * dot) return;
    unsigned x = (unsigned)(at - start) / dot;
    raster_run(m, at + 1);
    m->vdp.fb[m->line * 320 + x] = rgb(color, 1);
}

/* After raster_run and a change to what the planes show: the columns not yet drawn
 * are fetched again. Before the line's first pixel the fetch made at the V step
 * stands, as when the whole line was drawn there. */
static void raster_changed(Md *m) {
    VdpScanline *scan = &m->scan;
    if (scan->x == 0 || scan->x >= scan->width) return;
    unsigned from = (scan->x + 15u) & ~15u;
    if (from < scan->fetched) scan->fetched = (uint16_t)from;
}

void vdp_finish_line(Md *m, uint64_t end) {
    fifo_run(m, end);
    raster_run(m, end);
    VdpScanline *scan = &m->scan;
    scan->x = scan->fetched = scan->width = 0;
    if (scan->next_width) {  /* the next line as fetched at the V counter step */
        scan->width = scan->fetched = scan->next_width;
        memcpy(scan->hscroll, scan->next_hscroll, sizeof scan->hscroll);
        memcpy(scan->vscroll, scan->next_vscroll, sizeof scan->vscroll);
        memcpy(scan->a, scan->next_a, sizeof scan->a);
        memcpy(scan->b, scan->next_b, sizeof scan->b);
        memcpy(scan->sprites, scan->next_sprites, sizeof scan->sprites);
        scan->next_width = 0;
    }
}

/* The next line fetched whole where the V counter steps (BlastEm's LINE_CHANGE), before
 * its HINT is taken: a handler's writes reach the line after, unless made while it is drawn. */
static void fetch_next(Md *m, int next) {
    VdpScanline *scan = &m->scan;
    int width = h40(m) ? 320 : 256;
    sample(m, next, scan->next_hscroll, scan->next_vscroll, scan->next_sprites, width);
    /* plane() reads the line's scroll from scan: fetch with the next line's in place */
    uint16_t hs[2], vs[2];
    memcpy(hs, scan->hscroll, sizeof hs), memcpy(vs, scan->vscroll, sizeof vs);
    memcpy(scan->hscroll, scan->next_hscroll, sizeof hs), memcpy(scan->vscroll, scan->next_vscroll, sizeof vs);
    plane(m, next, 1, scan->next_b, 0, width);
    plane(m, next, 0, scan->next_a, 0, width);
    window(m, next, scan->next_a, 0, width);
    memcpy(scan->hscroll, hs, sizeof hs), memcpy(scan->vscroll, vs, sizeof vs);
    scan->next_width = (uint16_t)width;
}

/* ---- the frame ---- */
void vdp_vint_raise(Md *m) { m->vdp.vint_at = 0; update_ipl(m); }

void vdp_vblank(Md *m) {
    Vdp *d = &m->vdp;
    d->vint = 1;  /* the F flag now; the 68000 sees the VINT a little later (Tyrants, Mega-lo-Mania poll F) */
    d->vint_at = md_now(m) + 28;  /* 4 CPU cycles */
    update_ipl(m);
    d->frame_w = h40(m) ? 320 : 256;
    d->frame_h = vdp_height(m);
    for (int y = 0; y < d->frame_h; y++) memcpy(d->frame + y * 320, d->fb + y * 320, (size_t)d->frame_w * 4);
    if (R(12) & 2) d->odd ^= 1;
}

void vdp_line_end(Md *m, int line) {
    Vdp *d = &m->vdp;
    fifo_run(m, md_now(m));
    int h = vdp_height(m);
    int next = line + 1 == (m->pal ? 313 : 262) ? 0 : line + 1;
    if (next < h) fetch_next(m, next);
    /* the counter counts on the moves into the picture's lines and the first below (BlastEm);
     * reloaded on the others */
    if (line < h || line == (m->pal ? 312 : 261)) {
        if (d->hcount-- == 0) {
            d->hcount = R(10);
            d->hint = 1;
            update_ipl(m);
        }
    } else {
        d->hcount = R(10);
    }
}
