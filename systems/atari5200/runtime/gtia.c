#include "gtia.h"
#include <string.h>

uint8_t a52_gtia_read(const A52Gtia *g, unsigned reg, uint8_t triggers) {
    reg &= 31;
    if (reg < 16) return g->collision[reg];
    if (reg < 20) {
        if (g->reg[0x1d] & 4) triggers &= g->trigger_latch;
        return (triggers >> (reg - 16)) & 1;
    }
    if (reg < 0x1f) return 0x0f; /* PAL ($14) reads NTSC; $15-$1E read $0F too (Acid5200 gtia_default) */
    if (reg == 0x1f) return (uint8_t)(7 & ~g->reg[0x1f]);
    return 0xff;
}

void a52_gtia_write(A52Gtia *g, unsigned reg, uint8_t value) {
    reg &= 31;
    if (reg == 0x1e) memset(g->collision, 0, sizeof g->collision);
    else {
        g->reg[reg] = value;
        if (reg >= 0x0d && reg <= 0x11) g->graphics[reg - 0x0d] = value;
        if (reg == 0x1d && !(value & 4)) g->trigger_latch = 15;
    }
}

void a52_gtia_latch(A52Gtia *g, const uint8_t *dma, unsigned mask, int even, uint8_t triggers) {
    g->trigger_latch &= triggers;
    for (unsigned i = 0; i < 5; ++i) {
        if (!(mask & (1u << i))) continue;
        unsigned delayed = i == 4 ? g->reg[0x1c] & 15 : (g->reg[0x1c] >> (i + 4)) & 1;
        unsigned preserve = 0;
        if (even) {
            if (i < 4) preserve = delayed ? 255 : 0;
            else for (unsigned j = 0; j < 4; ++j)
                if (delayed & (1u << j)) preserve |= 3u << (2 * j);
        }
        g->graphics[i] = (uint8_t)((g->graphics[i] & preserve) | (dma[i] & ~preserve));
    }
}

static void shift_sprite(A52Sprite *sprite, unsigned start, unsigned end, unsigned position,
                         unsigned size, unsigned graphics, uint8_t bit, uint8_t objects[192]) {
    if (!sprite->data && (!graphics || position < start || position >= end)) return;
    if (!sprite->data && position > start) start = position;
    for (unsigned clock = start; clock < end; ++clock) {
        if (clock == position) {
            /* The comparator adds the latch to any bits still in flight. */
            if (sprite->phase) sprite->data <<= 1;
            sprite->data |= (uint8_t)graphics;
            sprite->phase = 0;
        }
        if (clock >= 32 && (sprite->data & 0x80)) objects[clock - 32] |= bit;
        sprite->phase = (uint8_t)((sprite->phase + 1) & size);
        if (!sprite->phase) sprite->data <<= 1;
        if (!sprite->data && clock >= position) break;
    }
}

void a52_gtia_objects(A52Gtia *g, unsigned first, unsigned end, uint8_t objects[192]) {
    memset(objects + first, 0, end - first);
    unsigned start = first ? first + 32 : 0;
    for (unsigned n = 0; n < 4; ++n) {
        shift_sprite(&g->sprites[n], start, end + 32, g->reg[n], g->reg[8 + n] & 3,
                     g->graphics[n], (uint8_t)(1u << n), objects);
        shift_sprite(&g->sprites[n + 4], start, end + 32, g->reg[4 + n], g->reg[12] >> (2 * n) & 3,
                     (g->graphics[4] >> (2 * n) & 3) << 6, (uint8_t)(16u << n), objects);
    }
}

/* Field 0 is background and fields 1 through 4 are PF0 through PF3. */
uint8_t a52_gtia_pixel(A52Gtia *g, unsigned objects_here, unsigned field, uint8_t color, int hires_on) {
    if (!objects_here) return color;
    unsigned players = objects_here & 15, missiles = objects_here >> 4;

    unsigned pf = field && field != A52_UNLIT_PF2 ? 1u << (field - 1) : 0;
    if (field == A52_UNLIT_PF2) field = 3; /* Keep PF2 color and priority. */
    for (unsigned n = 0; n < 4; ++n) {
        unsigned bit = 1u << n;
        if (missiles & bit) {
            g->collision[n] |= (uint8_t)pf;
            g->collision[8 + n] |= (uint8_t)players;
        }
        if (players & bit) {
            g->collision[4 + n] |= (uint8_t)pf;
            g->collision[12 + n] |= (uint8_t)(players & ~bit);
        }
    }

    if (!(players | missiles)) return color;
    unsigned prior = g->reg[0x1b];
    unsigned fifth = (prior & 16) ? missiles : 0;
    unsigned objects = players | ((prior & 16) ? 0 : missiles);
    unsigned p01 = objects & 3, p23 = objects & 12;
    int f01 = field == 1 || field == 2;
    int f23 = field >= 3 || fifth;
    int show01 = p01 && !(f01 && (prior & 12)) && !(f23 && (prior & 4));
    int show23 = p23 && !p01 && !(f23 && (prior & 6)) && !(f01 && !(prior & 1));
    int pf23_visible = !(p23 && (prior & 9)) && !(p01 && !(prior & 4));
    int show_f3 = (field == 4 || fifth) && pf23_visible;
    int show_f2 = field == 3 && pf23_visible && !show_f3;
    int show_f01 = f01 && !(p23 && (prior & 1)) && !(p01 && (prior & 3)) && !show_f3;

    unsigned ink = 0;
    if (show01) {
        ink = g->reg[p01 & 1 ? 0x12 : 0x13];
        if ((prior & 32) && p01 == 3) ink |= g->reg[0x13];
    }
    if (show23) {
        ink = g->reg[p23 & 4 ? 0x14 : 0x15];
        if ((prior & 32) && p23 == 12) ink |= g->reg[0x15];
    }
    if (show_f3) ink |= g->reg[0x19];
    if (show_f2 || show_f01) ink |= color;
    if (hires_on) ink = (ink & 0xf0) | (g->reg[0x17] & 14);
    return (uint8_t)(ink & 0xfe);
}
