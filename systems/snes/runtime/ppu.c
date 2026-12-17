#include "snes.h"

static unsigned vram_index(const snes_ppu *p)
{
    unsigned addr = p->vmain_addr;
    unsigned map = (p->reg[0x15] >> 2) & 3;
    if (map) {
        unsigned bits = map + 4, mask = (1u << bits) - 1;
        addr = (addr & ~(mask * 8 + 7)) | ((addr & mask) << 3) | ((addr >> bits) & 7);
    }
    return (addr * 2) & 65535;
}

static void vram_load(snes_ppu *p)
{
    unsigned addr = vram_index(p);
    p->vram_latch = (uint16_t)(p->vram[addr] | (p->vram[addr + 1] << 8));
}

static void vram_increment(snes_ppu *p)
{
    static const unsigned steps[] = {1, 32, 128, 128};
    p->vmain_addr = (uint16_t)(p->vmain_addr + steps[p->reg[0x15] & 3]);
}

static unsigned oam_index(unsigned addr)
{
    return addr & 512 ? 512 + (addr & 31) : addr & 511;
}

void snes_ppu_write(snes_ppu *p, unsigned reg, uint8_t data)
{
    p->reg[reg] = data;
    switch (reg) {
    case 2: case 3:
        p->oam_reload = (uint16_t)(((p->reg[3] & 1) << 9) | (p->reg[2] << 1));
        p->oam_addr = p->oam_reload;
        break;
    case 4: {
        unsigned addr = oam_index(p->oam_addr);
        if (addr >= 512)
            p->oam[addr] = data;
        else if (addr & 1) {
            p->oam[addr - 1] = p->oam_latch;
            p->oam[addr] = data;
        } else
            p->oam_latch = data;
        p->oam_addr = (uint16_t)((p->oam_addr + 1) & 1023);
        break;
    }
    case 0x0d: case 0x0e: case 0x0f: case 0x10:
    case 0x11: case 0x12: case 0x13: case 0x14:
        if (reg <= 0x0e) {
            p->affine[reg - 0x0d + 4] = (uint16_t)((data << 8) | p->affine_latch);
            p->affine_latch = data;
        }
        if (reg & 1) {
            p->scroll[reg - 0x0d] = (uint16_t)(((data << 8) | (p->scroll_latch & 0xf8) |
                                               (p->scroll_low & 7)) & 1023);
            p->scroll_low = data;
        } else {
            p->scroll[reg - 0x0d] = (uint16_t)(((data << 8) | p->scroll_latch) & 1023);
        }
        p->scroll_latch = data;
        break;
    case 0x16: case 0x17:
        p->vmain_addr = (uint16_t)(p->reg[0x16] | (p->reg[0x17] << 8));
        vram_load(p);
        break;
    case 0x18: case 0x19:
        p->vram[vram_index(p) + (reg & 1)] = data;
        if ((reg & 1) == ((unsigned)p->reg[0x15] >> 7))
            vram_increment(p);
        break;
    case 0x1b: case 0x1c: case 0x1d: case 0x1e:
    case 0x1f: case 0x20: {
        unsigned index = reg < 0x1f ? reg - 0x1b : reg - 0x1f + 6;
        p->affine[index] = (uint16_t)((data << 8) | p->affine_latch);
        p->affine_latch = data;
        break;
    }
    case 0x21: p->color_addr = data; p->color_high = false; break;
    case 0x22:
        if (p->color_high)
            p->color[p->color_addr++] = (uint16_t)(((data & 127) << 8) | p->color_latch);
        else
            p->color_latch = data;
        p->color_high = !p->color_high;
        break;
    case 0x32:
        for (unsigned i = 0; i < 3; ++i)
            if (data & (0x20u << i))
                p->fixed = (uint16_t)((p->fixed & ~(31u << (5 * i))) | ((data & 31u) << (5 * i)));
        break;
    }
}

static int signed_bits(unsigned data, unsigned bits)
{
    unsigned sign = 1u << (bits - 1);
    return (int)((data & (sign * 2 - 1)) ^ sign) - (int)sign;
}

