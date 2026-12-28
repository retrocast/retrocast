#ifndef SNES_SDD1_H
#define SNES_SDD1_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t allowed, enabled;       /* $4800, $4801: the DMA channels that decompress */
    uint8_t bank[4];                /* $4804-$4807: the ROM's megabytes at $C0, $D0, $E0 and $F0 */
    uint32_t dma_address[8];        /* the DMA registers, as the S-CPU wrote them */
    uint16_t dma_size[8];
    bool started;                   /* a decompression is under way: */
    uint32_t offset;                /* the input, */
    uint8_t bit;
    uint8_t zeros[8], one[8];       /* each Golomb code's run: its zeros, and a one after them, */
    uint8_t status[32], likely[32]; /* the contexts, */
    uint8_t planes, context_kind, count, plane;
    uint16_t previous[8];           /* and each bit plane's last bits */
    uint8_t second;                 /* the plane pair's second byte */
    bool second_ready;
} snes_sdd1;

struct snes_machine;
void snes_sdd1_power(struct snes_machine *s);
void snes_sdd1_dma_write(struct snes_machine *s, unsigned address, uint8_t data);
uint8_t snes_sdd1_cpu_read(struct snes_machine *s, unsigned bank, unsigned address);
void snes_sdd1_cpu_write(struct snes_machine *s, unsigned bank, unsigned address, uint8_t data);

#endif
