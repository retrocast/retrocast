// SPDX-License-Identifier: BSD-3-Clause
// Copyright holders: Brad Oliver, Eric Smith, Juergen Buchmueller (MAME).
// Borrow timing, channel stepping and polynomial logic adapted from MAME's
// src/devices/sound/pokey.cpp, including work by the A7800 contributors.

#include "pokey.h"

enum {
    CLOCK_15KHZ = 1, FILTER_2 = 2, FILTER_1 = 4,
    JOIN_34 = 8, JOIN_12 = 16, FAST_3 = 32, FAST_1 = 64, POLY9 = 128,
    SERIAL_COMPLETE = 8, SERIAL_READY = 16,
    TWO_TONE = 8, ASYNC_RX = 16, SERIAL_CLOCK = 0x60, FORCE_BREAK = 0x80,
    VOLUME_ONLY = 16, PURE_TONE = 32, NOISE_4 = 64, BYPASS_POLY5 = 128
};

static void reload(Pokey *chip, unsigned channel) {
    chip->counter[channel] = (uint8_t)~chip->frequency[channel];
    chip->borrow[channel] = 0;
}

static void increment(Pokey *chip, unsigned channel, uint8_t delay) {
    if (++chip->counter[channel] == 0 && !chip->borrow[channel])
        chip->borrow[channel] = delay;
}

static void clock_output(Pokey *chip, unsigned channel) {
    unsigned control = chip->control[channel];
    if (!(control & BYPASS_POLY5) && !(chip->poly5 & 1)) return;
    if (control & PURE_TONE) chip->output[channel] ^= 1;
    else if (control & NOISE_4) chip->output[channel] = chip->poly4 & 1;
    else chip->output[channel] = (chip->audctl & POLY9 ? chip->poly9 : chip->poly17 >> 8) & 1;
}

/* Internal serial output advances on alternate underflows of timer 2 or 4.
 * The output idles high, followed by start, eight data bits and stop. */
static void serial_clock(Pokey *chip, unsigned channel) {
    unsigned clock = chip->skctl & SERIAL_CLOCK;
    if (!clock || channel != (clock == SERIAL_CLOCK ? 1u : 3u)) return;
    chip->serial_phase ^= 1;
    if (chip->serial_phase && (chip->serial_bits || chip->serial_queued)) chip->serial_delay = 2;
}

static void serial_advance(Pokey *chip) {
    if (chip->serial_bits) --chip->serial_bits;
    if (!chip->serial_bits && chip->serial_queued) {
        chip->serial_shift = chip->serial_buffer;
        chip->serial_bits = 10;
        chip->serial_queued = 0;
        pokey_raise(chip, SERIAL_READY);
    }
}

static int serial_mark(const Pokey *chip) {
    unsigned bits = chip->serial_bits;
    return bits <= 1 || (bits < 10 && (chip->serial_shift & (1u << (9 - bits))));
}

static void clock_pair(Pokey *chip, unsigned low, int joined) {
    unsigned high = low + 1;
    if (chip->borrow[low] && --chip->borrow[low] == 0) {
        if (joined) increment(chip, high, 1);
        else reload(chip, low);
        clock_output(chip, low);
        if (low == 0) {
            pokey_raise(chip, 1);
            if ((chip->skctl & 3) && (chip->skctl & TWO_TONE) && !(chip->skctl & FORCE_BREAK) && serial_mark(chip))
                chip->tone_delay = 2;
        } else {
            chip->filter[0] = chip->audctl & FILTER_1 ? chip->output[0] : 1;
        }
    }
    if (chip->borrow[high] && --chip->borrow[high] == 0) {
        if (joined) reload(chip, low);
        reload(chip, high);
        clock_output(chip, high);
        pokey_raise(chip, low == 0 ? 2 : 4);
        if (chip->skctl & 3) serial_clock(chip, high);
        if (low == 0 && (chip->skctl & 3) && (chip->skctl & TWO_TONE)) chip->tone_delay = 2;
        if (low == 2) chip->filter[1] = chip->audctl & FILTER_2 ? chip->output[1] : 1;
    }
}

/* In init mode the 9- and 17-bit registers shift on for a few cycles while
 * ones fill RANDOM from the top (Altirra's pokey.cpp: the shift-out). */
