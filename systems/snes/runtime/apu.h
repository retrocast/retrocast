#ifndef SNES_APU_H
#define SNES_APU_H

#include "sdsp.h"
#include "spc700.h"

enum { SNES_APU_IPL_SIZE = 64, SNES_APU_RAM_SIZE = 65536 };

typedef struct {
    unsigned divider;
    uint8_t target, count, output;
    bool stage, line;
} snes_apu_timer;

typedef struct {
    spc700_state cpu;
    snes_sdsp dsp;
    uint8_t ram[SNES_APU_RAM_SIZE], ipl[SNES_APU_IPL_SIZE];
    uint8_t to_apu[4], from_apu[4], aux[2];
    snes_apu_timer timer[3];
    uint8_t test, control, dsp_address;
    bool has_ipl, dsp_half;
} snes_apu;

/* the console's boot program, built in */
extern const uint8_t snes_apu_ipl[SNES_APU_IPL_SIZE];
/* The machine passes snes_apu_ipl; NULL maps none (the APU's own tests). */
void snes_apu_power(snes_apu *apu, const uint8_t *ipl);
/* Run one SPC700 instruction or halted bus iteration. The return value
 * is elapsed APU oscillator clocks, independent of the main CPU clock. */
unsigned snes_apu_step(snes_apu *apu, snes_audio_sample emit, void *context);
uint8_t snes_apu_port_read(const snes_apu *apu, unsigned port);
void snes_apu_port_write(snes_apu *apu, unsigned port, uint8_t value);

#endif