uint8_t snes_ppu_read(snes_machine *s, unsigned reg)
{
    snes_ppu *p = &s->ppu;
    switch (reg) {
    case 0x34: case 0x35: case 0x36: {
        int result = signed_bits(p->affine[0], 16) * signed_bits(p->affine[1] >> 8, 8);
        return (uint8_t)((unsigned)result >> (8 * (reg - 0x34)));
    }
    case 0x37:
        if (s->wrio & 0x80) {
            p->latched_h = (uint16_t)(s->clock / 4);
            p->latched_v = (uint16_t)s->line;
            p->counter_latched = true;
        }
        return s->mdr;
    case 0x38: {
        uint8_t data = p->oam[oam_index(p->oam_addr)];
        p->oam_addr = (uint16_t)((p->oam_addr + 1) & 1023);
        return data;
    }
    case 0x39: case 0x3a: {
        bool high = reg == 0x3a;
        uint8_t data = (uint8_t)(p->vram_latch >> (high ? 8 : 0));
        if (high == (p->reg[0x15] >> 7)) {
            vram_load(p);
            vram_increment(p);
        }
        return data;
    }
    case 0x3b: {
        uint16_t color = p->color[p->color_addr];
        uint8_t data = (uint8_t)(color >> (p->color_high ? 8 : 0));
        if (p->color_high) {
            data |= s->mdr & 128;
            ++p->color_addr;
        }
        p->color_high = !p->color_high;
        return data;
    }
    case 0x3c: case 0x3d: {
        bool *high = reg == 0x3c ? &p->h_high : &p->v_high;
        uint16_t value = reg == 0x3c ? p->latched_h : p->latched_v;
        uint8_t data = *high ? (uint8_t)((s->mdr & 254) | (value >> 8)) : (uint8_t)value;
        *high = !*high;
        return data;
    }
    case 0x3e: return (uint8_t)(1 | (p->range_over ? 64 : 0) | (p->time_over ? 128 : 0));
    case 0x3f: {
        uint8_t data = (uint8_t)(3 | (s->pal ? 16 : 0) | (p->counter_latched ? 64 : 0) |
                        (p->field ? 128 : 0));
        p->counter_latched = p->h_high = p->v_high = false;
        return data;
    }
    default: return s->mdr;
    }
}
typedef struct { uint16_t color; uint8_t priority, layer; } pixel;
typedef struct {
    pixel main[512], sub[512];
    uint16_t enabled[256]; /* Main layers in the low byte, subscreen in the high byte. */
    unsigned layers, unmasked_main;
} scanline;

static unsigned word(const uint8_t *vram, unsigned address)
{
    address = (address * 2) & 65535;
    return vram[address] | ((unsigned)vram[address + 1] << 8);
}

/* Expand the eight bits of one bitplane to the low bits of eight bytes. */
#define PLANE_PAIR(bits, bit) (bits), ((bits) | (bit))
#define PLANE_4(bits, bit) PLANE_PAIR(bits, bit), PLANE_PAIR((bits) | ((bit) << 8), bit)
#define PLANE_16(bits, bit) PLANE_4(bits, bit), PLANE_4((bits) | ((bit) << 16), bit), \
                            PLANE_4((bits) | ((bit) << 24), bit), \
                            PLANE_4((bits) | ((bit) << 24) | ((bit) << 16), bit)
#define PLANE_64(bits, bit) PLANE_16(bits, bit), PLANE_16((bits) | ((bit) << 32), bit), \
                            PLANE_16((bits) | ((bit) << 40), bit), \
                            PLANE_16((bits) | ((bit) << 40) | ((bit) << 32), bit)
static const uint64_t plane_pixels[256] = {
    PLANE_64(0, UINT64_C(1)),
    PLANE_64(UINT64_C(1) << 48, UINT64_C(1)),
    PLANE_64(UINT64_C(1) << 56, UINT64_C(1)),
    PLANE_64((UINT64_C(1) << 56) | (UINT64_C(1) << 48), UINT64_C(1))
};
#undef PLANE_64
#undef PLANE_16
#undef PLANE_4
#undef PLANE_PAIR

