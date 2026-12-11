#include "antic.h"

static const uint8_t height[] = {1, 1, 8, 10, 8, 16, 8, 16, 8, 4, 4, 2, 1, 2, 1, 1};
static const uint8_t pixels[] = {0, 0, 8, 8, 8, 8, 16, 16, 32, 32, 16, 16, 16, 8, 8, 8};
static const uint8_t bits[] = {0, 0, 1, 1, 2, 2, 1, 1, 2, 1, 2, 1, 1, 2, 2, 1};

static int high_resolution(unsigned mode) {
    return mode == 2 || mode == 3 || mode == 15;
}

static uint16_t wrapped(uint16_t address, unsigned increment, unsigned mask) {
    return (uint16_t)((address & ~mask) | ((address + increment) & mask));
}

static uint8_t fetch(A52Antic *a, A52DmaRead read, void *bus, unsigned *clocks) {
    uint8_t value = read(bus, a->list);
    a->list = wrapped(a->list, 1, 0x3ff);
    ++*clocks;
    return value;
}

static uint16_t address(A52Antic *a, A52DmaRead read, void *bus, unsigned *clocks) {
    unsigned lo = fetch(a, read, bus, clocks);
    return (uint16_t)(lo | ((unsigned)fetch(a, read, bus, clocks) << 8));
}

static void instruction(A52Antic *a, A52DmaRead read, void *bus, unsigned *clocks) {
    int dma = (a->reg[0] & 32) != 0;
    if (dma) a->instruction = fetch(a, read, bus, clocks);
    unsigned mode = a->instruction & 15;
    a->row = 0;
    a->remaining = height[mode];
    if (mode == 0) a->remaining = (uint8_t)(((a->instruction >> 4) & 7) + 1);
    if (mode == 1) {
        if (dma) a->list = address(a, read, bus, clocks);
        a->waiting = a->instruction & 0x40;
    }
    if (dma && mode >= 2 && (a->instruction & 0x40)) a->screen = address(a, read, bus, clocks);

    int scroll = mode >= 2 && (a->instruction & 0x20);
    unsigned vertical = a->reg[5] & 15;
    a->scroll_tail = (uint8_t)(!scroll && a->scrolling);
    if (scroll && !a->scrolling) {
        /* ANTIC's four-bit row counter wraps if the starting row is past the end. */
        a->row = (uint8_t)vertical;
        a->remaining = (uint8_t)(((a->remaining + 15 - vertical) & 15) + 1);
    } else if (a->scroll_tail) {
        a->remaining = (uint8_t)(vertical + 1);
    }
    a->scrolling = (uint8_t)scroll;
}

static uint8_t glyph(const A52Antic *a, A52DmaRead read, void *bus, unsigned mode, unsigned row, uint8_t ch) {
    if (mode == 5 || mode == 7) row >>= 1;
    if (mode <= 3) {
        int descender = (ch & 0x60) == 0x60;
        int blank = !descender && (row == 8 || row == 9);
        if (mode == 3) blank |= descender && row < 2;
        if (blank) return mode == 3 && (ch & 128) && (a->reg[1] & 2) ? 255 : 0;
    }
    row &= 7;
    if (a->reg[1] & 4) row ^= 7;
    unsigned base = (unsigned)a->reg[9] << 8;
    unsigned index_mask = mode < 6 ? 127 : 63;
    base &= ~(index_mask * 8 + 7);
    uint8_t value = read(bus, (uint16_t)(base + (ch & index_mask) * 8 + row));
    if (mode < 4 && (ch & 128)) {
        if (a->reg[1] & 1) value = 0;
        if (a->reg[1] & 2) value ^= 255;
    }
    return value;
}

static unsigned player_dma(const A52Antic *a, A52Gtia *g, unsigned line, A52DmaRead read,
                           void *bus, uint8_t triggers) {
    unsigned single = (a->reg[0] & 16) != 0;
    unsigned block = single ? 256 : 128;
    unsigned base = ((unsigned)a->reg[7] << 8) & ~(block * 8 - 1);
    unsigned offset = (line >> !single) & (block - 1);
    unsigned mask = 0, clocks = 0;
    uint8_t data[5] = {0};
    if (a->reg[0] & 8) {
        for (unsigned i = 0; i < 4; ++i) {
            data[i] = read(bus, (uint16_t)(base + (4 + i) * block + offset));
            if (g->reg[0x1d] & 2) mask |= 1u << i;
        }
        clocks += 4;
    }
    if (a->reg[0] & 12) {
        data[4] = read(bus, (uint16_t)(base + 3 * block + offset));
        if (g->reg[0x1d] & 1) mask |= 16;
        ++clocks;
    }
    a52_gtia_latch(g, data, mask, !(line & 1), triggers);
    return clocks;
}

