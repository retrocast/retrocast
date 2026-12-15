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
typedef struct { pixel main[512], sub[512]; } scanline;

static unsigned word(const uint8_t *vram, unsigned address)
{
    address = (address * 2) & 65535;
    return vram[address] | ((unsigned)vram[address + 1] << 8);
}

static unsigned planar(const snes_ppu *p, unsigned base, unsigned tile,
                       unsigned bpp, unsigned x, unsigned y)
{
    unsigned addr = base + tile * bpp * 4 + y;
    unsigned color = 0;
    for (unsigned plane = 0; plane < bpp; plane += 2) {
        unsigned data = word(p->vram, addr + 4 * plane);
        color |= ((data >> (7 - x)) & 1u) << plane;
        color |= ((data >> (15 - x)) & 1u) << (plane + 1);
    }
    return color;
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

static void plot(const snes_ppu *p, scanline *line, unsigned x, unsigned wx,
                 unsigned layer, unsigned priority, unsigned color)
{
    unsigned bit = 1u << layer;
    pixel value = {(uint16_t)color, (uint8_t)priority, (uint8_t)layer};
    if ((p->reg[0x2c] & bit) && priority > line->main[x].priority &&
        (!(p->reg[0x2e] & bit) || !window(p, layer, wx)))
        line->main[x] = value;
    if ((p->reg[0x2d] & bit) && priority > line->sub[x].priority &&
        (!(p->reg[0x2f] & bit) || !window(p, layer, wx)))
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
        if (!bpp || !((p->reg[0x2c] | p->reg[0x2d]) & (1u << bg)))
            continue;
        unsigned base = ((p->reg[0x0b + bg / 2] >> ((bg & 1) * 4)) & 15) * 4096;
        unsigned large = (p->reg[5] >> (bg + 4)) & 1;
        unsigned tile_x = hires || large ? 16 : 8;
        unsigned tile_y = large ? 16 : 8;
        unsigned vscroll = p->scroll[2 * bg + 1];
        unsigned hscroll = p->scroll[2 * bg];
        unsigned mosaic = p->reg[6] & (1u << bg) ? 1 + (p->reg[6] >> 4) : 1;
        for (unsigned x = 0; x < width; ++x) {
            unsigned sx = x - x % (mosaic * (hires ? 2u : 1u)) + hscroll * (hires ? 2u : 1u);
            unsigned sy = y - y % mosaic + vscroll;
            if ((mode == 2 || mode == 4 || mode == 6) && bg < 2 && x >= 8) {
                unsigned lookup = (x - 8 + (p->scroll[4] & ~7u)) / 8;
                unsigned row = p->scroll[5] / 8;
                unsigned h = map_tile(p, 2, lookup, row);
                unsigned v = mode == 4 ? h : map_tile(p, 2, lookup, row + 1);
                unsigned valid = 0x2000u << bg;
                if ((h & valid) && (mode != 4 || !(h & 0x8000)))
                    sx = ((h & 0x3f8) + x + (hscroll & 7)) * (hires ? 2u : 1u);
                if ((v & valid) && (mode != 4 || (v & 0x8000)))
                    sy = (v & 1023) + y;
            }
            unsigned entry = map_tile(p, bg, sx / tile_x, sy / tile_y);
            unsigned px = sx & (tile_x - 1), py = sy & (tile_y - 1);
            if (entry & 0x4000) px ^= tile_x - 1;
            if (entry & 0x8000) py ^= tile_y - 1;
            unsigned tile = (entry + (px >> 3) + 16 * (py >> 3)) & 1023;
            unsigned data = planar(p, base, tile, bpp, px & 7, py & 7);
            if (!data) continue;
            unsigned palette = (entry >> 10) & 7;
            unsigned color = p->color[data + (bpp < 8 ? palette << bpp : 0) +
                                      (mode == 0 ? bg * 32 : 0)];
            if (bpp == 8 && (p->reg[0x30] & 1))
                color = direct_color(data, palette);
            unsigned high = (entry >> 13) & 1;
            unsigned rank = bg_rank[mode][bg][high];
            if (mode == 1 && bg == 2 && high && (p->reg[5] & 8))
                rank = 11;
            plot(p, line, x, hires ? x / 2 : x, bg, rank, color);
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
            plot(p, line, x, x, 0, 2, p->reg[0x30] & 1 ? direct_color(data, 0) : p->color[data]);
        if ((p->reg[0x33] & 64) && (data & 127))
            plot(p, line, x, x, 1, data & 128 ? 5 : 1, p->color[data & 127]);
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
    for (unsigned i = 0; i < 128; ++i) {
        unsigned n = (i + start) & 127;
        const uint8_t *o = p->oam + n * 4;
        unsigned extra = p->oam[512 + n / 4] >> ((n & 3) * 2);
        unsigned size = ((extra >> 1) & 1) * 2;
        unsigned width = sizes[p->reg[1] >> 5][size];
        unsigned height = sizes[p->reg[1] >> 5][size + 1];
        unsigned row = (y - o[1]) & 255;
        int x = signed_bits(o[0] | ((extra & 1) << 8), 9);
        if (row >= height || x <= -(int)width)
            continue;
        if (++count > 32) { p->range_over = true; break; }
        if (o[3] & 128) row = height - 1 - row;
        unsigned base = (p->reg[1] & 7) * 8192u;
        if (o[3] & 1) base += (1 + ((p->reg[1] >> 3) & 3)) * 4096u;
        unsigned rank = obj_rank[mode][(o[3] >> 4) & 3];
        if (mode == 7 && (p->reg[0x33] & 64) && rank == 1) rank = 2;
        for (unsigned col = 0; col < width; col += 8) {
            int left = x + (int)col;
            if (left <= -8 || left >= 256) continue;
            if (++tiles > 34) { p->time_over = true; return; }
            for (unsigned i2 = 0; i2 < 8; ++i2) {
                unsigned dest = (unsigned)(left + (int)i2);
                if (dest >= 256 || covered[dest]) continue;
                unsigned px = col + i2;
                if (o[3] & 64) px = width - 1 - px;
                unsigned tile = ((o[2] + (row & ~7u) * 2) & 240) | ((o[2] + px / 8) & 15);
                unsigned data = planar(p, base, tile, 4, px & 7, row & 7);
                if (!data) continue;
                covered[dest] = true;
                unsigned palette = (o[3] >> 1) & 7;
                unsigned color = p->color[128 + palette * 16 + data];
                unsigned pos = hires ? dest * 2 : dest;
                plot(p, line, pos, dest, 4, rank, color);
                if (hires) plot(p, line, pos + 1, dest, 4, rank, color);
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

static unsigned mix_color(unsigned a, unsigned b, bool subtract, bool half)
{
    unsigned color = 0;
    for (unsigned pos = 0; pos < 15; pos += 5) {
        int x = (int)((a >> pos) & 31), y = (int)((b >> pos) & 31);
        int n = subtract ? x - y : x + y;
        if (n < 0) n = 0;
        if (half) n /= 2;
        if (n > 31) n = 31;
        color |= (unsigned)n << pos;
    }
    return color;
}

static unsigned bright(unsigned color, unsigned level)
{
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
    for (unsigned x = 0; x < width; ++x) {
        line.main[x] = (pixel){p->color[0], 0, 5};
        line.sub[x] = (pixel){wide ? p->color[0] : p->fixed, 0, 5};
    }
    unsigned sy = interlace && hires ? row + 2 : y + 1;
    if (mode == 7) mode7(p, &line, sy);
    else tiled(p, &line, mode, sy, hires);
    objects(p, &line, mode, y, hires);
    for (unsigned x = 0; x < 256; ++x) {
        unsigned mx = hires ? 2*x + 1 : x;
        unsigned sx = hires ? 2*x : x;
        pixel main = line.main[mx], sub = line.sub[sx];
        bool in_window = window(p, 5, x);
        bool show = color_gate(p->reg[0x30] >> 6, in_window);
        bool math = color_gate((p->reg[0x30] >> 4) & 3, in_window);
        unsigned color = screen_color(p, main, sub, show, math);
        if (p->width == 512) {
            unsigned left = wide ? screen_color(p, sub, main, show, math) : color;
            out[2*x] = (uint16_t)bright(left, level);
            out[2*x+1] = (uint16_t)bright(color, level);
        } else
            out[x] = (uint16_t)bright(color, level);
    }
}
