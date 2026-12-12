/* The Sega SG-1000 (and SG-1000 II, SC-3000): a Z80 at 3.58 MHz, 1 KB of
 * work RAM at $C000 (mirrored to $FFFF), the cartridge's ROM at $0000-$BFFF,
 * the TMS9918A (ports $BE/$BF) and the SN76489 (port $7F), two pads ($DC,
 * $DD) and the Pause button on the NMI. No BIOS: the Z80 starts the
 * cartridge at $0000. A frame is run a line at a time, 228 T-states each
 * (the VDP's 342 pixel clocks); the VDP's interrupt is checked before every
 * instruction. Sources: SMS Power (Development: SG-1000 and SC-3000 port
 * map, ROM and RAM layouts); Genesis Plus GX's cartridge table for the
 * cartridges with RAM of their own.
 * The ColecoVision is a mode of the same machine: the same Z80 (with a wait
 * state on every M1), VDP and PSG; its 8 KB BIOS at $0000, 1 KB of RAM at
 * $6000 (mirrored to $7FFF), the cartridge at $8000-$FFFF; the VDP's
 * interrupt drives the NMI. Ports by A7-A5: $80 and $C0 (written) pick the
 * controllers' keypad or joystick half, $A0 the VDP, $E0 the PSG (written)
 * and the controllers (read, A1 the pad). Sources: MAME's coleco.cpp and
 * its cartridge slot (the map, the controllers, the M1 wait). The MSX1 is
 * its own system: systems/msx. */
#ifndef SG1000_H
#define SG1000_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "sn76489.h"
#include "tms9918.h"
#include "z80_cpu.h"

#define SG_LINE_TSTATES 228
#define SG_LINES_NTSC 262
#define SG_LINES_PAL 313
#define SG_CLOCK_NTSC 3579545
#define SG_CLOCK_PAL 3546893
#define SG_SAMPLE_RATE 44100

/* RAM beyond the console's 1 KB, by the cartridge's CRC (sg_cart_ram) */
enum {
    SG_RAM_NONE,
    SG_RAM_2K,        /* the SG-1000 II's 2 KB at $C000 (Korean and Taiwanese cartridges made for it) */
    SG_RAM_8K,        /* the 8 KB RAM adapter (type B): 8 KB at $C000 */
    SG_RAM_8K_2000,   /* the 8 KB RAM adapter (type A): 8 KB at $2000-$3FFF, over the ROM */
    SG_RAM_8K_8000,   /* The Castle: 8 KB at $8000-$BFFF */
    SG_RAM_2K_8000,   /* Othello: 2 KB at $8000-$BFFF */
    SG_RAM_CV_E000,   /* ColecoVision, Lord of the Dungeon: 2 KB written at $E000-$E7FF, read at $E800-$EFFF */
};

enum { SG_MACHINE_SG1000, SG_MACHINE_COLECO };

typedef struct Sg {
    Z80 cpu;
    Tms9918 vdp;
    Sn76489 psg;
    const uint8_t *rom;
    size_t size;
    uint8_t ram[0x2000];
    uint8_t cart_ram[0x2000];
    uint16_t ram_mask;              /* $C000-$FFFF: 1, 2 or 8 KB, mirrored */
    uint8_t cart_kind;              /* SG_RAM_* */
    uint8_t machine;                /* SG_MACHINE_* */
    const uint8_t *bios;            /* ColecoVision: the 8 KB BIOS (borrowed) */
    uint8_t keypad;                 /* ColecoVision: the controllers' keypad half is read (port $80), else the joystick ($C0) */
    uint8_t nmi_line;               /* ColecoVision: the VDP's interrupt line as last seen (the NMI is on its rise) */
    uint16_t pad[2];                /* PAD_* bits (core/input_log.h) */
    uint8_t keypad_held;            /* ColecoVision: a keypad key held on controller 1 beyond the pad's six (its code, 0 = none) */
    uint8_t pause;                  /* the Pause button, held last frame */
    int pal;
    unsigned line;                  /* the line being run, 0 the first active one */
    uint64_t line_start;            /* its first T-state */
    uint32_t frames;
    uint64_t samples_made;          /* samples since power-on: their T-states follow from the clock */
    float samples[1024];            /* this frame's */
    unsigned n_samples;
    int recomp_on;                  /* recompiled code for this ROM is linked (recomp_rt.h) */
    uint8_t *misses;                /* 64 KB, or NULL: 1 where the interpreter ran an instruction sg_code_at allows */
    uint64_t cycles_native, cycles_interp;
} Sg;

/* The ROM is borrowed: keep it alive while the machine runs. Returns 0 on success. */
int sg_init(Sg *s, const uint8_t *rom, size_t size, int pal);
/* The ColecoVision with a cartridge (up to 32 KB) and its BIOS (8 KB, borrowed). */
int sg_init_coleco(Sg *s, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal);
/* A ColecoVision cartridge: its header ($AA55 or $55AA) or a .col name. */
int sg_is_coleco(const uint8_t *rom, size_t size, const char *path);
void sg_reset(Sg *s);
/* One frame (262 NTSC / 313 PAL lines) with the pads' PAD_* bits. SG-1000:
 * Start on either pad is the console's Pause button. ColecoVision: B and A
 * are the left and right buttons; Start, Select, X, Y, L and R are the
 * keypad's 1, 2, 3, 4, * and #. */
void sg_frame(Sg *s, uint16_t pad0, uint16_t pad1);
unsigned sg_lines(const Sg *s);
/* An address whose byte the cartridge's ROM always gives (no RAM, BIOS or
 * open bus): code there may be recompiled. */
int sg_code_at(const Sg *s, uint16_t a);
uint32_t sg_rom_hash(const uint8_t *rom, size_t size);
/* The misses as "MISS $PC" lines, for sgrecomp --misses. */
void sg_misses_write(const Sg *s, FILE *f);
/* Writes them to path with what the file already lists; only when there is
 * more than that (a recompiled game's NAME.misses). 0, or -1. */
int sg_misses_save(Sg *s, const char *path);
/* A save state of the machine; the game must be the one it was saved with.
 * Load returns 0, or 1 with the reason in err. */
int sg_save(const Sg *s, const char *path);
int sg_load(Sg *s, const char *path, char *err, size_t errlen);
unsigned sg_cart_ram(const uint8_t *rom, size_t size);  /* SG_RAM_* */

#endif
