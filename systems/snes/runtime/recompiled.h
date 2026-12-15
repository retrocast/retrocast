#ifndef SNES_RECOMPILED_H
#define SNES_RECOMPILED_H

#include "cpu65816.h"

#include <stddef.h>

typedef bool (*snes_block)(cpu65816_state *cpu, cpu65816_bus bus, void *context,
                           bool (*proceed)(void *));

typedef struct {
    size_t rom_size;
    uint64_t rom_hash;
    bool hirom;
    snes_block run;
    const uint8_t *rom;
} snes_recompiled;

static inline unsigned snes_cpu_mode(const cpu65816_state *cpu)
{
    return cpu->e ? 4u : (unsigned)(cpu->p & (CPU65816_M | CPU65816_X)) >> 4;
}

extern const snes_recompiled snes_rom_code;

#endif
