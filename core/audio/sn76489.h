/* The SN76489 PSG (Sega's variant, in the Master System's VDP; the
 * SG-1000's own chip): three square channels and a noise channel. The
 * system steps it in CPU clocks (T-states) and takes samples from it. */
#ifndef RETROCAST_SN76489_H
#define RETROCAST_SN76489_H

#include <stdint.h>

typedef struct {
    uint16_t period[3];             /* 10-bit tone periods */
    uint8_t noise;                  /* bit 2: white, bits 1-0: rate (3 = tone 2's) */
    uint8_t vol[4];                 /* 4-bit attenuation */
    uint16_t count[4];
    uint8_t out[4];
    uint16_t lfsr;
    uint8_t latch;
    uint64_t next;                  /* T-state of the next counter step */
    uint8_t stereo;                 /* Game Gear port $06: bit n channel n on the right, bit n+4 on the left */
    float acc[2], level[2];         /* left, right */
    unsigned steps;
} Sn76489;

void sn76489_reset(Sn76489 *p);
void sn76489_run(Sn76489 *p, uint64_t tstates);  /* step up to this T-state */
void sn76489_write(Sn76489 *p, uint8_t v);
/* One sample, the average since the last: returns the left side, *right the right. */
float sn76489_take(Sn76489 *p, float *right);

#endif