/* Eight palette indices in one word, with the rightmost pixel in byte zero. */
static uint64_t planar_row(const snes_ppu *p, unsigned base, unsigned tile,
                           unsigned bpp, unsigned y)
{
    unsigned addr = base + tile * bpp * 4 + y;
    uint64_t colors = 0;
    for (unsigned plane = 0; plane < bpp; plane += 2) {
        unsigned data = word(p->vram, addr + 4 * plane);
        colors |= (plane_pixels[data & 255] | plane_pixels[data >> 8] << 1) << plane;
    }
    return colors;
}

static bool window(const snes_ppu *p, unsigned layer, unsigned x)
{
    unsigned select = (p->reg[0x23 + layer / 2] >> (4 * (layer & 1))) & 15;
    int a = (x >= p->reg[0x26] && x <= p->reg[0x27]) ^ ((select & 1) != 0);
    int b = (x >= p->reg[0x28] && x <= p->reg[0x29]) ^ ((select & 4) != 0);
    if (!(select & 2)) return (select & 8) && b;
    if (!(select & 8)) return a != 0;
    unsigned logic = layer < 4 ? p->reg[0x2a] >> (layer * 2) : p->reg[0x2b] >> ((layer - 4) * 2);
    switch (logic & 3) {
    case 0: return (a | b) != 0;
    case 1: return (a & b) != 0;
    case 2: return a != b;
    default: return a == b;
    }
}

enum { SHOW_MAIN = 0x20, APPLY_MATH = 0x2000 };

static bool color_gate(unsigned selection, bool in_window);

static void line_windows(const snes_ppu *p, scanline *line, bool wide)
{
    unsigned main = p->reg[0x2c] & 31;
    unsigned sub = (wide || ((p->reg[0x30] & 2) && (p->reg[0x31] & 63))) ? p->reg[0x2d] & 31 : 0;
    unsigned active = main | sub << 8;
    line->layers = main | sub;
    line->unmasked_main = main & ~p->reg[0x2e] & ~sub;
    unsigned masked = (main & p->reg[0x2e]) | ((sub & p->reg[0x2f]) << 8);
    unsigned show = p->reg[0x30] >> 6, math = (p->reg[0x30] >> 4) & 3;
    if (!masked && (show == 0 || show == 3) && (math == 0 || math == 3)) {
        unsigned value = active | (show == 0 ? SHOW_MAIN : 0) | (math == 0 ? APPLY_MATH : 0);
        for (unsigned x = 0; x < 256; ++x) line->enabled[x] = (uint16_t)value;
        return;
    }

    /* No window predicate changes between these four endpoints. */
    const unsigned edges[] = {p->reg[0x26], p->reg[0x27] + 1u,
                              p->reg[0x28], p->reg[0x29] + 1u};
    for (unsigned x = 0; x < 256;) {
        unsigned end = 256;
        for (unsigned i = 0; i < 4; ++i)
            if (edges[i] > x && edges[i] < end) end = edges[i];
        unsigned value = active;
        for (unsigned layer = 0; layer < 5; ++layer) {
            unsigned bits = 0x101u << layer;
            if ((masked & bits) && window(p, layer, x)) value &= ~(masked & bits);
        }
        bool inside = window(p, 5, x);
        if (color_gate(show, inside)) value |= SHOW_MAIN;
        if (color_gate(math, inside)) value |= APPLY_MATH;
        while (x < end) line->enabled[x++] = (uint16_t)value;
    }
}

static void plot(scanline *line, unsigned x, unsigned wx,
                 unsigned layer, unsigned priority, unsigned color)
{
    unsigned enabled = line->enabled[wx] >> layer;
    pixel value = {(uint16_t)color, (uint8_t)priority, (uint8_t)layer};
    if ((enabled & 1) && priority > line->main[x].priority)
        line->main[x] = value;
    if ((enabled & 256) && priority > line->sub[x].priority)
        line->sub[x] = value;
}

static unsigned map_tile(const snes_ppu *p, unsigned bg, unsigned x, unsigned y)
{
    unsigned reg = p->reg[7 + bg];
    unsigned block = ((x & 32) && (reg & 1) ? 1u : 0u) +
                     ((y & 32) && (reg & 2) ? (reg & 1 ? 2u : 1u) : 0u);
    return word(p->vram, ((reg & 252) << 8) + block * 1024 + (y & 31) * 32 + (x & 31));
}

