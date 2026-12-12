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
 * its cartridge slot (the map, the controllers, the M1 wait).
 * The MSX1 is a third mode (msx.c): the same Z80 (a wait state on every
 * M1), VDP (ports $98/$99, its interrupt on INT, IM 1); four primary slots
 * of four 16 KB pages, chosen by the PPI's port A (I/O $A8): slot 0 the
 * BIOS (32 KB, and C-BIOS's 16 KB logo ROM above it), slot 1 the cartridge,
 * slot 2 empty, slot 3 64 KB of RAM; the PPI's port C ($AA) picks the
 * keyboard row read on port B ($A9); the AY-3-8910 on $A0-$A2, its port A
 * the joysticks. Cartridges: plain (up to 64 KB, placed by their header),
 * Konami, Konami SCC (with its sound), ASCII 8 KB and ASCII 16 KB mappers.
 * Sources: the MSX Technical Data Book and the MSX2 Technical Handbook (the
 * slots, the PPI, the PSG's ports, the keyboard matrix); openMSX (the
 * mappers, its ROM-type guess, the SCC). */
#ifndef SG1000_H
#define SG1000_H

#include <stddef.h>
#include <stdint.h>

#include "ay8910.h"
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

enum { SG_MACHINE_SG1000, SG_MACHINE_COLECO, SG_MACHINE_MSX };

/* MSX cartridge mappers (sg_msx_mapper) */
enum { MSX_PLAIN, MSX_KONAMI, MSX_KONAMI_SCC, MSX_ASCII8, MSX_ASCII16 };

typedef struct {                    /* Konami's SCC: five wavetable channels, the fifth sharing the fourth's wave */
    int8_t wave[4][32];
    uint16_t period[5];             /* 12 bits: a step every period + 1 clocks */
    uint8_t vol[5], enable;
    int32_t count[5];
    uint8_t pos[5];
    uint64_t next;
    float acc;
    unsigned steps;
} Scc;

typedef struct {
    uint8_t ram[0x10000];           /* slot 3 */
    size_t bios_size;               /* 32 KB, or 48 KB with C-BIOS's logo ROM */
    uint8_t slots;                  /* the PPI's port A: page n's slot in bits 2n+1..2n */
    uint8_t ppi_c;                  /* port C: bits 0-3 the keyboard row */
    uint8_t mapper;                 /* MSX_* */
    uint8_t bank[4];                /* the 8 KB banks at $4000, $6000, $8000, $A000 (ASCII 16: two 16 KB ones in 0 and 2) */
    uint8_t scc_on;                 /* Konami SCC: bank 2 set to $3F maps the SCC at $9800-$9FFF */
    uint32_t base;                  /* plain cartridges: the address their first byte is at */
    Ay8910 psg;
    Scc scc;
} Msx;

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
    const uint8_t *bios;            /* ColecoVision: the 8 KB BIOS; MSX: its BIOS (borrowed) */
    uint8_t keypad;                 /* ColecoVision: the controllers' keypad half is read (port $80), else the joystick ($C0) */
    uint8_t nmi_line;               /* ColecoVision: the VDP's interrupt line as last seen (the NMI is on its rise) */
    uint16_t pad[2];                /* PAD_* bits (core/input_log.h) */
    uint8_t pause;                  /* the Pause button, held last frame */
    int pal;
    unsigned line;                  /* the line being run, 0 the first active one */
    uint64_t line_start;            /* its first T-state */
    uint32_t frames;
    uint64_t samples_made;          /* samples since power-on: their T-states follow from the clock */
    float samples[1024];            /* this frame's */
    unsigned n_samples;
    Msx msx;
} Sg;

/* The ROM is borrowed: keep it alive while the machine runs. Returns 0 on success. */
int sg_init(Sg *s, const uint8_t *rom, size_t size, int pal);
/* The ColecoVision with a cartridge (up to 32 KB) and its BIOS (8 KB, borrowed). */
int sg_init_coleco(Sg *s, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal);
/* A ColecoVision cartridge: its header ($AA55 or $55AA) or a .col name. */
int sg_is_coleco(const uint8_t *rom, size_t size, const char *path);
/* The MSX1 with a cartridge (up to 4 MB) and its BIOS (32 KB, or C-BIOS's
 * 32 KB and its 16 KB logo ROM in one file; borrowed). */
int sg_init_msx(Sg *s, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal);
/* An MSX cartridge: a .rom, .mx1 or .mx2 name. */
int sg_is_msx(const char *path);
/* The cartridge's mapper, guessed from its code as openMSX does (MSX_*). */
unsigned sg_msx_mapper(const uint8_t *rom, size_t size);
void sg_reset(Sg *s);
/* One frame (262 NTSC / 313 PAL lines) with the pads' PAD_* bits. SG-1000:
 * Start on either pad is the console's Pause button. ColecoVision: B and A
 * are the left and right buttons; Start, Select, X, Y, L and R are the
 * keypad's 1, 2, 3, 4, * and #. */
void sg_frame(Sg *s, uint16_t pad0, uint16_t pad1);
/* MSX: the pads are joystick ports 1 and 2; pad 1 also presses keys: its
 * directions the cursor keys, B Space, A M (Konami's second button), X
 * Return, Y Esc, Start F1, Select F5 (the keyboard's other keys: P5). */
unsigned sg_lines(const Sg *s);
unsigned sg_cart_ram(const uint8_t *rom, size_t size);  /* SG_RAM_* */

#endif