static void signal(A52Antic *a, uint8_t event, uint8_t *nmi) {
    a->status = event;
    *nmi = event;
}

static uint8_t pixel_color(const A52Gtia *g, unsigned mode, unsigned pixel, unsigned ch,
                           int hires, unsigned special, unsigned *field) {
    unsigned bg = g->reg[0x1a] & 0xfe;
    if (special) {
        if (special == 1) return (uint8_t)((bg & 0xf0) | pixel);
        if (special == 3) return (uint8_t)((pixel << 4) | (pixel ? bg & 15 : 0));
        if (pixel < 4) return g->reg[0x12 + pixel] & 0xfe;
        if ((pixel & 7) < 4) return (uint8_t)bg;
        *field = (pixel & 3) + 1;
        return g->reg[0x15 + *field] & 0xfe;
    }
    if (hires) {
        *field = pixel ? 3 : A52_UNLIT_PF2;
        unsigned high = g->reg[0x18];
        return (uint8_t)(pixel ? ((high & 0xf0) | (g->reg[0x17] & 14)) : high & 0xfe);
    }
    if (!pixel) return (uint8_t)bg;
    if (mode == 6 || mode == 7) *field = (ch >> 6) + 1;
    else if ((mode == 4 || mode == 5) && pixel == 3 && (ch & 128)) *field = 4;
    else *field = pixel;
    return g->reg[0x15 + *field] & 0xfe;
}

typedef struct {
    unsigned start, stop;
} PlayfieldEdges;

static unsigned fetch_rate(unsigned mode) {
    return pixels[mode] / 4;
}

static PlayfieldEdges playfield_edges(const A52Antic *a, uint8_t instruction) {
    unsigned width = a->reg[0] & 3;
    if (!width) return (PlayfieldEdges){A52_CYCLES, A52_CYCLES};
    unsigned delay = 0;
    if (instruction & 16) {
        if (width < 3) ++width;
        delay = (a->reg[4] & 14) / 2;
    }
    unsigned start = 10 + (3 - width) * 8 + delay + ((instruction & 15) >= 8 ? 2 : 0);
    return (PlayfieldEdges){start, start + 48 + width * 16};
}

/* The playfield DMA clock repeats every eight cycles. Starting the
 * playfield sets a phase, and stopping it clears the selected phase. */
static unsigned dma_phase(unsigned mode, unsigned cycle) {
    unsigned rate = fetch_rate(mode);
    unsigned pattern = 0;
    for (unsigned c = cycle % rate; c < 8; c += rate) pattern |= 1u << c;
    return pattern;
}

static unsigned carry_clock(const A52Antic *a, unsigned mode, PlayfieldEdges edges, unsigned cycle) {
    unsigned bias = mode < 8 ? 0 : 2;
    unsigned clock = a->dma_carry;
    if (cycle >= edges.start) clock |= dma_phase(mode, edges.start - bias);
    if (cycle >= edges.stop) clock &= ~dma_phase(mode, edges.stop - bias);
    return clock;
}

static int dma_unaligned(const A52Antic *a, unsigned mode, PlayfieldEdges edges) {
    return a->dma_carry || (edges.stop - edges.start) % fetch_rate(mode);
}

static void playfield_cycles(const A52Antic *a, uint8_t steal[A52_CYCLES], unsigned mode,
                             PlayfieldEdges edges, int load) {
    if (mode < 2) return;
    if (dma_unaligned(a, mode, edges)) {
        for (unsigned c = 0; c < A52_DMA_END; ++c) {
            unsigned phase = (c + (mode < 8 ? 0 : 6)) & 7;
            if (carry_clock(a, mode, edges, c) & (1u << phase)) {
                if (load && c) steal[c] = 1; /* playfield requests at cycle 0 are virtual */
                if (mode < 8 && c + 3 < A52_DMA_END) steal[c + 3] = 1;
            }
        }
        return;
    }

    unsigned rate = fetch_rate(mode);
    for (unsigned c = edges.start; c < edges.stop && c < A52_DMA_END; c += rate) {
        if (load) steal[c] = 1;
        if (mode < 8 && c + 3 < A52_DMA_END) steal[c + 3] = 1;
    }
}

