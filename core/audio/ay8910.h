/* The AY-3-8910 PSG (and Yamaha's YM2149 in AY mode), the MSX's sound:
 * three square channels, one noise generator, one envelope, and two 8-bit
 * I/O ports the system reads and writes itself (reg[14], reg[15]). The
 * system steps it in CPU clocks with the chip at half the CPU's clock (the
 * MSX: 1.79 MHz from a 3.58 MHz Z80) and takes samples from it. */
#ifndef RETROCAST_AY8910_H
#define RETROCAST_AY8910_H

#include <stdint.h>

typedef struct {
    uint8_t reg[16];                /* as written, masked to the bits the chip keeps */
    uint8_t addr;                   /* the latched register number */
    uint16_t count[3], noise_count, env_count;
    uint8_t out[3];                 /* each tone's square wave */
    uint32_t lfsr;                  /* 17-bit noise shift register */
    uint8_t noise_half;             /* the noise counter steps at half the tone rate */
    uint8_t env_pos, env_attack, env_hold, env_level;
    uint64_t next;                  /* T-state of the next step */
    float acc, level;
    unsigned steps;
} Ay8910;

void ay8910_reset(Ay8910 *p);
/* Cuts a loaded state's registers to the bits the chip keeps. */
void ay8910_fix(Ay8910 *p);
void ay8910_run(Ay8910 *p, uint64_t tstates);  /* step up to this T-state */
void ay8910_address(Ay8910 *p, uint8_t v);
void ay8910_write(Ay8910 *p, uint8_t v);       /* to the latched register */
uint8_t ay8910_read(const Ay8910 *p);          /* the latched register (14 and 15: what was written) */
float ay8910_take(Ay8910 *p);                  /* one sample: the average since the last, centred */

#endif
