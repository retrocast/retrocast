#ifndef RETROCAST_MARS_INTERNAL_H
#define RETROCAST_MARS_INTERNAL_H

#include "mars.h"
#include "sh2.h"

enum {
    MARS_PWM_IRQ = 1, MARS_CMD_IRQ = 2, MARS_H_IRQ = 4, MARS_V_IRQ = 8, MARS_RESET_IRQ = 16,
    MARS_SH_TICKS = 7, MARS_MD_TICKS = 3
};

typedef struct {
    uint32_t tag;
    uint8_t data[16], valid;
} MarsCacheLine;

typedef struct {
    struct Mars *mars;
    sh2_cpu cpu;
    uint64_t next, serial_done;
    unsigned id, wait;
    unsigned frt_phase;
    uint8_t mask, pending, ccr;
    uint8_t dma_irq;
    uint16_t compare[2];
    uint8_t io[512];
    MarsCacheLine cache[64][4];
    uint8_t replacement[64];
} MarsSh;

typedef struct {
    uint16_t data[3], sample;
    uint8_t head, count;
} MarsPwmFifo;

struct Mars {
    Md md;
    MdExpansion expansion;
    MarsSh sh[2];
    uint8_t vectors[256], boot[2][2048], sdram[0x40000];
    uint16_t fb[2][0x10000], palette[256], scan[320];
    uint16_t comm[8], dreq[6], fifo[8];
    uint16_t control, bank, irq_vector[2], tv;
    uint16_t mode, shift, fill_len, fill_addr, fill_data;
    uint16_t pwm_control, pwm_cycle, pwm_latch[3];
    uint8_t fifo_head, fifo_count, h_period, h_vblank;
    uint16_t h_counter;
    uint8_t displayed, selected, hblank, vblank, scan_enabled, scan_priority;
    uint8_t pwm_periods, pwm_dreq;
    uint64_t clock, fill_until, pwm_next;
    MarsPwmFifo pwm[2];
    float pwm_in[2], pwm_out[2];
};

static inline uint16_t mars_merge(uint16_t old, uint16_t value, unsigned strobe)
{
    unsigned mask = (strobe & 2 ? 0xff00u : 0) | (strobe & 1 ? 0xffu : 0);
    return (uint16_t)((old & ~mask) | (value & mask));
}

void mars_sh_init(MarsSh *sh, Mars *mars, unsigned index);
void mars_sh_reset(MarsSh *sh, uint64_t now);
void mars_sh_step(MarsSh *sh);
uint16_t mars_sh_io_read(MarsSh *sh, unsigned reg, unsigned strobe);
void mars_sh_io_write(MarsSh *sh, unsigned reg, unsigned strobe, uint16_t value);
uint16_t mars_video_read(Mars *mars, unsigned reg);
void mars_video_write(Mars *mars, unsigned reg, unsigned strobe, uint16_t value);
void mars_frame_write(Mars *mars, unsigned word, int overwrite, unsigned strobe, uint16_t value);
uint16_t mars_pwm_read(Mars *mars, unsigned reg);
void mars_pwm_write(Mars *mars, unsigned reg, unsigned strobe, uint16_t value, int sh2);
void mars_pwm_tick(Mars *mars);
void mars_raster(void *context, int line, int hblank, uint64_t now);
uint32_t mars_pixel(void *context, unsigned x, unsigned width, uint32_t base, int backdrop);
void mars_mix(void *context, uint64_t now, float *left, float *right);
void mars_run(void *context, uint64_t now);

#endif
