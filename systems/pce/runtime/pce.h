/* The PC Engine / TurboGrafx-16 with a HuCard, or a System Card and a CD: the HuC6280 and its on-chip
 * timer, interrupt controller and I/O port, 8 KB of RAM, the VDC and VCE
 * (video.h). Times are master clocks (21.477 MHz): a CPU cycle is 3 of them
 * at high speed, 12 at low speed; a line 1,365. */
#ifndef PCE_H
#define PCE_H

#include <stddef.h>
#include <stdint.h>

#include "cd.h"
#include "huc6280_cpu.h"
#include "psg.h"
#include "video.h"

enum { PCE_AUDIO_MAX = 4096 };  /* stereo frames held between pce_take_audio calls */

/* Pad bits as pce_frame takes them (1 = pressed). */
enum {
    PCE_PAD_I = 0x01, PCE_PAD_II = 0x02, PCE_PAD_SELECT = 0x04, PCE_PAD_RUN = 0x08,
    PCE_PAD_UP = 0x10, PCE_PAD_RIGHT = 0x20, PCE_PAD_DOWN = 0x40, PCE_PAD_LEFT = 0x80,
    PCE_PAD_III = 0x100, PCE_PAD_IV = 0x200, PCE_PAD_V = 0x400, PCE_PAD_VI = 0x800,  /* with `six` */
};

typedef struct Pce {
    Huc6280 cpu;
    PceVideo video;
    Psg psg;
    unsigned psg_rest;        /* master clocks not yet run by the PSG (under 6) */
    int16_t audio[2 * PCE_AUDIO_MAX];
    unsigned audio_count;     /* stereo frames waiting in audio */
    uint8_t ram[0x2000];
    /* The CD-ROM interface unit MAME's PC Engine always has (so the I/O
     * port's bit 7 reads 0): 64 KB of RAM at banks $80-$87 and the 2 KB
     * backup RAM at $F7, locked by reading $1803, unlocked by writing $1807
     * with bit 7 set; locked, it reads $FF. It starts formatted (an empty
     * directory, as MAME's). */
    uint8_t cd_ram[0x10000];
    uint8_t bram[0x800];
    uint8_t bram_locked, bram_status;
    uint8_t *rom;             /* owned; banks of 8 KB */
    size_t rom_size;
    uint32_t crc;             /* of rom */
    int sf2;                  /* Street Fighter II's mapper: $1FF0-$1FF3 picks the upper 512 KB */
    int populous;             /* Populous: 32 KB of RAM on the card at banks $40-$43 */
    uint8_t cart_ram[0x8000];
    int japan;                /* the I/O port's region bit: 1 = PC Engine; 0 (default) = TurboGrafx-16,
                               * which US games require and the Japanese ones tried run on */

    uint8_t timer_reload, timer_count, timer_on;
    uint32_t timer_clock;     /* master clocks into the current count */
    uint8_t timer_irq;
    uint8_t irq_mask;         /* $1402: HUC_* disabled */
    uint8_t io_buffer;        /* the last value on the internal bus ($0800-$17FF) */
    uint8_t pad_sel, pad_clr;
    /* The port has a multitap, as most games with two players or more need:
     * a scan starts at pad 1 (CLR raised with SEL high), and SEL rising goes
     * on to the next. Until a game raises CLR it reads pad 1 only, as without
     * a multitap (Youkai Douchuuki never does). pads[0] is pce_frame's. */
    uint16_t pads[5];         /* PCE_PAD_* held */
    uint8_t tap;              /* the pad read now; 5: past the last; 6: pad 1, CLR not raised yet */
    uint8_t six;              /* Avenue Pad 6: every other scan reads no direction (0) and III-VI */
    uint8_t six_scan;

    uint64_t clock;           /* master clocks run since power-on */
    int32_t budget;           /* what cpu.wait counts down from (pce.c) */
    uint64_t line_end;        /* when the current line ends */
    int line;                 /* 0-262; 0 = the start of vsync */
    int point;                /* the next point of the line to reach (video.h) */
    int frame_done;

    /* recompiled code (recomp_rt.h) */
    int recomp_on;
    uint64_t cycles_native, cycles_interp;
    uint8_t *misses;          /* by pce_code_index: ROM instructions interpreted; NULL = not kept */
    struct {
        PceVideo video;
        uint8_t ram[3][0x2000];
        uint8_t vpc[7];
        uint8_t enabled, latched;
    } sgx;
    PceCd cd;                 /* last: a HuCard's state ends before it */
} Pce;

/* Takes a copy of the HuCard image (.pce, with or without the 512-byte
 * header; a dump with its bits reversed, as US HuCards wire them, is put right). 0, or
 * -1 when it is not one. */
int pce_load_card(Pce *m, const uint8_t *data, size_t size, const char *name);
int pce_load(Pce *m, const uint8_t *data, size_t size);
/* The System Card in the slot and a disc in the drive, which the machine then
 * owns (closed also when this fails). -1: that is no card. */
int pce_load_cd(Pce *m, const uint8_t *card, size_t size, Disc *disc);
void pce_reset(Pce *m);
void pce_frame(Pce *m, uint16_t pad);  /* runs until the frame's last line is drawn */
void pce_free(Pce *m);
void pce_map(Pce *m);  /* sets the pointers into the machine: after a load, also of a state */
/* state.c: the machine in a file, for this game and build; 0, or -1 (load: why in
 * err, the machine unchanged). Between frames only. */
int pce_state_save(const Pce *m, const char *path);
int pce_state_load(Pce *m, const char *path, char *err, size_t errlen);
/* ROM code is known by its 8 KB page in the file and its address. */
/* Writes m->misses to path as pcerecomp reads them, with what the file
 * already lists; only when there is more than that. 0, or -1. */
int pce_misses_save(Pce *m, const char *path);
static inline size_t pce_code_index(unsigned page, uint16_t pc) { return (size_t)page << 16 | pc; }
/* The ROM page mapped at address a, or ~0u when that is not ROM. */
static inline unsigned pce_page_at(const Pce *m, uint16_t a) {
    unsigned b = m->cpu.mpr[a >> 13];
    return b >= 0x80 || m->cpu.write_map[b] ? ~0u : (unsigned)((m->cpu.read_map[b] - m->rom) >> 13);
}

/* Moves up to max stereo frames of sound (PSG_RATE, psg.h) to out; returns how many. */
unsigned pce_take_audio(Pce *m, int16_t *out, unsigned max);

#endif
