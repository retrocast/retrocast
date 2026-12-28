#ifndef SNES_CX4_H
#define SNES_CX4_H

#include <stdbool.h>
#include <stdint.h>

enum { SNES_CX4_CLOCK = 20000000 };

typedef struct {
    uint16_t program[2][256];       /* the program cache: two pages */
    uint8_t ram[3072];
    uint32_t stack[8], gpr[16];     /* these and the registers below have 24 bits */
    uint32_t a, mdr, rom, ram_data, mar, dpr;
    uint64_t product;
    uint16_t bank, page_register;   /* the program's page, and the one a far jump takes */
    uint8_t pc, negative, zero, carry, overflow, irq_flag;

    bool locked, halted, irq;
    uint8_t irq_off, one_rom, vector[32], rom_wait, ram_wait;
    bool suspended;
    uint8_t suspend_clocks;         /* 0: until it is told to go on */

    bool preload, preloading;       /* the S-CPU asked for a page */
    uint8_t page, page_locked[2], start_pc;
    uint16_t start_bank;
    uint32_t page_address[2], program_base;
    bool filling, waiting;          /* a page is on its way, and an instruction waits for it */
    uint16_t filled, opcode;

    bool dma;
    uint32_t dma_from, dma_to;
    uint16_t dma_length, dma_done;

    bool bus, bus_read, bus_write;
    uint8_t bus_clocks;
    uint32_t bus_address;

    unsigned phase;
    int credit;                     /* clocks the chip is behind the S-CPU */
} snes_cx4;

struct snes_machine;
void snes_cx4_power(struct snes_machine *s);
void snes_cx4_run(struct snes_machine *s, unsigned clocks);
uint8_t snes_cx4_cpu_read(struct snes_machine *s, unsigned bank, unsigned address);
void snes_cx4_cpu_write(struct snes_machine *s, unsigned bank, unsigned address, uint8_t data);

#endif
