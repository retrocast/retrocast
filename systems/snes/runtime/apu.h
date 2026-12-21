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

/* Port writes the other side has not reached yet, oldest first. */
enum { SNES_APU_PORT_WRITES = 64 };
typedef struct {
    struct { uint32_t time; uint8_t port, value; } write[SNES_APU_PORT_WRITES];
    unsigned count;
} snes_apu_port_queue;

typedef struct {
    spc700_state cpu;
    snes_sdsp dsp;
    uint8_t ram[SNES_APU_RAM_SIZE], ipl[SNES_APU_IPL_SIZE];
    uint8_t to_apu[4], from_apu[4], aux[2];
    snes_apu_timer timer[3];
    snes_apu_port_queue to_queue, from_queue;
    uint32_t now, time;  /* the console's clock and how far the SPC700 has run; they wrap */
    uint8_t test, control, dsp_address;
    bool has_ipl, dsp_half;
} snes_apu;

/* the console's boot program, built in */
extern const uint8_t snes_apu_cycles[256];
extern const uint8_t snes_apu_ipl[SNES_APU_IPL_SIZE];
/* The machine passes snes_apu_ipl; NULL maps none (the APU's own tests). */
void snes_apu_power(snes_apu *apu, const uint8_t *ipl);
/* Run one SPC700 instruction or halted bus iteration. The return value
 * is elapsed APU oscillator clocks, independent of the main CPU clock. */
unsigned snes_apu_step(snes_apu *apu, snes_audio_sample emit, void *context);
/* The console's side. Run lets clocks oscillator clocks pass; the SPC700 runs an
 * instruction once all its cycles have passed, so that both sides see a port change
 * at the cycle that makes it. */
void snes_apu_run(snes_apu *apu, unsigned clocks, snes_audio_sample emit, void *context);
uint8_t snes_apu_port_read(snes_apu *apu, unsigned port);
/* fraction: the console is part of a clock past the ones it ran, so a read at that clock comes first. */
void snes_apu_port_write(snes_apu *apu, unsigned port, uint8_t value, bool fraction);

#endif
