/* The Nintendo 64 machine (systems/n64/docs/roadmap.md P3): RDRAM, the
 * RCP's interfaces (MI, PI, SI, VI, AI, RI, SP), the RSP (rsp.h), the RDP (rdp.h), the PIF's
 * RAM and joybus, the cartridge, and the boot through the game's own IPL3.
 * The CPU is cpu/vr4300. Timing is in CPU cycles (93.75 MHz) on one
 * timeline: each interface's next event is a cycle number. */
#ifndef N64_H
#define N64_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hle.h"
#include "rdp.h"
#include "rsp.h"
#include "rsp_code.h"
#include "scaled.h"
#include "vr4300_code.h"

enum { N64_RDRAM = 8 << 20, N64_CLOCK = 93750000 };

/* MI interrupt bits (MI_INTR) */
enum { MI_SP = 1, MI_SI = 2, MI_AI = 4, MI_VI = 8, MI_PI = 16, MI_DP = 32 };

/* The VI's registers */
enum { VI_CONTROL, VI_ORIGIN, VI_WIDTH, VI_V_INTR, VI_V_CURRENT, VI_BURST, VI_V_SYNC, VI_H_SYNC,
       VI_LEAP, VI_H_START, VI_V_START, VI_V_BURST, VI_X_SCALE, VI_Y_SCALE };

/* CIC types: the boot chip, told by a hash of the boot code (IPL3) */
enum { CIC_6101, CIC_6102, CIC_6103, CIC_6105, CIC_6106, CIC_7102, CIC_UNKNOWN };

/* One SP DMA: rows of length + 8 bytes, count + 1 of them, skip apart in RDRAM */
typedef struct sp_dma {
    uint32_t mem, dram, length, count, skip;  /* mem's bit 12: IMEM */
    int direction;                            /* SP_IDLE, SP_LOAD (from RDRAM) or SP_SAVE */
} sp_dma;
enum { SP_IDLE, SP_LOAD, SP_SAVE };

/* The save chip in the cartridge */
enum { SAVE_NONE, SAVE_EEPROM, SAVE_SRAM, SAVE_FLASH };
enum { N64_SAVE = 128 << 10, N64_PAK = 32 << 10, N64_SOUND_RATE = 48000, N64_SOUND_TAPS = 24 };

/* FlashRAM's state (save.c); at: where the bus is, SRAM's too */
typedef struct n64_flash {
    uint8_t page[128];              /* the page buffer */
    uint32_t at;
    uint16_t count, high, last;     /* halves read since the address; a command's first half; the last half read */
    uint8_t mode, busy, erase, sector;
    bool has_high, stale, status_asked;
    uint64_t busy_until;
} n64_flash;

