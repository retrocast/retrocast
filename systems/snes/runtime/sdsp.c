/* S-DSP phase order and signal processing adapted from ares.
 * SPDX-License-Identifier: ISC
 *
 * Copyright (c) 2004-2025 ares team, Near et al
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
#include "sdsp.h"

#include <string.h>

#include <stddef.h>

enum {
    MVOLL = 0x0c, MVOLR = 0x1c, EVOLL = 0x2c, EVOLR = 0x3c, KON = 0x4c,
    KOFF = 0x5c, FLG = 0x6c, ENDX = 0x7c, EFB = 0x0d, PMON = 0x2d,
    NON = 0x3d, EON = 0x4d, DIR = 0x5d, ESA = 0x6d, EDL = 0x7d
};
enum { RELEASE, ATTACK, DECAY, SUSTAIN };

static int signed_byte(unsigned value)
{
    return (int)((value & 0xffu) ^ 0x80u) - 0x80;
}

static int signed_word(unsigned value)
{
    return (int)((value & 0xffffu) ^ 0x8000u) - 0x8000;
}

/* Signed shifts in the DSP round towards negative infinity. */
static int shift(int value, unsigned bits)
{
    return value >= 0 ? (int)((unsigned)value >> bits)
                      : -1 - (int)((unsigned)(-1 - value) >> bits);
}

static int clamp_sample(int value)
{
    if (value > 32767)
        return 32767;
    if (value < -32768)
        return -32768;
    return value;
}

static unsigned ram_word(const uint8_t *ram, uint16_t address)
{
    return ram[address] | ((unsigned)ram[(uint16_t)(address + 1)] << 8);
}

void snes_sdsp_reset(snes_sdsp *dsp)
{
    /* memset, not a struct literal: MSVC copies a literal's stack padding,
     * and save states hash the padding. */
    memset(dsp, 0, sizeof *dsp);
    dsp->noise = 0x4000;
    dsp->key_sample = dsp->echo_readonly = true;
    dsp->registers[FLG] = 0xe0;
    for (unsigned i = 0; i < 8; ++i)
        dsp->voice[i].brr_offset = 1;
}

uint8_t snes_sdsp_read(const snes_sdsp *dsp, uint8_t address)
{
    return dsp->registers[address & 0x7f];
}

void snes_sdsp_write(snes_sdsp *dsp, uint8_t address, uint8_t value)
{
    if (address & 0x80)
        return;
    if (address == ENDX) {
        for (unsigned i = 0; i < 8; ++i)
            dsp->voice[i].end = false;
        value = 0;
    } else if (address == KON) {
        dsp->key_pending = value;
    } else if ((address & 15u) == 8) {
        dsp->envx = value;
    } else if ((address & 15u) == 9) {
        dsp->outx = value;
    }
    dsp->registers[address] = value;
}

static bool counter_event(const snes_sdsp *dsp, unsigned rate)
{
    static const unsigned periods[32] = {
        0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
        64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1
    };
    static const unsigned offsets[3] = {536, 0, 1040};
    unsigned bias = rate < 30 ? offsets[rate % 3] : 0;
    return rate && (dsp->counter + bias) % periods[rate] == 0;
}

static int exponential_decay(int level)
{
    --level;
    return level - shift(level, 8);
}

static void envelope_tick(const snes_sdsp *dsp, sdsp_voice *v, const uint8_t *registers)
{
    int level = (int)v->envelope;
    if (v->envelope_mode == RELEASE) {
        v->envelope = v->envelope > 8 ? v->envelope - 8 : 0;
        return;
    }
    unsigned rate;
    unsigned setting;
    if (dsp->adsr & 0x80) {
        setting = registers[6];
        if (v->envelope_mode == ATTACK) {
            rate = 2 * (dsp->adsr & 15u) + 1;
            level += rate == 31 ? 1024 : 32;
        } else {
            level = exponential_decay(level);
            rate = v->envelope_mode == DECAY ? 16 + 2 * ((dsp->adsr >> 4) & 7u)
                                             : setting & 31u;
        }
    } else {
        setting = registers[7];
        unsigned mode = setting >> 5;
        rate = setting & 31u;
        switch (mode) {
        case 0: case 1: case 2: case 3: level = (int)setting * 16; rate = 31; break;
        case 4: level -= 32; break;
        case 5: level = exponential_decay(level); break;
        case 6: level += 32; break;
        case 7: level += (unsigned)v->previous_envelope >= 0x600u ? 8 : 32; break;
        }
    }
    if (v->envelope_mode == DECAY && shift(level, 8) == (int)(setting >> 5))
        v->envelope_mode = SUSTAIN;

    v->previous_envelope = level;
    if (level < 0 || level > 2047) {
        level = level < 0 ? 0 : 2047;
        if (v->envelope_mode == ATTACK)
            v->envelope_mode = DECAY;
    }
    if (counter_event(dsp, rate))
        v->envelope = (unsigned)level;
}

