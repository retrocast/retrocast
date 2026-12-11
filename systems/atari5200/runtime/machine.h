#ifndef ATARI5200_MACHINE_H
#define ATARI5200_MACHINE_H
#include "antic.h"
#include "cart.h"
#include "cpu6502_recomp.h"
#include "pokey.h"

enum { A52_RATE = 44100, A52_POT_MIN = 1, A52_POT_CENTER = 114, A52_POT_MAX = 228, A52_AUDIO_MAX = 1024, A52_CLOCK = 1789772 };

/* A controller. x and y: the stick, A52_POT_*. key: the keypad's KBCODE, 0 for none. */
typedef struct {
    uint8_t x, y, fire, fire2, key;
} A52Pad;

typedef struct {
    Cpu cpu;
    A52Cart cart;
    A52Antic video;
    A52Gtia gtia;
    Pokey pokey;
    const uint8_t *bios;
    uint8_t ram[0x4000];
    unsigned cycle, line, frames;
    uint8_t steal[A52_CYCLES]; /* this line's cycles ANTIC takes (a52_antic_dma) */
    uint8_t wsync, triggers, nmi_event, nmi_cycle, phantom_pm, late_vscroll;
    uint8_t mapped[2]; /* the banks the CPU's page map shows */
    uint8_t scanned_fire2;              /* the upper button at the last scan (the break interrupt) */
    uint8_t pot_count;                  /* POKEY's pot scan counter: up a line from POTGO, 228 when done */
    uint8_t scan, key_state, key_compare; /* POKEY's keyboard scan: counter, state (0-3), compare register */
    A52Pad pads[4];
    unsigned sample_phase, sample_sum, sample_clocks, sample_count;
    float samples[A52_AUDIO_MAX];
    Cpu6502RecompRun recomp;
} A52Machine;

/* ROM and BIOS buffers are borrowed for the lifetime of the machine. */
int a52_init(A52Machine *m, const uint8_t *rom, size_t size,
             const uint8_t *bios, size_t bios_size);
static inline int a52_bank_fetch_ready(const A52Machine *m) {
    unsigned cycle = m->cycle + (unsigned)m->cpu.bus_pending; /* never past a point of the line */
    return cycle < A52_CYCLES && !m->wsync && (cycle < 2 || cycle >= 8); /* ANTIC's cycles: the reads wait (cpu_read) */
}

/* The controllers, read from the next cycle on. */
void a52_input(A52Machine *m, const A52Pad pads[4]);
int a52_block_ready(A52Machine *m, uint16_t pc);
void a52_frame(A52Machine *m);
/* After the struct was copied: its pointers into itself and the clock. */
void a52_resume(A52Machine *m);
/* Between frames: 0, or -1 (load: with why in err, the machine as it was). */
int a52_state_save(const A52Machine *m, const char *path);
int a52_state_load(A52Machine *m, const char *path, char *err, size_t errlen);
int a52_diff_frame(A52Machine *m, A52Machine *reference);
#endif
