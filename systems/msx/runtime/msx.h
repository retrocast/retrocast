/* The MSX1: a Z80 at 3.58 MHz (a wait state on every M1), the TMS9918A
 * (ports $98/$99, its interrupt on INT, IM 1); four primary slots of four
 * 16 KB pages, chosen by the PPI's port A (I/O $A8): slot 0 the BIOS (32 KB,
 * and C-BIOS's 16 KB logo ROM above it), slot 1 the cartridge, slot 2
 * empty, slot 3 64 KB of RAM; the PPI's port C ($AA) picks the keyboard row
 * read on port B ($A9); the AY-3-8910 on $A0-$A2, its port A the joysticks.
 * Cartridges: plain (up to 64 KB, placed by their header), Konami, Konami
 * SCC (with its sound), ASCII 8 KB, ASCII 16 KB, R-Type, Cross Blaim and
 * Game Master II. A frame runs a line at a time, 228 T-states each. Sources: the MSX Technical Data Book
 * and the MSX2 Technical Handbook (the slots, the PPI, the PSG's ports, the
 * keyboard matrix); openMSX (the mappers, its ROM-type guess, the SCC). */
#ifndef MSX_H
#define MSX_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ay8910.h"
#include "mapper.h"
#include "tms9918.h"
#include "z80_cpu.h"

#define MSX_LINE_TSTATES 228
#define MSX_LINES_NTSC 262
#define MSX_LINES_PAL 313
#define MSX_CLOCK_NTSC 3579545
#define MSX_CLOCK_PAL 3546893
#define MSX_SAMPLE_RATE 44100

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

typedef struct Msx {
    Z80 cpu;
    Tms9918 vdp;
    Ay8910 psg;
    Scc scc;
    const uint8_t *rom;
    size_t size;
    const uint8_t *bios;            /* borrowed */
    size_t bios_size;               /* 32 KB, or 48 KB with C-BIOS's logo ROM */
    uint8_t ram[0x10000];           /* slot 3 */
    uint8_t slots;                  /* the PPI's port A: page n's slot in bits 2n+1..2n */
    uint8_t ppi_c;                  /* port C: bits 0-3 the keyboard row */
    uint8_t mapper;                 /* MSX_* */
    uint8_t bank[4];                /* the 8 KB banks at $4000, $6000, $8000, $A000 (16 KB boards use entries 0 and 2) */
    uint8_t scc_on;                 /* Konami SCC: bank 2 set to $3F maps the SCC at $9800-$9FFF */
    uint32_t base;                  /* plain cartridges: the address their first byte is at */
    uint16_t pad[2];                /* PAD_* bits (core/input_log.h) */
    uint8_t typed[11];              /* keyboard matrix keys held beyond the pad's, a row each (1 = pressed) */
    int pal;
    unsigned line;                  /* the line being run, 0 the first active one */
    uint64_t line_start;            /* its first T-state */
    uint32_t frames;
    uint64_t samples_made;          /* samples since power-on: their T-states follow from the clock */
    float samples[1024];            /* this frame's */
    unsigned n_samples;
    int recomp_on;                  /* recompiled code for this ROM is linked (recomp_rt.h) */
    uint8_t *misses;                /* msx_miss_slots bytes, or NULL: 1 where the interpreter ran cartridge code */
    uint64_t cycles_native, cycles_interp;
    uint8_t sram[0x2000];           /* Game Master II's two 4 KB SRAM pages */
    uint8_t sram_write_page;        /* last SRAM page selected by any bank register */
} Msx;

/* A cartridge (up to 4 MB) and the BIOS (32 KB, or C-BIOS's 32 KB and its
 * 16 KB logo ROM in one file); both borrowed. Returns 0 on success. */
int msx_init(Msx *m, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal);
/* An MSX cartridge: a .rom, .mx1 or .mx2 name. */
int msx_is_cart(const char *path);
/* The cartridge's mapper, guessed from its code as openMSX does (MSX_*). */
unsigned msx_mapper(const uint8_t *rom, size_t size);
void msx_reset(Msx *m);
/* One frame. The pads are joystick ports 1 and 2; pad 1 also presses keys:
 * its directions the cursor keys, B Space, A M (Konami's second button), X
 * Return, Y Esc, Start F1, Select F5 (the keyboard's other keys: P5). */
void msx_frame(Msx *m, uint16_t pad0, uint16_t pad1);
unsigned msx_lines(const Msx *m);
/* The 8 KB ROM bank the cartridge gives under the code at pc, or -1 (the
 * BIOS, RAM, nothing, or the SCC): recompiled code is keyed by both. */
int msx_code_bank(const Msx *m, uint16_t pc);
uint32_t msx_rom_hash(const uint8_t *rom, size_t size);
/* A save state of the machine; the game must be the one it was saved with.
 * Load returns 0, or 1 with the reason in err. */
int msx_save(const Msx *m, const char *path);
int msx_load(Msx *m, const char *path, char *err, size_t errlen);
size_t msx_miss_slots(const Msx *m);  /* the cartridge's banks x 64 KB */
/* The misses as "MISS $PC bank B" lines, for msxrecomp --misses. */
void msx_misses_write(const Msx *m, FILE *f);
/* Writes them to path with what the file already lists; only when there is
 * more than that (a recompiled game's NAME.misses). 0, or -1. */
int msx_misses_save(Msx *m, const char *path);

#endif