static void decode_brr(const snes_sdsp *dsp, sdsp_voice *v, const uint8_t *ram)
{
    unsigned packed = ((unsigned)dsp->brr_byte << 8) |
        ram[(uint16_t)(v->brr_address + v->brr_offset + 1)];
    unsigned scale = dsp->header >> 4;
    unsigned filter = (dsp->header >> 2) & 3u;
    for (unsigned n = 0; n < 4; ++n) {
        unsigned nibble = (packed >> (12 - 4 * n)) & 15u;
        int sample = (int)(nibble ^ 8u) - 8;
        sample = scale <= 12 ? shift(sample * (1 << scale), 1) : (sample < 0 ? -2048 : 0);
        int p1 = v->decoded[(v->write_index + 11) % 12];
        int p2 = shift(v->decoded[(v->write_index + 10) % 12], 1);
        switch (filter) {
        case 1: sample += shift(p1, 1) + shift(-p1, 5); break;
        case 2: sample += p1 - p2 + shift(p2, 4) + shift(-3 * p1, 6); break;
        case 3: sample += p1 - p2 + shift(-13 * p1, 7) + shift(3 * p2, 4); break;
        }
        v->decoded[v->write_index] = (int16_t)signed_word((unsigned)(2 * clamp_sample(sample)));
        v->write_index = (v->write_index + 1) % 12;
    }
}

/* The coefficient ROM is used in both directions for each fractional phase. */
static int interpolate(const sdsp_voice *v)
{
    static const int16_t gaussian[512] = {
#include "sdsp_gaussian.inc"
    };
    unsigned phase = (v->position >> 4) & 255u;
    unsigned offset = v->write_index + (v->position >> 12);
    int sum = shift(gaussian[255 - phase] * v->decoded[offset % 12], 11)
            + shift(gaussian[511 - phase] * v->decoded[(offset + 1) % 12], 11)
            + shift(gaussian[256 + phase] * v->decoded[(offset + 2) % 12], 11);
    sum = signed_word((unsigned)sum) +
          shift(gaussian[phase] * v->decoded[(offset + 3) % 12], 11);
    return clamp_sample(sum) & ~1;
}

static void mix_voice(snes_sdsp *dsp, unsigned voice, unsigned channel)
{
    int amp = shift(dsp->voice_output * signed_byte(dsp->registers[16 * voice + channel]), 7);
    dsp->main_mix[channel] = clamp_sample(dsp->main_mix[channel] + amp);
    if (dsp->echo_enable & (1u << voice))
        dsp->echo_mix[channel] = clamp_sample(dsp->echo_mix[channel] + amp);
}

static void render_voice(snes_sdsp *dsp, unsigned index)
{
    sdsp_voice *v = &dsp->voice[index];
    unsigned mask = 1u << index;
    if (dsp->modulation & mask)
        dsp->pitch = (unsigned)((int)dsp->pitch +
                       shift(shift(dsp->voice_output, 5) * (int)dsp->pitch, 10)) & 0x7fffu;
    if (v->key_delay) {
        if (v->key_delay == 5) {
            v->brr_address = dsp->next_block;
            v->brr_offset = 1;
            v->write_index = 0;
            dsp->header = 0;
        }
        v->envelope = 0;
        v->previous_envelope = 0;
        v->position = (--v->key_delay & 3u) ? 0x4000u : 0;
        dsp->pitch = 0;
    }
    int input = dsp->noise_enable & mask ? signed_word(dsp->noise * 2) : interpolate(v);
    dsp->voice_output = shift(input * (int)v->envelope, 11) & ~1;
    v->envelope_readback = (uint8_t)(v->envelope >> 4);
    if ((dsp->registers[FLG] & 0x80) || (dsp->header & 3u) == 1) {
        v->envelope_mode = RELEASE;
        v->envelope = 0;
    }
    if (dsp->key_sample) {
        if (dsp->key_off & mask)
            v->envelope_mode = RELEASE;
        if (dsp->key_on & mask) {
            v->key_delay = 5;
            v->envelope_mode = ATTACK;
        }
    }
    if (!v->key_delay)
        envelope_tick(dsp, v, &dsp->registers[index * 16]);
}