static void init_shift(Pokey *chip) {
    if (chip->init_cycles >= 16) return;
    ++chip->init_cycles;
    unsigned p9 = chip->poly9, p17 = chip->poly17;
    chip->poly9 = (p9 >> 1) | ((~((p9 << 8) ^ (p9 << 3)) & 0x100));
    chip->poly17 = (p17 >> 1) | ((~((p17 << 16) ^ (p17 << 11)) & 0x10000));
}

static void clock_counters(Pokey *chip, unsigned ctl) {
    unsigned p4 = chip->poly4, p5 = chip->poly5;
    unsigned p9 = chip->poly9, p17 = chip->poly17;
    chip->poly4 = ((p4 << 1) | (~((p4 >> 2) ^ (p4 >> 3)) & 1)) & 15;
    chip->poly5 = ((p5 << 1) | (~((p5 >> 2) ^ (p5 >> 4)) & 1)) & 31;
    chip->poly9 = (p9 >> 1) | ((~((p9 << 8) ^ (p9 << 3)) & 0x100));
    chip->poly17 = (p17 >> 1) | ((~((p17 << 16) ^ (p17 << 11)) & 0x10000));

    if (++chip->clock28 == 28) chip->clock28 = 0;
    if (++chip->clock114 == 114) chip->clock114 = 0;
    int base_tick = (ctl & CLOCK_15KHZ ? chip->clock114 : chip->clock28) == 0;
    if (ctl & FAST_1) increment(chip, 0, ctl & JOIN_12 ? 7 : 4);
    else if (base_tick) increment(chip, 0, 4);
    if (base_tick && !(ctl & JOIN_12)) increment(chip, 1, 4);
    /* With no serial device supplying a start bit, async receive holds both timers. */
    if (!(chip->skctl & ASYNC_RX)) {
        if (ctl & FAST_3) increment(chip, 2, ctl & JOIN_34 ? 7 : 4);
        else if (base_tick) increment(chip, 2, 4);
        if (base_tick && !(ctl & JOIN_34)) increment(chip, 3, 4);
    }
}

void pokey_tick(Pokey *chip) {
    unsigned ctl = chip->audctl;
    if (chip->serial_delay && !--chip->serial_delay) serial_advance(chip);
    if (chip->tone_delay && !--chip->tone_delay) {
        reload(chip, 0);
        reload(chip, 1);
    }
    if (chip->skctl & 3) clock_counters(chip, ctl);
    else init_shift(chip);
    /* Reset stops the clocks while in-flight borrows continue to propagate. */
    clock_pair(chip, 2, ctl & JOIN_34);
    clock_pair(chip, 0, ctl & JOIN_12);
    if (chip->stimer_delay && !--chip->stimer_delay) {
        for (unsigned channel = 0; channel < 4; ++channel) {
            reload(chip, channel);
            chip->output[channel] = 0;
        }
        chip->filter[0] = chip->filter[1] = 1;
    }
}

unsigned pokey_quiet(const Pokey *chip) {
    if (chip->serial_delay || chip->tone_delay || chip->stimer_delay) return 0;
    if (chip->borrow[0] | chip->borrow[1] | chip->borrow[2] | chip->borrow[3]) return 0;
    if (!(chip->skctl & 3)) return ~0u;
    if (chip->audctl & (FAST_1 | FAST_3)) return 0;
    return chip->audctl & CLOCK_15KHZ ? 113 - chip->clock114 : 27 - chip->clock28;
}

void pokey_skip(Pokey *chip, unsigned cycles) {
    if (!(chip->skctl & 3)) {
        for (unsigned i = 0; i < cycles && chip->init_cycles < 16; ++i) init_shift(chip);
        return;
    }
    unsigned p4 = chip->poly4, p5 = chip->poly5, p9 = chip->poly9, p17 = chip->poly17;
    for (unsigned i = 0; i < cycles; ++i) {
        p4 = ((p4 << 1) | (~((p4 >> 2) ^ (p4 >> 3)) & 1)) & 15;
        p5 = ((p5 << 1) | (~((p5 >> 2) ^ (p5 >> 4)) & 1)) & 31;
        p9 = (p9 >> 1) | ((~((p9 << 8) ^ (p9 << 3)) & 0x100));
        p17 = (p17 >> 1) | ((~((p17 << 16) ^ (p17 << 11)) & 0x10000));
    }
    chip->poly4 = p4, chip->poly5 = p5, chip->poly9 = p9, chip->poly17 = p17;
    chip->clock28 = (chip->clock28 + cycles) % 28;
    chip->clock114 = (chip->clock114 + cycles) % 114;
}

