#ifndef SNES_MACHINE_H
#define SNES_MACHINE_H

#include <stddef.h>
#include "apu.h"
#include "cpu65816.h"
#include "dsp1.h"
#include "recompiled.h"
#include "cx4.h"
#include "sa1.h"
#include "sdd1.h"
#include "superfx.h"

enum { SNES_WIDTH = 512, SNES_HEIGHT = 478, SNES_SAMPLE_RATE = 32040,  /* as consoles measure, not the nominal 32000 */
       SNES_ROM_LIMIT = 6291456 + 512 };  /* over 4 MB: an S-DD1 cartridge (Star Ocean) */

typedef struct {
    uint8_t reg[64], vram[65536], oam[544];
    uint16_t color[256], scroll[8], affine[8], fixed;
    uint16_t vmain_addr, vram_latch, oam_addr, oam_reload;
    uint8_t color_addr, color_latch, oam_latch, scroll_latch, scroll_low, affine_latch;
    bool color_high, field, h_high, v_high, counter_latched;
    uint16_t latched_h, latched_v;
    unsigned width, height;
    bool range_over, time_over;
    uint16_t picture[SNES_HEIGHT][SNES_WIDTH];
} snes_ppu;

typedef enum {
    SNES_CART_OK, SNES_CART_UNSUPPORTED, SNES_CART_NEEDS_DSP1, SNES_CART_NEEDS_DSP1B
} snes_cart_result;

typedef struct snes_machine {
    const uint8_t *rom;
    size_t rom_size, sram_size;
    bool hirom, pal, battery;
    uint8_t sram[131072];
    uint8_t wram[131072];
    cpu65816_state cpu;
    snes_apu apu;
    snes_ppu ppu;
    snes_dsp1 dsp1;
    uint8_t dma[8][16], dma_enable, hdma_enable, hdma_live;
    uint8_t hdma_pending;       /* the setup or line HDMA that waits for the CPU, since hdma_raised */
    bool hdma_transfer[8], hdma_seen, dma_seen, dma_active, refresh_early;
    unsigned line, clock, frames, wram_port;
    unsigned dma_remaining, dma_index, dma_count;
    uint32_t clocks, hdma_raised;  /* master clocks since power-on; they wrap */
    uint64_t apu_phase;
    unsigned dsp1_phase;
    bool has_dsp1, has_sa1, has_superfx, has_cx4, has_sdd1;
    bool superfx_oscillator;    /* its own; the first Super FX runs on the console's clock */
    bool plain_rom;             /* no chip answers in the ROM's addresses, or runs beside the S-CPU */
    snes_sa1 sa1;               /* its BW-RAM is sram */
    snes_superfx superfx;       /* so is its RAM */
    snes_cx4 cx4;
    snes_sdd1 sdd1;
    uint32_t bus_address;       /* the S-CPU's last access, which the SA-1 waits for */
    uint8_t mdr, nmitimen, memsel, wrio, multiplicand, nmi_flag, irq_flag;
    uint16_t dividend, quotient, product, htimer, vtimer;
    uint16_t joy[2], joy_serial[2];
    bool joy_strobe;
    /* The automatic pad read: its step (33: done), its result */
    uint8_t joy_step;
    uint16_t joy_auto[2];
    snes_audio_sample audio_emit;
    void *audio_context;
} snes_machine;

/* The ROM remains owned by the caller. */
bool snes_power(snes_machine *s, const uint8_t *rom, size_t size);
/* Firmware is copied at power-on. Pass the original and revised DSP-1 dumps
 * in their respective slots, each with SNES_DSP1_FIRMWARE_SIZE bytes. */
snes_cart_result snes_power_cart(snes_machine *s, const uint8_t *rom, size_t size,
                                 const uint8_t *dsp1, const uint8_t *dsp1b);
void snes_frame(snes_machine *s);
void snes_frame_audio(snes_machine *s, snes_audio_sample emit, void *context);
int snes_state_save(snes_machine *s, const char *path);
int snes_state_load(snes_machine *s, const char *path, char *error, size_t length);
/* Locate the internal header, normalizing a copier header on success. */
const uint8_t *snes_cart_header(const uint8_t **rom, size_t *size, bool *hirom);
/* Effective map mode of a complete internal header. */
unsigned snes_cart_map_mode(const uint8_t *header);
bool snes_cart_sa1(const uint8_t *header);
bool snes_cart_superfx(const uint8_t *header);
bool snes_cart_cx4(const uint8_t *header);
bool snes_cart_sdd1(const uint8_t *header);
bool snes_recompiled_matches(const snes_machine *s, const snes_recompiled *code);
uint64_t snes_rom_hash(const snes_machine *s);
void snes_frame_recompiled(snes_machine *s, const snes_recompiled *code);
bool snes_diff_frame(snes_machine *reference, snes_machine *candidate,
                     const snes_recompiled *code, uint32_t *failure_pc, uint64_t *compiled,
                     uint64_t *interpreted);
bool snes_trace_opcode(const snes_machine *s, unsigned *address, unsigned *mode, uint8_t *opcode);
void snes_step(snes_machine *s);
void snes_update_irq(snes_machine *s);
size_t snes_mirror(size_t address, size_t size);
uint8_t snes_read(snes_machine *s, uint32_t address);
void snes_write(snes_machine *s, uint32_t address, uint8_t value);
uint8_t snes_ppu_read(snes_machine *s, unsigned reg);
void snes_ppu_write(snes_ppu *p, unsigned reg, uint8_t value);
void snes_render_line(snes_ppu *p, unsigned line);

#endif