void a52_antic_end_line(A52Antic *a, unsigned line) {
    if (line + 1 >= A52_FIRST_LINE + A52_HEIGHT || a->row_on != 1 || a->row_mode < 2) {
        a->dma_carry = 0;
    } else {
        const PlayfieldEdges edges = {a->dma_start, a->dma_stop};
        /* A normally aligned stop clears its phase even when the last
         * fetches are virtual. Only an uncanceled phase carries over. */
        unsigned clock = carry_clock(a, a->row_mode, edges, edges.stop);
        /* The next scanline starts 114 cycles later, two steps of the ring. */
        a->dma_carry = (uint8_t)((clock >> 2) | (clock << 6));
    }
}

static void refresh_cycles(uint8_t steal[A52_CYCLES]) {
    int pending = 0;
    for (unsigned c = 25, refresh = 0; c < A52_CYCLES; ++c) {
        const int slot = refresh < 9 && c == 25 + 4 * refresh;
        if (slot) ++refresh;
        if (steal[c]) {
            if (slot) pending = 1; /* a second blocked one in a row is dropped */
            continue;
        }
        if (slot || pending) {
            steal[c] = 1;
            if (!slot) pending = 0;
        }
    }
}

void a52_antic_dma(const A52Antic *a, unsigned line, A52DmaRead peek, void *bus, uint8_t steal[A52_CYCLES]) {
    for (unsigned c = 0; c < A52_CYCLES; ++c) steal[c] = 0;
    if (line >= A52_FIRST_LINE && line < A52_FIRST_LINE + A52_HEIGHT) {
        const int first = line == A52_FIRST_LINE;
        const unsigned remaining = first ? 0 : a->remaining, waiting = first ? 0 : a->waiting;
        if (a->reg[0] & 12) steal[0] = 1;                                     /* missiles */
        if (a->reg[0] & 8) steal[2] = steal[3] = steal[4] = steal[5] = 1;     /* players */
        const int dma = (a->reg[0] & 32) != 0, new_mode = !remaining && !waiting;
        const uint8_t ins = new_mode && dma ? peek(bus, a->list) : a->instruction;
        const unsigned mode = waiting ? 0 : ins & 15u;
        if (dma && new_mode) {
            steal[1] = 1;
            if (mode == 1 || (mode >= 2 && (ins & 0x40))) steal[6] = steal[7] = 1;
        } else if (dma && mode == 1 && remaining) {
            steal[6] = steal[7] = 1;
        }
        playfield_cycles(a, steal, mode, playfield_edges(a, ins), new_mode);
    }
    refresh_cycles(steal);
}

static unsigned prepare_playfield(A52Antic *a, A52DmaRead read, void *bus, PlayfieldEdges edges) {
    unsigned mode = a->row_mode, width = a->reg[0] & 3;
    a->row_visible = width ? 256 + (width - 1) * 64 : 0;
    a->dma_start = (uint8_t)edges.start;
    a->dma_stop = (uint8_t)edges.stop;
    if (mode < 2) return 0;

    unsigned rate = fetch_rate(mode);
    unsigned count = edges.stop > edges.start ? (edges.stop - edges.start + rate - 1) / rate : 0;
    if (count > sizeof a->data) count = sizeof a->data;
    if (a->row_load) {
        unsigned prefix = 0, stride = count;
        if (dma_unaligned(a, mode, edges)) {
            stride = 0;
            for (unsigned cycle = 0; cycle < A52_CYCLES; ++cycle) {
                unsigned phase = (cycle + (mode < 8 ? 0 : 6)) & 7;
                if (carry_clock(a, mode, edges, cycle) & (1u << phase)) {
                    ++stride;
                    if (cycle < edges.start) ++prefix;
                }
            }
        }
        for (unsigned i = a->row_count; i < count; ++i)
            a->data[i] = read(bus, wrapped(a->row_address, prefix + i, 0xfff));
        a->screen = wrapped(a->row_address, stride, 0xfff);
    }
    unsigned delay = a->instruction & 16 ? (a->reg[4] & 1) * 2u : 0;
    a->row_start = (edges.start - (mode < 8 ? 10 : 12)) * 4 + delay;
    a->row_count = (uint8_t)count;
    a->row_rate = rate;
    a->row_fetch = edges.start + 3;
    if (mode < 8) {
        /* A character slot outside the scanline has no sample on this line. */
        for (unsigned i = a->row_count; i && a->row_fetch + (i - 1) * rate >= A52_CYCLES; --i)
            a->letters[i - 1] = 0;
    }
    if (mode >= 8) a->row_glyphs = a->row_count;
    if (a->row_glyphs > a->row_count) a->row_glyphs = a->row_count;
    return (a->row_load ? count : 0) + (mode < 8 ? count : 0);
}