enum { DIRECTORY, FETCH, PITCH_HI, BRR_BYTES, RENDER, ADVANCE, RIGHT,
       OUT_LATCH, ENV_LATCH, OUT_STORE, ENV_STORE, FETCH_RENDER };

static inline void voice_phase(snes_sdsp *dsp, uint8_t *ram, unsigned phase, unsigned index)
{
    sdsp_voice *v = &dsp->voice[index];
    uint8_t *reg = &dsp->registers[index * 16];
    switch (phase) {
    case DIRECTORY:
        dsp->directory_entry = (uint16_t)(dsp->directory * 256 + dsp->source * 4);
        dsp->source = reg[4];
        break;
    case FETCH:
        dsp->next_block = (uint16_t)ram_word(ram, (uint16_t)(dsp->directory_entry +
                                                     (v->key_delay ? 0 : 2)));
        dsp->adsr = reg[5];
        dsp->pitch = reg[2];
        break;
    case PITCH_HI: dsp->pitch |= (unsigned)(reg[3] & 0x3f) << 8; break;
    case BRR_BYTES:
        dsp->brr_byte = ram[(uint16_t)(v->brr_address + v->brr_offset)];
        dsp->header = ram[v->brr_address];
        break;
    case FETCH_RENDER:
        voice_phase(dsp, ram, PITCH_HI, index);
        voice_phase(dsp, ram, BRR_BYTES, index);
        voice_phase(dsp, ram, RENDER, index);
        break;
    case RENDER:
        render_voice(dsp, index);
        break;
    case ADVANCE:
        v->looped = false;
        if (v->position >= 0x4000) {
            decode_brr(dsp, v, ram);
            v->brr_offset += 2;
            if (v->brr_offset >= 9) {
                v->brr_offset = 1;
                v->looped = (dsp->header & 1u) != 0;
                v->brr_address = v->looped ? dsp->next_block : (uint16_t)(v->brr_address + 9);
            }
        }
        v->position = (v->position & 0x3fffu) + dsp->pitch;
        if (v->position > 0x7fff)
            v->position = 0x7fff;
        mix_voice(dsp, index, 0);
        break;
    case RIGHT:
        mix_voice(dsp, index, 1);
        v->end = v->key_delay != 5 && (v->end || v->looped);
        break;
    case OUT_LATCH: dsp->outx = (uint8_t)shift(dsp->voice_output, 8); break;
    case ENV_LATCH:
        dsp->registers[ENDX] = 0;
        for (unsigned i = 0; i < 8; ++i)
            dsp->registers[ENDX] |= (uint8_t)((unsigned)dsp->voice[i].end << i);
        dsp->envx = v->envelope_readback;
        break;
    case OUT_STORE: reg[9] = dsp->outx; break;
    case ENV_STORE: reg[8] = dsp->envx; break;
    }
}
static int fir(const snes_sdsp *dsp, unsigned channel, unsigned tap)
{
    unsigned offset = (dsp->echo_history_index + tap + 1) & 7u;
    return shift(dsp->echo_history[channel][offset] *
                 signed_byte(dsp->registers[0x0f + 16 * tap]), 6);
}

static void echo_load(snes_sdsp *dsp, const uint8_t *ram, unsigned channel)
{
    uint16_t address = (uint16_t)(dsp->echo_address + channel * 2);
    int input = signed_word(ram_word(ram, address));
    dsp->echo_history[channel][dsp->echo_history_index] = (int16_t)shift(input, 1);
}

