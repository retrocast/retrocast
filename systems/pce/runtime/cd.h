/* The CD-ROM² unit: the drive behind its SCSI bus, CD audio, the ADPCM chip
 * with its 64 KB, the fader and the unit's interrupts ($1800-$180F). The
 * System Card is the HuCard in the slot, the player's own dump. */
#ifndef PCE_CD_H
#define PCE_CD_H

#include <stdint.h>

#include "disc.h"

enum { PCE_CD_CLOCK = 122892 * DISC_RATE };  /* 9.2169 MHz: 75 sectors, and 209 clocks a sample of CD audio */

typedef struct {
    uint32_t reads, writes;
    uint8_t data[2048];
} PceCdBuffer;

typedef struct {
    uint32_t to_sector, to_sample, to_adpcm, to_fade;  /* unit clocks until each next happens */

    /* the drive */
    uint8_t mode, after_seek, play_mode;  /* cd.c's enums */
    uint32_t seek;                        /* sectors' time left of a seek */
    int32_t lba, start, end;              /* where the laser is; the command's range, end not included */

    /* the SCSI bus and its commands */
    uint8_t rst, ack, sel, io, cd, msg, req, bsy;
    uint8_t selected, bus;
    uint8_t ack_clocks;                   /* until the unit itself takes ACK back */
    uint8_t last_sent, message_next, message_sent, status_sent;
    PceCdBuffer command, reply;

    uint8_t irq_mask, irq;                /* $1802, $1803: bits 2 ADPCM half, 3 ADPCM end, 5 done, 6 ready */
    uint8_t right, fade, regs[16];        /* which channel $1805 reads; $180F; the last value written to each */

    /* CD audio */
    uint8_t sector[DISC_AUDIO_SECTOR];
    uint32_t at;                          /* in sector, bytes; its size: silence */
    int16_t sample[4][2];                 /* the last ones, oldest first */
    uint32_t fade_left, fade_length;      /* ms; length 0: no fade */

    /* ADPCM */
    uint8_t ram[0x10000];
    uint16_t read_at, write_at, latch;
    uint32_t length;
    uint8_t read_data, write_data, read_wait, write_wait;
    uint8_t control, dma, divider, period, playing, nibble, byte;
    int16_t level;
    uint8_t step;

    uint8_t super_ram[0x30000];           /* a Super System Card's, at banks $68-$7F */
    uint64_t rest;                        /* of a unit clock, in master clocks * PCE_CD_CLOCK */
    Disc *disc;                           /* owned; NULL: no CD unit */
} PceCd;

void pce_cd_reset(PceCd *c);
/* Runs it for master clocks of the machine. */
void pce_cd_run(PceCd *c, unsigned clocks);
uint8_t pce_cd_read(PceCd *c, unsigned reg);  /* reg 0-15; the backup RAM's lock is pce.c's */
void pce_cd_write(PceCd *c, unsigned reg, uint8_t v);
static inline int pce_cd_irq(const PceCd *c) { return (c->irq & c->irq_mask & 0x6C) != 0; }
/* Adds its sound, as it is now, to one sample (left, right). */
void pce_cd_mix(const PceCd *c, int16_t *out);
/* 1 when every index and count is one the unit can have (a state read from a file). */
int pce_cd_sane(const PceCd *c);

#endif