void a52_antic_retime(A52Antic *a, A52DmaRead read, void *bus, unsigned cycle,
                      uint8_t steal[A52_CYCLES]) {
    unsigned mode = a->row_mode;
    if (a->row_on != 1 || mode < 2) return;

    PlayfieldEdges edges = playfield_edges(a, a->instruction);
    /* The latch closes ahead of the first/last DMA request. Once closed,
     * moving that edge only affects the next scan line. */
    unsigned lead = mode < 8 ? 1 : 3;
    if (cycle + lead > a->dma_start) edges.start = a->dma_start;
    if (cycle + lead > a->dma_stop) edges.stop = a->dma_stop;
    if (edges.start < cycle) edges.start = a->dma_start;

    prepare_playfield(a, read, bus, edges);
    uint8_t revised[A52_CYCLES] = {0};
    for (unsigned c = 0; c < 8; ++c) revised[c] = steal[c];
    if (a->reg[0] & 3) playfield_cycles(a, revised, mode, edges, a->row_load);
    refresh_cycles(revised);
    for (unsigned c = cycle; c < A52_CYCLES; ++c) steal[c] = revised[c];
}

unsigned a52_antic_line(A52Antic *a, A52Gtia *g, unsigned line, A52DmaRead read,
                        void *bus, uint8_t triggers, uint8_t *nmi) {
    unsigned clocks = 9; /* DRAM refresh. */
    a->row_on = 0;
    if (line == A52_FIRST_LINE + A52_HEIGHT) {
        a->vblank_hires = (uint8_t)high_resolution(a->row_mode);
        a->instruction &= (uint8_t)~0x40;
        signal(a, 0x40, nmi);
    }
    if (line < A52_FIRST_LINE || line >= A52_FIRST_LINE + A52_HEIGHT) {
        /* Ending the display in hires can leave GTIA's collision logic
         * running in vertical blank while the playfield width is nonzero. */
        if (a->vblank_hires && (a->reg[0] & 3)) {
            a->row_on = 2;
            a->drawn = 0;
            a->row_mode = a->row_count = a->row_glyphs = 0;
        }
        return clocks;
    }
    if (line == A52_FIRST_LINE) {
        a->remaining = a->waiting = 0;
    }
    clocks += player_dma(a, g, line, read, bus, triggers);
    int dma = (a->reg[0] & 32) != 0;
    int new_mode = !a->remaining && !a->waiting;
    if (new_mode) instruction(a, read, bus, &clocks);
    if (a->waiting && (a->instruction & 128)) signal(a, 0x80, nmi);
    unsigned mode = a->waiting ? 0 : a->instruction & 15;
    if (dma && mode == 1 && !new_mode && a->remaining)
        a->list = address(a, read, bus, &clocks);
    /* The pixels are drawn as the beam goes (a52_antic_draw). */
    a->row_on = 1;
    a->row_mode = (uint8_t)mode;
    a->row_y = (uint8_t)(line - A52_FIRST_LINE);
    a->drawn = a->hires_lost = a->row_count = a->row_glyphs = 0;
    a->row_address = a->screen;
    a->row_font_row = a->row;
    a->row_load = (uint8_t)new_mode;
    clocks += prepare_playfield(a, read, bus, playfield_edges(a, a->instruction));
    if (a->remaining && !a->waiting) {
        a->row = (uint8_t)((a->row + 1) & 15);
        if (--a->remaining == 0 && (a->instruction & 128)) signal(a, 0x80, nmi);
    }
    return clocks;
}

