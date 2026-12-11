#ifndef ATARI2600_H
#define ATARI2600_H

#include "bus.h"
#include "tia.h"
#include "input_log.h"
#include "recomp.h"

enum { A26_SWITCH_COLOR = 0x08, A26_SWITCH_LEFT = 0x40, A26_SWITCH_RIGHT = 0x80,
       A26_SWITCH_MASK = A26_SWITCH_COLOR | A26_SWITCH_LEFT | A26_SWITCH_RIGHT };

/* Atari 2600 recording flags for the absolute position of all three switches. */
enum { A26_INPUT_SWITCHES = 0x02, A26_INPUT_COLOR = 0x04, A26_INPUT_LEFT = 0x08, A26_INPUT_RIGHT = 0x10 };

typedef struct Atari2600 {
    A26Bus bus;
    A26Tia tia;
    uint32_t rom_hash;
    uint32_t audio_phase[2];
    uint16_t audio_lfsr[2];
    unsigned sample_phase;
    int pal;
    unsigned paddle_ports; /* bit 0: left port, bit 1: right port */
    uint8_t difficulty;    /* SWCHB bits 6 (left) and 7 (right) set: the switch starts in A */
    const Cpu6502Program *program;
    struct Atari2600 *reference;
    Cpu6502Trace *trace;
    uint64_t compiled_cycles, total_cycles;
    int diff_failed;
    uint64_t frame_end; /* CPU cycles: a frame without a vertical sync ends here */
} Atari2600;

/* pal: -1 probes scanlines, 0 forces NTSC, 1 forces PAL. */
int a26_init(Atari2600 *atari, const uint8_t *rom, size_t size, A26CartType type, int pal);
/* Restart the cartridge with the current controller and switch settings. */
int a26_reset(Atari2600 *atari);
/* -2 is invalid, -1 is auto, other values are the paddle port mask. */
int a26_controller_mode(const char *value);
void a26_frame(Atari2600 *atari, const InputFrame *input);
int a26_save(Atari2600 *atari, const char *path);
int a26_load(Atari2600 *atari, const char *path);

#endif