static void echo_store(snes_sdsp *dsp, uint8_t *ram, unsigned channel)
{
    if (!dsp->echo_readonly) {
        uint16_t address = (uint16_t)(dsp->echo_address + channel * 2);
        unsigned value = (unsigned)dsp->echo_mix[channel] & 0xffffu;
        ram[address] = (uint8_t)value;
        ram[(uint16_t)(address + 1)] = (uint8_t)(value >> 8);
    }
    dsp->echo_mix[channel] = 0;
}

static int output_sample(const snes_sdsp *dsp, unsigned channel)
{
    int main_volume = signed_byte(dsp->registers[channel ? MVOLR : MVOLL]);
    int echo_volume = signed_byte(dsp->registers[channel ? EVOLR : EVOLL]);
    return clamp_sample(signed_word((unsigned)shift(dsp->main_mix[channel] * main_volume, 7)) +
                        signed_word((unsigned)shift(dsp->echo_input[channel] * echo_volume, 7)));
}

static void echo_phase(snes_sdsp *dsp, uint8_t *ram, snes_audio_sample emit, void *context)
{
    switch (dsp->phase) {
    case 22:
        dsp->echo_history_index = (dsp->echo_history_index + 1) & 7u;
        dsp->echo_address = (uint16_t)(dsp->echo_page * 256 + dsp->echo_offset);
        echo_load(dsp, ram, 0);
        for (unsigned channel = 0; channel < 2; ++channel)
            dsp->echo_input[channel] = fir(dsp, channel, 0);
        break;
    case 23:
        for (unsigned channel = 0; channel < 2; ++channel)
            dsp->echo_input[channel] += fir(dsp, channel, 1) + fir(dsp, channel, 2);
        echo_load(dsp, ram, 1);
        break;
    case 24:
        for (unsigned channel = 0; channel < 2; ++channel)
            dsp->echo_input[channel] += fir(dsp, channel, 3) + fir(dsp, channel, 4) + fir(dsp, channel, 5);
        break;
    case 25:
        for (unsigned channel = 0; channel < 2; ++channel) {
            int partial = signed_word((unsigned)(dsp->echo_input[channel] + fir(dsp, channel, 6)));
            dsp->echo_input[channel] = clamp_sample(partial + signed_word((unsigned)fir(dsp, channel, 7))) & ~1;
        }
        break;
    case 26:
        dsp->main_mix[0] = output_sample(dsp, 0);
        for (unsigned channel = 0; channel < 2; ++channel) {
            int feedback = shift(dsp->echo_input[channel] * signed_byte(dsp->registers[EFB]), 7);
            dsp->echo_mix[channel] = clamp_sample(dsp->echo_mix[channel] + signed_word((unsigned)feedback)) & ~1;
        }
        break;
    case 27: {
        int left = dsp->main_mix[0];
        int right = output_sample(dsp, 1);
        dsp->main_mix[0] = dsp->main_mix[1] = 0;
        if (dsp->registers[FLG] & 0x40)
            left = right = 0;
        if (emit)
            emit(context, (int16_t)left, (int16_t)right);
        break;
    }
    case 28: dsp->echo_readonly = (dsp->registers[FLG] & 0x20) != 0; break;
    case 29:
        dsp->echo_page = dsp->registers[ESA];
        if (!dsp->echo_offset)
            dsp->echo_length = (dsp->registers[EDL] & 15u) * 2048;
        dsp->echo_offset += 4;
        if (dsp->echo_offset >= dsp->echo_length)
            dsp->echo_offset = 0;
        echo_store(dsp, ram, 0);
        dsp->echo_readonly = (dsp->registers[FLG] & 0x20) != 0;
        break;
    case 30: echo_store(dsp, ram, 1); break;
    }
}