static unsigned direct_color(unsigned data, unsigned palette)
{
    return ((data & 7) << 2) | ((palette & 1) << 1) |
           ((data & 56) << 4) | ((palette & 2) << 5) |
           ((data & 192) << 7) | ((palette & 4) << 10);
}

static const uint8_t bg_rank[8][4][2] = {
    {{8,11},{7,10},{2,5},{1,4}},
    {{6,9},{5,8},{1,3},{0,0}},
    {{3,7},{1,5},{0,0},{0,0}},
    {{3,7},{1,5},{0,0},{0,0}},
    {{3,7},{1,5},{0,0},{0,0}},
    {{3,7},{1,5},{0,0},{0,0}},
    {{2,5},{0,0},{0,0},{0,0}},
    {{2,2},{1,5},{0,0},{0,0}}
};
static const uint8_t obj_rank[8][4] = {
    {3,6,9,12}, {2,4,7,10}, {2,4,6,8}, {2,4,6,8},
    {2,4,6,8}, {2,4,6,8}, {1,3,4,6}, {1,3,4,6}
};

static void tiled(const snes_ppu *p, scanline *line, unsigned mode, unsigned y, bool hires)
{
    static const uint8_t depths[7][4] = {
        {2,2,2,2}, {4,4,2,0}, {4,4,0,0}, {8,4,0,0},
        {8,2,0,0}, {4,2,0,0}, {4,0,0,0}
    };
    unsigned width = hires ? 512 : 256;
    for (unsigned bg = 0; bg < 4; ++bg) {
        unsigned bpp = depths[mode][bg];
        if (!bpp || !(line->layers & (1u << bg)))
            continue;
        unsigned base = ((p->reg[0x0b + bg / 2] >> ((bg & 1) * 4)) & 15) * 4096;
        unsigned large = (p->reg[5] >> (bg + 4)) & 1;
        unsigned x_shift = hires || large ? 4 : 3;
        unsigned y_shift = 3 + large;
        unsigned x_mask = (1u << x_shift) - 1, y_mask = (1u << y_shift) - 1;
        unsigned vscroll = p->scroll[2 * bg + 1];
        unsigned hscroll = p->scroll[2 * bg];
        unsigned mosaic = p->reg[6] & (1u << bg) ? 1 + (p->reg[6] >> 4) : 1;
        unsigned scale = hires ? 2 : 1;
        unsigned unit = mosaic * scale;
        unsigned base_y = y - y % mosaic + vscroll;
        bool offsets = (mode == 2 || mode == 4 || mode == 6) && bg < 2;
        bool direct = bpp == 8 && (p->reg[0x30] & 1);
        bool main_only = !direct && (line->unmasked_main & (1u << bg));
        for (unsigned x = 0; x < width;) {
            unsigned remainder = unit > 1 ? x % unit : 0;
            unsigned sx = x - remainder + hscroll * scale, sy = base_y;
            unsigned step = unit == 1;
            unsigned count = unit == 1 ? width - x : unit - remainder;
            /* The offset lookup changes on screen tile boundaries. The
             * decoded row changes on source tile boundaries below. */
            if (offsets) {
                unsigned group = 8 - (x & 7);
                if (count > group) count = group;
            }
            if (offsets && x >= 8) {
                unsigned lookup = (x - 8 + (p->scroll[4] & ~7u)) / 8;
                unsigned row = p->scroll[5] / 8;
                unsigned h = map_tile(p, 2, lookup, row);
                unsigned v = mode == 4 ? h : map_tile(p, 2, lookup, row + 1);
                unsigned valid = 0x2000u << bg;
                if ((h & valid) && (mode != 4 || !(h & 0x8000))) {
                    sx = ((h & 0x3f8) + x + (hscroll & 7)) * scale;
                    step = scale;
                }
                if ((v & valid) && (mode != 4 || (v & 0x8000)))
                    sy = (v & 1023) + y;
            }
            if (step) {
                unsigned room = 8 - (sx & 7);
                unsigned available = step == 2 ? (room + 1) / 2 : room;
                if (count > available) count = available;
            }
            if (count > width - x) count = width - x;
            unsigned entry = map_tile(p, bg, sx >> x_shift, sy >> y_shift);
            unsigned px = sx & x_mask, py = sy & y_mask;
            if (entry & 0x4000) px ^= x_mask;
            if (entry & 0x8000) py ^= y_mask;
            unsigned tile = (entry + (px >> 3) + 16 * (py >> 3)) & 1023;
            uint64_t indices = planar_row(p, base, tile, bpp, py & 7);
            unsigned end = x + count;
            if (!indices) { x = end; continue; }
            unsigned palette = (entry >> 10) & 7;
            unsigned color_base = (bpp < 8 ? palette << bpp : 0) + (mode == 0 ? bg * 32 : 0);
            unsigned high = (entry >> 13) & 1;
            unsigned rank = bg_rank[mode][bg][high];
            if (mode == 1 && bg == 2 && high && (p->reg[5] & 8))
                rank = 11;
            int advance = entry & 0x4000 ? -(int)step : (int)step;
            if (main_only) {
                const uint16_t *colors = p->color + color_base;
                for (; x < end; ++x, px += (unsigned)advance) {
                    unsigned data = (unsigned)(indices >> (8 * (7 - (px & 7)))) & 255;
                    if (data && rank > line->main[x].priority)
                        line->main[x] = (pixel){colors[data], (uint8_t)rank, (uint8_t)bg};
                }
                continue;
            }
            for (; x < end; ++x, px += (unsigned)advance) {
                unsigned data = (unsigned)(indices >> (8 * (7 - (px & 7)))) & 255;
                if (!data) continue;
                unsigned color = direct ? direct_color(data, palette) : p->color[color_base + data];
                plot(line, x, hires ? x / 2 : x, bg, rank, color);
            }
        }
    }
}

