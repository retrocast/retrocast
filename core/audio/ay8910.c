/* The AY-3-8910 (ay8910.h), from its data sheet (General Instrument, 1979):
 * a tone channel's output flips every 8 x period chip clocks (periods 0
 * and 1 the same); the noise shifts its 17-bit register (taps 0 and 3)
 * every 16 x period; the envelope steps through 16 levels, one every
 * 16 x period, its shape set by register 13 (continue, attack, alternate,
 * hold); the mixer (register 7) ORs each disabled source high. Levels are
 * about 3 dB a step. One step here is 8 chip clocks: 16 CPU clocks. */
#include <string.h>

#include "ay8910.h"

#define AY_STEP_CLOCKS 16

static const uint8_t MASK[16] = {0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F, 0xFF,
                                 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F, 0xFF, 0xFF};

static const float VOL[16] = {  /* 2^((n-15)/2), level 0 silent */
    0.0f, 0.0078f, 0.0110f, 0.0156f, 0.0221f, 0.0313f, 0.0442f, 0.0625f,
    0.0884f, 0.1250f, 0.1768f, 0.2500f, 0.3536f, 0.5000f, 0.7071f, 1.0f
};

static void env_restart(Ay8910 *p) {
    p->env_pos = 0;
    p->env_hold = 0;
    p->env_attack = p->reg[13] & 4 ? 15 : 0;
    p->env_level = (uint8_t)(15 ^ p->env_attack);  /* attack starts at 0, decay at 15 */
}

static void env_step(Ay8910 *p) {
    if (p->env_hold) return;
    if (++p->env_pos < 16) { p->env_level = (uint8_t)(p->env_pos ^ 15 ^ p->env_attack); return; }
    uint8_t shape = p->reg[13];
    if (!(shape & 8)) p->env_hold = 1, p->env_level = 0;  /* one ramp, then silence */
    else if (shape & 1) p->env_hold = 1, p->env_level = (uint8_t)((shape & 2 ? 15 : 0) ^ p->env_attack);  /* hold: the last level, or its opposite */
    else {
        if (shape & 2) p->env_attack ^= 15;
        p->env_pos = 0;
        p->env_level = (uint8_t)(15 ^ p->env_attack);
    }
}

static unsigned period(const Ay8910 *p, int ch) {
    unsigned n = (unsigned)(p->reg[ch * 2] | (p->reg[ch * 2 + 1] & 15) << 8);
    return n ? n : 1;
}

static void step(Ay8910 *p) {
    for (int i = 0; i < 3; i++)
        if (++p->count[i] >= period(p, i)) p->count[i] = 0, p->out[i] ^= 1;
    if ((p->noise_half ^= 1) == 0 && ++p->noise_count >= (p->reg[6] ? p->reg[6] : 1)) {
        p->noise_count = 0;
        p->lfsr = p->lfsr >> 1 | ((p->lfsr ^ p->lfsr >> 3) & 1) << 16;
    }
    unsigned env_period = (unsigned)(p->reg[11] | p->reg[12] << 8);
    if (++p->env_count >= 2 * (env_period ? env_period : 1)) p->env_count = 0, env_step(p);
    float sum = 0;
    for (int i = 0; i < 3; i++) {
        unsigned tone = p->out[i] | (p->reg[7] >> i & 1), noise = (p->lfsr & 1) | (p->reg[7] >> (i + 3) & 1);
        if (tone & noise) sum += VOL[p->reg[8 + i] & 16 ? p->env_level : p->reg[8 + i] & 15];
    }
    p->acc += sum * (1.0f / 3);
    p->steps++;
}

void ay8910_run(Ay8910 *p, uint64_t tstates) {
    for (; p->next <= tstates; p->next += AY_STEP_CLOCKS) step(p);
}

void ay8910_address(Ay8910 *p, uint8_t v) { p->addr = v & 15; }

void ay8910_write(Ay8910 *p, uint8_t v) {
    p->reg[p->addr] = v & MASK[p->addr];
    if (p->addr == 13) env_restart(p);
}

uint8_t ay8910_read(const Ay8910 *p) { return p->reg[p->addr]; }

void ay8910_fix(Ay8910 *p) {
    for (int i = 0; i < 16; i++) p->reg[i] &= MASK[i];
    for (int i = 0; i < 3; i++) p->out[i] &= 1;
    p->addr &= 15, p->env_level &= 15, p->env_attack &= 15, p->lfsr &= 0x1FFFF;
}

void ay8910_reset(Ay8910 *p) {
    memset(p, 0, sizeof *p);
    p->lfsr = 1;
    p->reg[7] = 0xFF;  /* everything off */
    env_restart(p);
    p->next = AY_STEP_CLOCKS;
}

/* One sample: the average since the last one, less a slow-moving DC level. */
float ay8910_take(Ay8910 *p) {
    float v = p->steps ? p->acc / (float)p->steps : 0;
    p->acc = 0, p->steps = 0;
    p->level += (v - p->level) * 0.002f;
    return v - p->level;
}
