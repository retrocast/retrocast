#ifndef SNES_SUPERFX_H
#define SNES_SUPERFX_H

#include <stdbool.h>
#include <stdint.h>

enum { SNES_SUPERFX_CLOCK = 21440000 };

typedef struct {
    uint16_t offset;                /* the eight pixels' place on the screen */
    uint8_t pending, data[8];       /* which are plotted, and their colours */
} snes_superfx_pixels;

typedef struct {
    uint16_t r[16];
    uint16_t cache_base, ram_address, buffer_address;
    uint16_t written;               /* registers written by this instruction, a bit each */
    uint16_t other_flags;           /* the flags register's bits without a meaning here */
    uint8_t zero, carry, sign, overflow, go, rom_busy, alt1, alt2, with, irq_flag;
    uint8_t source, target, pipeline;
    uint8_t program_bank, rom_bank, ram_bank, screen_base, screen_mode, color, plot_mode, config, fast;
    uint8_t rom_wait, rom_data;     /* the ROM buffer: clocks until R14's byte is there */
    uint8_t ram_wait, ram_data;     /* the RAM buffer: clocks until the byte is written */
    uint8_t cache[512];
    uint32_t cache_valid;           /* a bit for each 16 bytes */
    snes_superfx_pixels pixels[2];
    bool irq, stopping, blocked;
    unsigned spent, stall, paid;    /* clocks of this instruction, where it blocked, and those already counted */
    unsigned phase;
    int credit;                     /* clocks the chip is behind the S-CPU */
} snes_superfx;

struct snes_machine;
void snes_superfx_power(struct snes_machine *s);
void snes_superfx_run(struct snes_machine *s, unsigned clocks);
uint8_t snes_superfx_cpu_read(struct snes_machine *s, unsigned bank, unsigned address);
void snes_superfx_cpu_write(struct snes_machine *s, unsigned bank, unsigned address, uint8_t data);

#endif