uint8_t pokey_read(const Pokey *chip, unsigned reg) {
    reg &= 15;
    if (reg < 8) return (uint8_t)~chip->pot[reg];
    switch (reg) {
    case 8: return (uint8_t)~chip->allpot;
    case 9: return (uint8_t)~chip->key;
    case 15: return (uint8_t)~chip->skstat;
    case 10: {
        /* RANDOM: the flip-flops' inverted outputs. In init mode ones come in
         * from the top for 10 cycles, then it reads $FF. */
        uint8_t force = 0;
        if (!(chip->skctl & 3)) {
            if (chip->init_cycles > 10) return 255;
            force = (uint8_t)(0xffe00u >> chip->init_cycles);
        }
        return (uint8_t)(~(chip->audctl & POLY9 ? chip->poly9 : chip->poly17 >> 8) | force);
    }
    case 14:
        /* Bit 3 (serial output complete) is not latched: low while nothing is being sent.
         * shortcut: not while SKCTL holds the serial logic in reset (Acid5200 still passes), and
         * Donkey Kong XM (7800), which probes IRQST before SKCTL is set, jams unless it reads $FF
         * there as in A7800. Check against a console when one is at hand. */
        return (uint8_t)~(chip->irq_pending | ((chip->skctl & 3) && !chip->serial_bits ? SERIAL_COMPLETE : 0));
    default: return 255;
    }
}

void pokey_write(Pokey *chip, unsigned reg, uint8_t value) {
    reg &= 15;
    if (reg < 8) {
        if (reg & 1) chip->control[reg / 2] = value;
        else chip->frequency[reg / 2] = value;
        return;
    }
    switch (reg) {
    case 8: chip->audctl = value; break;
    case 9:
        chip->stimer_delay = 4;
        break;
    case 13:
        if (chip->skctl & 3) {
            chip->serial_buffer = value;
            chip->serial_queued = 1;
        }
        break;
    case 14:
        chip->irq_enable = value;
        chip->irq_pending &= chip->irq_enable;
        break;
    case 15:
        if (!(chip->skctl & 3) || !(value & 3)) {
            chip->poly4 = chip->poly5 = 1;
            chip->clock28 = chip->clock114 = 0;
        }
        /* The 9- and 17-bit registers start from zero when init mode ends,
         * and shift on for a while when it starts. */
        if (!(chip->skctl & 3) && (value & 3)) {
            chip->poly9 = chip->poly17 = 0;
            /* The reset LFSR phases put the first ticks 22 and 81 cycles away. */
            chip->clock28 = 28 - 22;
            chip->clock114 = 114 - 81;
        }
        if ((chip->skctl & 3) && !(value & 3)) chip->init_cycles = 0;
        if ((value & ASYNC_RX) && !(chip->skctl & ASYNC_RX)) {
            reload(chip, 2);
            reload(chip, 3);
        }
        if (!(value & (SERIAL_CLOCK | ASYNC_RX))) chip->serial_phase = 0;
        if (!(value & TWO_TONE)) chip->tone_delay = 0;
        if (!(value & 3)) {
            chip->irq_enable = chip->irq_pending = 0;
            chip->serial_bits = chip->serial_queued = chip->serial_delay = 0;
            chip->tone_delay = 0;
        }
        chip->skctl = value;
        break;
    }
}

unsigned pokey_level(const Pokey *chip) {
    unsigned level = 0;
    for (unsigned channel = 0; channel < 4; ++channel) {
        unsigned control = chip->control[channel];
        unsigned signal = chip->output[channel];
        if (channel < 2) signal ^= chip->filter[channel];
        if (signal || (control & VOLUME_ONLY)) level += control & 15;
    }
    return level;
}

void pokey_raise(Pokey *chip, uint8_t irq) {
    chip->irq_pending |= chip->irq_enable & irq;
}

int pokey_irq(const Pokey *chip) {
    return (chip->irq_enable & (uint8_t)~pokey_read(chip, 14)) != 0;
}