typedef struct N64 {
    vr4300 cpu;
    rsp rsp;
    rdp rdp;
    uint32_t dps[4];
    uint8_t sp_mem[0x2000];         /* DMEM, then IMEM */
    uint8_t pif_ram[64];
    bool pif_joybus;                /* the joybus runs before the next read */

    uint32_t mi_mode, mi_intr, mi_mask;
    uint32_t sp_status, sp_semaphore;
    sp_dma sp_now, sp_queued;       /* the DMA running, and the one the registers set up next */
    /* PI: addresses, lengths, the domains' timing, status, the bus latch */
    uint32_t pi_dram, pi_cart, pi_rd_len, pi_wr_len, pi_status, pi_latch;
    uint32_t pi_bsd[8];
    /* SI */
    uint32_t si_dram, si_status;
    bool si_to_rdram;
    /* VI: the 14 registers; the line and field being scanned */
    uint32_t vi[14];
    uint32_t vi_line, vi_field, vi_idle;
    uint64_t vi_fraction;
    /* AI: the two queued buffers */
    uint32_t ai_addr[2], ai_len[2], ai_count, ai_control, ai_dacrate, ai_bitrate;
    uint64_t ai_started;            /* when the playing buffer began */
    uint32_t ri[8];
    uint32_t rdram_regs[10];

    bool rsp_running;               /* the registers are being read or written by the RSP, at its own time */

    /* the timeline: the cycle of each pending event, UINT64_MAX if none */
    uint64_t pi_done, si_done, vi_next, ai_next, sp_done, dp_done;  /* sp_done: this row of the SP's DMA; dp_done: SYNC_FULL */
    uint64_t pi_write_done;          /* a CPU write to the cartridge in flight */

    uint16_t pad[4];                /* buttons held (N64 order, as the joybus sends them) */
    int8_t stick[4][2];
    uint32_t frames;                /* fields scanned out */
    bool frame_done;
    n64_flash flash;
    uint64_t eeprom_busy;           /* until when it writes */
    uint64_t sound_at;              /* samples made since power-on */

    /* -- from here on: kept over a reset (n64_reset); before: in a save state (state.c) -- */

    uint8_t *rom;                   /* big endian (.v64 and .n64 converted on load) */
    uint32_t rom_size, rom_hash;    /* the hash: its CRC-32, which a save state names */
    int cic;
    bool pal;
    uint8_t *rdram;                 /* N64_RDRAM bytes, big endian */
    uint8_t *hidden;                /* RDRAM's ninth bits, two per 16: only the RDP and the VI see them.
                                     * shortcut: a CPU or DMA write leaves them as they were (it copies its
                                     * bit 0 there), when a game's picture depends on it */

    /* the save chip and player 1's Controller Pak (save.c); written: since the owner last cleared it */
    int save_type;
    uint32_t save_size;
    bool flash_words, save_written, pak_written;
    uint8_t save[N64_SAVE], pak[N64_PAK];

    rsp_code rsp_code;              /* recompiled microcode; what it records goes to cpu.code->record */

    /* ISViewer (a development cartridge's text port): what the game printed */
    uint8_t isv[0x10000];
    char *text;
    size_t text_length, text_cap;

    /* the picture of the last field: width x height, 0x00RRGGBB */
    uint32_t *picture;
    unsigned width, height;
    n64_scaled scaled;              /* and the same at a higher resolution, if n64_scale asked for it */
    struct hle *hle;                /* or a graphics card draws the game's triangles, if hle_open asked for it (hle.h) */
    uint64_t hle_due;               /* the end of the task it has drawn, whose RSP only waits; 0: none */
    /* sound: 16-bit stereo samples at N64_SOUND_RATE, appended field by field; the owner takes them */
    int16_t *sound;
    size_t sound_length, sound_cap;
    int16_t ai_past[2][2 * N64_SOUND_TAPS];  /* the last samples played, left and right, each twice: a ring; and where the last is */
    uint32_t ai_at, ai_taken;       /* taken: of the playing buffer's, so many are in it */
} N64;

/* The program's recompiled code, or NULL (recomp_none.c) */
extern const vr4300_program *const n64_recomp_program;
extern const rsp_program *const n64_recomp_rsp;
/* The game a recompiled program is of (n64recomp's ROM); all 0 if none */
typedef struct n64_rom_image {
    const uint8_t *data;            /* the ROM file, or NULL (EMBED_ROM=OFF) */
    uint32_t size, hash;            /* hash: as N64.rom_hash */
    const char *name;               /* the ROM's file name */
} n64_rom_image;
extern const n64_rom_image n64_recomp_rom;

/* Load a ROM (copied; .z64, .v64 or .n64) and power on. */
int n64_load(N64 *n, const uint8_t *rom, size_t size, char *err, size_t errlen);
void n64_free(N64 *n);
/* Power off and on: the saves, the recompiled code and what the owner keeps in it stay. */
void n64_reset(N64 *n);
/* Save states (state.c): 0, or -1, for a load with why in err and the game as it was. */
int n64_state_save(const N64 *n, const char *path);
int n64_state_load(N64 *n, const char *path, char *err, size_t errlen);
/* Recompiled code on or off (at power-on: on, if the program has any); record:
 * what the interpreter runs goes to n->cpu.code->record. False: out of memory. */
bool n64_use_code(N64 *n, bool on, bool record);
/* Run until the VI has scanned out a field, or for a frame's time with none coming. */
void n64_run_frame(N64 *n);
/* The boot chip of a ROM's boot code (bytes 0x40-0xFFF). */
int n64_cic(const uint8_t *rom);
bool n64_pal_region(uint8_t letter);
/* Change a ROM to big-endian order in place; false if the first word is not a known order. */
bool n64_byteswap(uint8_t *rom, size_t size);
uint64_t n64_pi_time(const N64 *n, uint32_t cart, uint32_t bytes);  /* a DMA's, in CPU cycles */
unsigned n64_ai_rate(const N64 *n);

#endif