static int affine_clip(int x)
{
    return x & 0x2000 ? (x | ~1023) : (x & 1023);
}

static void mode7(const snes_ppu *p, scanline *line, unsigned y)
{
    int a = signed_bits(p->affine[0], 16), b = signed_bits(p->affine[1], 16);
    int c = signed_bits(p->affine[2], 16), d = signed_bits(p->affine[3], 16);
    int cx = signed_bits(p->affine[6], 13), cy = signed_bits(p->affine[7], 13);
    int h = affine_clip(signed_bits(p->affine[4], 13) - cx);
    int v = affine_clip(signed_bits(p->affine[5], 13) - cy);
    unsigned mosaic = (p->reg[6] & 1) ? 1 + (p->reg[6] >> 4) : 1;
    int py = (int)(y - y % mosaic);
    if (p->reg[0x1a] & 2) py = 255 - py;
    int ox = (a * h & ~63) + (b * v & ~63) + (b * py & ~63) + cx * 256;
    int oy = (c * h & ~63) + (d * v & ~63) + (d * py & ~63) + cy * 256;
    for (unsigned x = 0; x < 256; ++x) {
        int px = (int)(x - x % mosaic);
        if (p->reg[0x1a] & 1) px = 255 - px;
        unsigned sx = (unsigned)(ox + a * px) >> 8;
        unsigned sy = (unsigned)(oy + c * px) >> 8;
        bool outside = sx >= 1024 || sy >= 1024;
        if (outside && (p->reg[0x1a] >> 6) == 2)
            continue;
        unsigned tile = outside && (p->reg[0x1a] >> 6) == 3 ? 0 :
            p->vram[(((sy >> 3) & 127) * 128 + ((sx >> 3) & 127)) * 2];
        unsigned data = p->vram[(tile * 64 + (sy & 7) * 8 + (sx & 7)) * 2 + 1];
        if (data)
            plot(line, x, x, 0, 2, p->reg[0x30] & 1 ? direct_color(data, 0) : p->color[data]);
        if ((p->reg[0x33] & 64) && (data & 127))
            plot(line, x, x, 1, data & 128 ? 5 : 1, p->color[data & 127]);
    }
}