void a52_antic_vscroll(A52Antic *a, uint8_t value, int update_tail) {
    a->reg[5] = value & 15;
    if (update_tail && a->row_on == 1 && a->scroll_tail && !a->waiting)
        a->remaining = (uint8_t)((a->reg[5] + 1 - a->row) & 15);
}

void a52_antic_fetch(A52Antic *a, A52DmaRead read, void *bus, unsigned cycle) {
    if (!a->row_on) return;
    for (; a->row_glyphs < a->row_count && a->row_fetch + a->row_glyphs * a->row_rate < cycle; ++a->row_glyphs) {
        if (a->row_fetch + a->row_glyphs * a->row_rate < A52_DMA_END)
            a->letters[a->row_glyphs] = glyph(a, read, bus, a->row_mode, a->row_font_row, a->data[a->row_glyphs]);
    }
}

void a52_antic_virtual_fetch(A52Antic *a, unsigned cycle, uint8_t value) {
    if (a->row_on != 1 || a->row_mode < 2 || a->row_mode > 7 || cycle < A52_DMA_END || cycle < a->row_fetch || !a->row_rate)
        return;
    unsigned offset = cycle - a->row_fetch;
    unsigned i = offset / a->row_rate;
    if (i < a->row_count && offset % a->row_rate == 0) a->letters[i] = value;
}

void a52_antic_draw(A52Antic *a, A52Gtia *g, A52DmaRead read, void *bus, unsigned to) {
    if (!a->row_on || to <= a->drawn) return;
    if (to > A52_WIDTH) to = A52_WIDTH;
    a52_antic_fetch(a, read, bus, to >= A52_WIDTH ? ~0u : 16 + (to + 3) / 4); /* the bytes the beam has reached */
    const unsigned mode = a->row_mode, count = a->row_count, visible = a->row_visible, start = a->row_start;
    const uint8_t *letters = a->letters;
    int antic_hires = high_resolution(mode);
    unsigned special = antic_hires ? g->reg[0x1b] >> 6 : 0;
    if (special) a->hires_lost = 1;
    int pseudo = antic_hires && a->hires_lost && !special;
    int hires = antic_hires && !a->hires_lost;
    unsigned bit_count = special ? 4 : pseudo ? 2 : bits[mode];
    /* Nine-color mode's playfield reaches GTIA one color clock later. */
    unsigned delay = special == 2 ? 2 : 0;
    unsigned left = (A52_WIDTH - visible) / 2 + delay;
    unsigned playfield_start = start + delay;
    uint8_t objects[A52_WIDTH / 2];
    unsigned first_clock = (a->drawn + 1) / 2, end_clock = (to + 1) / 2;
    if (first_clock < end_clock) a52_gtia_objects(g, first_clock, end_clock, objects);
    uint8_t *out = a->frame[a->row_y];
    uint8_t back = g->reg[0x1a] & 0xfe, color = back;
    unsigned field = 0, last = ~0u;
    int hires_on = 0;
    unsigned dots = mode >= 2 ? pixels[mode] * bit_count / 8 : 1; /* a cell: the dots of one color */
    for (unsigned x = a->drawn; x < to; ++x) {
        if (count && x >= left && x < left + visible && x >= playfield_start &&
            x - playfield_start < count * pixels[mode]) {
            unsigned cell = (x - playfield_start) / dots;
            if (cell != last) {
                last = cell;
                field = 0;
                unsigned i = cell * bit_count / 8, group = cell % (8 / bit_count);
                unsigned data = mode < 8 ? letters[i] : a->data[i];
                unsigned pixel = (data >> (8 - bit_count * (group + 1))) & ((1u << bit_count) - 1);
                if (pseudo) {
                    field = pixel + 1;
                    color = g->reg[0x16 + pixel] & 0xfe;
                } else {
                    color = pixel_color(g, mode, pixel, a->data[i], hires, special, &field);
                }
                hires_on = pixel && hires && !special;
            }
        } else if (last != ~0u || color != back) {
            last = ~0u;
            field = 0;
            color = back;
            hires_on = 0;
        }
        /* Horizontal blank covers the first and last two color clocks of the buffer. */
        if (!(x & 1)) g->object_mask = objects[x / 2];
        unsigned object = x >= 4 && x < A52_WIDTH - 4 ? g->object_mask : 0;
        uint8_t result = object ? a52_gtia_pixel(g, object, field, color, hires_on) : color;
        if (a->row_on == 1) out[x] = result;
    }
    a->drawn = to;
}
