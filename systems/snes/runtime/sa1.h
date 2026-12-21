#ifndef SNES_SA1_H
#define SNES_SA1_H

#include "cpu65816.h"

typedef struct {
    cpu65816_state cpu;
    /* $2200-$225f as written. A write reaches only the registers of its side.
     * DMA and variable-length reads advance their own addresses here. */
    uint8_t reg[0x60];
    uint8_t iram[2048];
    uint64_t result;                /* 40 bits */
    uint16_t hcounter, vcounter;    /* master clocks, lines */
    uint16_t hlatch, vlatch;
    uint8_t cpu_flags, sa1_flags;   /* $2300 and $2301 requests, in their register bits */
    uint8_t bit, convert_line, mdr, opcode;
    bool overflow, dma, convert_dma;
    int credit;                     /* master clocks the SA-1 is behind the S-CPU */
} snes_sa1;

struct snes_machine;
void snes_sa1_power(struct snes_machine *s);
void snes_sa1_run(struct snes_machine *s, unsigned clocks);
bool snes_sa1_cpu_irq(const snes_sa1 *a);
/* The S-CPU's side: the cartridge's part of its map. */
bool snes_sa1_maps(unsigned bank, unsigned address);
uint8_t snes_sa1_cpu_read(struct snes_machine *s, unsigned bank, unsigned address);
void snes_sa1_cpu_write(struct snes_machine *s, unsigned bank, unsigned address, uint8_t data);

#endif