static void objects(snes_ppu *p, scanline *line, unsigned mode, unsigned y, bool hires)
{
    static const uint8_t sizes[8][4] = {
        {8,8,16,16},{8,8,32,32},{8,8,64,64},{16,16,32,32},
        {16,16,64,64},{32,32,64,64},{16,32,32,64},{16,32,32,32}
    };
    if (!((p->reg[0x2c] | p->reg[0x2d]) & 16))
        return;
    unsigned count = 0, tiles = 0;
    bool covered[256] = {false};
    unsigned start = p->reg[3] & 128 ? (p->oam_reload >> 2) & 127 : 0;
    const uint8_t *dimensions = sizes[p->reg[1] >> 5];
    unsigned tile_base = (p->reg[1] & 7) * 8192u;
    unsigned name_offset = (1 + ((p->reg[1] >> 3) & 3)) * 4096u;
    for (unsigned i = 0; i < 128; ++i) {
        unsigned n = (i + start) & 127;
        const uint8_t *o = p->oam + n * 4;
        unsigned row = (y - o[1]) & 255;
        if (row >= dimensions[3]) continue;
        unsigned extra = p->oam[512 + n / 4] >> ((n & 3) * 2);
        unsigned size = extra & 2;
        unsigned height = dimensions[size + 1];
        if (row >= height) continue;
        unsigned width = dimensions[size];
        int x = signed_bits(o[0] | ((extra & 1) << 8), 9);
        if (x <= -(int)width) continue;
        if (++count > 32) { p->range_over = true; break; }
        if (o[3] & 128) row = height - 1 - row;
        unsigned base = tile_base + (o[3] & 1 ? name_offset : 0);
        unsigned rank = obj_rank[mode][(o[3] >> 4) & 3];
        if (mode == 7 && (p->reg[0x33] & 64) && rank == 1) rank = 2;
        for (unsigned col = 0; col < width; col += 8) {
            int left = x + (int)col;
            if (left <= -8 || left >= 256) continue;
            if (++tiles > 34) { p->time_over = true; return; }
            unsigned px = o[3] & 64 ? width - 1 - col : col;
            unsigned tile = ((o[2] + (row & ~7u) * 2) & 240) | ((o[2] + px / 8) & 15);
            uint64_t indices = planar_row(p, base, tile, 4, row & 7);
            if (!indices) continue;
            for (unsigned i2 = 0; i2 < 8; ++i2) {
                unsigned dest = (unsigned)(left + (int)i2);
                if (dest >= 256 || covered[dest]) continue;
                unsigned shift = 8 * (o[3] & 64 ? i2 : 7 - i2);
                unsigned data = (unsigned)(indices >> shift) & 255;
                if (!data) continue;
                covered[dest] = true;
                unsigned palette = (o[3] >> 1) & 7;
                unsigned color = p->color[128 + palette * 16 + data];
                unsigned pos = hires ? dest * 2 : dest;
                plot(line, pos, dest, 4, rank, color);
                if (hires) plot(line, pos + 1, dest, 4, rank, color);
                /* OBJ palettes 0-3 never participate in color math. */
                if (palette < 4) {
                    for (unsigned pair = 0; pair <= (unsigned)hires; ++pair) {
                        if (line->main[pos + pair].layer == 4) line->main[pos + pair].layer = 6;
                        if (line->sub[pos + pair].layer == 4) line->sub[pos + pair].layer = 6;
                    }
                }
            }
        }
    }
}

static bool color_gate(unsigned selection, bool in_window)
{
    return selection == 0 || (selection == 1 && in_window) || (selection == 2 && !in_window);
}

/* Leave three spare bits between components for independent carries. */
static unsigned color_lanes(unsigned color)
{
    return (color & 31) | ((color & 0x03e0) << 3) | ((color & 0x7c00) << 6);
}