static void latch_registers(snes_sdsp *dsp)
{
    switch (dsp->phase) {
    case 27: dsp->modulation = dsp->registers[PMON] & 0xfe; break;
    case 28:
        dsp->noise_enable = dsp->registers[NON];
        dsp->echo_enable = dsp->registers[EON];
        dsp->directory = dsp->registers[DIR];
        break;
    case 29:
        dsp->key_sample = !dsp->key_sample;
        if (dsp->key_sample)
            dsp->key_pending &= (uint8_t)~dsp->key_on;
        break;
    case 30: {
        if (dsp->key_sample) {
            dsp->key_on = dsp->key_pending;
            dsp->key_off = dsp->registers[KOFF];
        }
        dsp->counter = dsp->counter ? dsp->counter - 1 : 30719;
        if (counter_event(dsp, dsp->registers[FLG] & 31u)) {
            unsigned feedback = ((dsp->noise ^ (dsp->noise >> 1)) & 1u) << 14;
            dsp->noise = (dsp->noise >> 1) | feedback;
        }
        break;
    }
    }
}

/* Shared BRR and envelope latches are used by several voices within one
 * phase. Keep their order explicit so a register write can land between
 * phases without moving the corresponding RAM access. */
void snes_sdsp_tick(snes_sdsp *dsp, uint8_t *ram, snes_audio_sample emit, void *context)
{
    if (dsp->phase >= 27)
        latch_registers(dsp);
    /* Each stage and voice is constant within its phase. */
#define V(stage, voice) voice_phase(dsp, ram, stage, voice)
    switch (dsp->phase) {
    case  0: V(RIGHT, 0); V(FETCH, 1); break;
    case  1: V(OUT_LATCH, 0); V(FETCH_RENDER, 1); break;
    case  2: V(ENV_LATCH, 0); V(ADVANCE, 1); V(DIRECTORY, 3); break;
    case  3: V(OUT_STORE, 0); V(RIGHT, 1); V(FETCH, 2); break;
    case  4: V(ENV_STORE, 0); V(OUT_LATCH, 1); V(FETCH_RENDER, 2); break;
    case  5: V(ENV_LATCH, 1); V(ADVANCE, 2); V(DIRECTORY, 4); break;
    case  6: V(OUT_STORE, 1); V(RIGHT, 2); V(FETCH, 3); break;
    case  7: V(ENV_STORE, 1); V(OUT_LATCH, 2); V(FETCH_RENDER, 3); break;
    case  8: V(ENV_LATCH, 2); V(ADVANCE, 3); V(DIRECTORY, 5); break;
    case  9: V(OUT_STORE, 2); V(RIGHT, 3); V(FETCH, 4); break;
    case 10: V(ENV_STORE, 2); V(OUT_LATCH, 3); V(FETCH_RENDER, 4); break;
    case 11: V(ENV_LATCH, 3); V(ADVANCE, 4); V(DIRECTORY, 6); break;
    case 12: V(OUT_STORE, 3); V(RIGHT, 4); V(FETCH, 5); break;
    case 13: V(ENV_STORE, 3); V(OUT_LATCH, 4); V(FETCH_RENDER, 5); break;
    case 14: V(ENV_LATCH, 4); V(ADVANCE, 5); V(DIRECTORY, 7); break;
    case 15: V(OUT_STORE, 4); V(RIGHT, 5); V(FETCH, 6); break;
    case 16: V(ENV_STORE, 4); V(OUT_LATCH, 5); V(FETCH_RENDER, 6); break;
    case 17: V(DIRECTORY, 0); V(ENV_LATCH, 5); V(ADVANCE, 6); break;
    case 18: V(OUT_STORE, 5); V(RIGHT, 6); V(FETCH, 7); break;
    case 19: V(ENV_STORE, 5); V(OUT_LATCH, 6); V(FETCH_RENDER, 7); break;
    case 20: V(DIRECTORY, 1); V(ENV_LATCH, 6); V(ADVANCE, 7); break;
    case 21: V(OUT_STORE, 6); V(RIGHT, 7); V(FETCH, 0); break;
    case 22: V(PITCH_HI, 0); V(ENV_STORE, 6); V(OUT_LATCH, 7); break;
    case 23: V(ENV_LATCH, 7); break;
    case 24: V(OUT_STORE, 7); break;
    case 25: V(BRR_BYTES, 0); V(ENV_STORE, 7); break;
    case 30: V(RENDER, 0); break;
    case 31: V(ADVANCE, 0); V(DIRECTORY, 2); break;
    }
#undef V
    if (dsp->phase >= 22 && dsp->phase < 31)
        echo_phase(dsp, ram, emit, context);
    dsp->phase = (dsp->phase + 1) & 31u;
}
