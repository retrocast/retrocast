#ifndef SNES_DSP1_H
#define SNES_DSP1_H

#include <stdbool.h>
#include <stdint.h>

enum { SNES_DSP1_FIRMWARE_SIZE = 8192, SNES_DSP1_CLOCK = 7600000 };

typedef struct {
    bool carry, zero, sign, saved_sign, overflow, sticky_overflow;
} snes_dsp1_flags;

typedef struct {
    uint32_t program[2048];
    uint16_t data[1024], ram[256], stack[16];
    uint16_t accumulator[2], pc, rp, tr, trb, dr, sr, serial_out;
    uint16_t k, l, product_high, product_low;
    uint8_t dp, sp;
    snes_dsp1_flags flags[2];
} snes_dsp1;

void snes_dsp1_power(snes_dsp1 *dsp, const uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE]);
void snes_dsp1_run(snes_dsp1 *dsp, unsigned ticks);
uint8_t snes_dsp1_read(snes_dsp1 *dsp, bool status);
void snes_dsp1_write(snes_dsp1 *dsp, bool status, uint8_t value);

#endif