static unsigned mix_color(unsigned a, unsigned b, bool subtract, bool half)
{
    const unsigned guard = 0x202020;
    a = color_lanes(a);
    b = color_lanes(b);
    unsigned result;
    if (subtract) {
        result = (a | guard) - b;
        unsigned kept = result & guard;
        result &= kept - (kept >> 5);
    } else {
        result = a + b;
        if (!half) {
            unsigned saturated = result & guard;
            result |= saturated - (saturated >> 5);
        }
    }
    if (half) result >>= 1;
    return (result & 31) | ((result >> 3) & 0x03e0) | ((result >> 6) & 0x7c00);
}

static unsigned bright(unsigned color, unsigned level)
{
    if (level == 15) return color & 0x7fff;
    unsigned result = 0;
    for (unsigned pos = 0; pos < 15; pos += 5)
        result |= ((((color >> pos) & 31) * level + 7) / 15) << pos;
    return result;
}

static unsigned screen_color(const snes_ppu *p, pixel front, pixel back,
                             bool show, bool math)
{
    unsigned color = show ? front.color : 0;
    if (!math || front.layer >= 6 || !(p->reg[0x31] & (1u << front.layer)))
        return color;
    bool add_subscreen = (p->reg[0x30] & 2) != 0;
    unsigned operand = add_subscreen ? back.color : p->fixed;
    bool halve = (p->reg[0x31] & 64) && show && (!add_subscreen || back.priority);
    return mix_color(color, operand, (p->reg[0x31] & 128) != 0, halve);
}

void snes_render_line(snes_ppu *p, unsigned y)
{
    unsigned mode = p->reg[5] & 7;
    bool hires = mode == 5 || mode == 6;
    bool wide = hires || (p->reg[0x33] & 8);
    bool interlace = (p->reg[0x33] & 1) != 0;
    unsigned width = hires ? 512 : 256;
    unsigned row = interlace ? 2 * y + p->field : y;
    unsigned previous_width = p->width;
    if (!y) p->width = 256;
    if (wide && p->width == 256) {
        p->width = 512;
        if (previous_width == 256 || y) {
            for (unsigned j = 0; j < row; ++j)
                for (unsigned x = 256; x-- > 0;)
                    p->picture[j][2*x] = p->picture[j][2*x+1] = p->picture[j][x];
        }
    }
    unsigned height = p->reg[0x33] & 4 ? 239 : 224;
    p->height = interlace ? height * 2 : height;
    if (row >= SNES_HEIGHT) return;
    uint16_t *out = p->picture[row];
    unsigned level = p->reg[0] & 15;
    if (p->reg[0] & 128) level = 0;
    if (!level) {
        for (unsigned x = 0; x < p->width; ++x) out[x] = 0;
        return;
    }
    scanline line;
    line_windows(p, &line, wide);
    for (unsigned x = 0; x < width; ++x) {
        line.main[x] = (pixel){p->color[0], 0, 5};
        line.sub[x] = (pixel){wide ? p->color[0] : p->fixed, 0, 5};
    }
    unsigned sy = interlace && hires ? row + 2 : y + 1;
    if (mode == 7) {
        if (line.layers & 3) mode7(p, &line, sy);
    }
    else tiled(p, &line, mode, sy, hires);
    objects(p, &line, mode, y, hires);
    if (p->width == 256 && level == 15 && !(p->reg[0x30] & 0xc0) &&
        (!(p->reg[0x31] & 63) || (p->reg[0x30] & 0x30) == 0x30)) {
        for (unsigned x = 0; x < 256; ++x)
            out[x] = line.main[x].color & 0x7fff;
        return;
    }
    for (unsigned x = 0; x < 256; ++x) {
        unsigned mx = hires ? 2*x + 1 : x;
        unsigned sx = hires ? 2*x : x;
        pixel main = line.main[mx], sub = line.sub[sx];
        bool show = (line.enabled[x] & SHOW_MAIN) != 0;
        bool math = (line.enabled[x] & APPLY_MATH) != 0;
        unsigned color = screen_color(p, main, sub, show, math);
        if (p->width == 512) {
            unsigned left = wide ? screen_color(p, sub, main, show, math) : color;
            out[2*x] = (uint16_t)bright(left, level);
            out[2*x+1] = (uint16_t)bright(color, level);
        } else
            out[x] = (uint16_t)bright(color, level);
    }
}
