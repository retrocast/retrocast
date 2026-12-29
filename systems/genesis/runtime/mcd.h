/* The Mega CD / Sega CD under a Mega Drive: its own 68000 with 512 KB of
 * program RAM, 256 KB of word RAM shared with the console, the gate array
 * between the two (registers, interrupts, timer, the picture rotation
 * unit), the drive and its CD controller, CD audio, the eight-voice PCM chip
 * and the 8 KB of backup RAM. The BIOS is the player's own dump.
 *
 * It never interrupts the console, so it runs only when the console looks at
 * something the two share, or takes its sound: mcd_run brings it to that clock. */
#ifndef GENESIS_MCD_H
#define GENESIS_MCD_H

#include <stddef.h>
#include <stdint.h>

#include "disc.h"
#include "m68k_cpu.h"

enum { MCD_CLOCK = 12500000, MCD_BIOS_SIZE = 0x20000, MCD_SOUND_MAX = 2048 };

typedef struct {
    uint8_t enable, envelope, pan, start;
    uint16_t step, loop;
    uint32_t address;            /* 16.11 */
} McdVoice;

typedef struct Mcd {
    M68k cpu;                   /* first: the shared bus hooks can recover the unit from it */
    uint16_t pram[0x40000];      /* program RAM, as words */
    uint16_t wram[0x20000];      /* word RAM; as two banks of 1 Mbit: even and odd words */
    uint8_t bram[0x2000];        /* backup RAM */

    /* the timeline: the console's master clock it has reached, and what is left of a clock of this
     * 68000; when each part is due next, in this 68000's clocks */
    uint64_t master, target;
    uint32_t master_hz, rest;
    uint64_t next, tick_at, cd_at, sound_at, dma_at, gpu_at;
    uint32_t cd_rest, sound_rest;

    /* the gate array */
    uint8_t run, request, halt, reset;   /* the console's hold on this 68000; it starts from its vectors next */
    uint8_t mode_1m, to_sub, select, swap;  /* word RAM: two banks; this side has it (2 Mbit); the bank; a swap is asked for */
    uint8_t priority, bank, protect;     /* pixel writes; the console's 128 KB of program RAM; its write-protected start */
    uint16_t dma_latch;                  /* word RAM read by the VDP's DMA comes one word late */
    uint32_t hint_vector;                /* the console's level 4 vector */
    uint8_t cfm, cfs, led;
    uint16_t command[8], status[8];      /* the words each side leaves for the other */
    uint8_t irq_mask, irq;               /* bits 1-6: enabled, pending */
    uint8_t timer, timer_count;
    uint16_t stopwatch;
    /* an access to word RAM the console has: this 68000 waits for it. A read's instruction starts again then
     * (Mortal Kombat reads a moment too early); writes are kept, as what the instruction read may be gone */
    uint8_t retry, held;
    struct { uint32_t addr; uint16_t data; uint8_t strobe; } hold[40];

    /* rotation and scaling */
    struct {
        uint8_t active, repeat, big_stamp, big_map, vcells, offset, vdots, color;
        uint16_t hdots, font;
        uint32_t map_base, map, image_base, image, vector_base, vector;  /* map, vector: words; image: pixels */
    } gpu;

    /* the CD controller (Sanyo LC8951) */
    struct {
        uint8_t ram[0x4000];
        uint8_t reg, destination;
        uint32_t address;                /* where a DMA writes */
        uint16_t source, target, pointer, length;
        uint8_t enable, active, busy, ready, completed;          /* the transfer */
        uint8_t sout_wait, sout_active, sout_busy;
        uint8_t irq, irq_mask;           /* IFSTAT's order: bits 5 decoder, 6 transfer, 7 command */
        uint8_t ctrl0, ctrl1, valid;
        uint8_t header[4];
    } cdc;

    /* the drive */
    struct {
        uint8_t state, after_seek, track, clock_on, reply_due;
        uint16_t latency, count;         /* drive periods left of a seek; ticks to the next period */
        int32_t sector;
        uint8_t status[10], command[10];
        uint16_t attenuator, attenuated;
        uint8_t audio[DISC_AUDIO_SECTOR];
        uint16_t at;                     /* in audio, bytes */
        uint8_t loaded;                  /* audio holds `sector` */
        int16_t sample[4][2];            /* the last ones, oldest first */
        uint8_t subcode;
    } cdd;

    /* the PCM chip (Ricoh RF5C164) */
    struct {
        uint8_t ram[0x10000];
        uint8_t enable, bank, voice;
        McdVoice v[8];
        int16_t out[2];
    } pcm;

    float sound[MCD_SOUND_MAX][2];       /* at the Genesis' own rate, one for each of its samples */
    uint16_t sound_r, sound_w;

    Disc *disc;                          /* owned; NULL: no disc in the drive */
} Mcd;

/* A console's BIOS: its region, 'J', 'U' or 'E'; 0 when it is not one. */
int mcd_bios_region(const uint8_t *bios, size_t size);
/* The region of a game's disc, from the security code its first sector holds; 0 when it is no game. */
int mcd_disc_region(const uint8_t *sector, size_t size);

/* Power on, with the disc in the drive (owned from now on). master_hz: the console's clock. NULL: out of memory. */
Mcd *mcd_new(Disc *disc, uint32_t master_hz);
uint16_t mcd_sub_read(Mcd *m, uint32_t addr, unsigned strobe);  /* aligned, above program RAM */
void mcd_sub_write(Mcd *m, uint32_t addr, uint16_t data, unsigned strobe);
void mcd_sub_iack(Mcd *m, int level);
void mcd_free(Mcd *m);  /* NULL is fine */
void mcd_reset(Mcd *m);
void mcd_run(Mcd *m, uint64_t master);  /* up to this clock of the console */

/* The console's side at this clock; a: $000000-$3FFFFF or $A12000-$A120FF. open: the bus as it was left. */
uint16_t mcd_read(Mcd *m, uint64_t master, uint32_t a, uint16_t open, const uint8_t *bios);
void mcd_write(Mcd *m, uint64_t master, uint32_t a, uint16_t v, unsigned strobe);
uint16_t mcd_dma_read(Mcd *m, uint64_t master, uint32_t a, uint16_t open, const uint8_t *bios);
/* Its sound for the console's next sample, added to *l and *r. */
void mcd_mix(Mcd *m, float *l, float *r);

/* The disc's part in a state's identity, and why a state read from a file cannot be run, or NULL. */
uint32_t mcd_disc_hash(const Mcd *m);
const char *mcd_state_bad(Mcd *s, uint64_t master, uint32_t master_hz);

#endif
