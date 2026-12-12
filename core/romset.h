/* MAME ROM sets: chips found in ZIPs by size and CRC and wired into regions.
 * The tables come from tools/arcade/mame_table.py. */
#ifndef ROMSET_H
#define ROMSET_H

#include "zip.h"

typedef enum {
    ROM_LINEAR, ROM_BYTE16, ROM_SWAP16, ROM_BYTE64, ROM_WORD64, ROM_BYTE32, ROM_SWAP32,
    ROM_FILL,     /* crc is the byte value */
    ROM_COPY,     /* name is the source region tag, source its offset */
    ROM_UNDUMPED
} RomWiring;

typedef struct {
    const char *name;
    uint32_t crc, chip_size, source, offset, length;
    RomWiring wiring;
    uint8_t bios; /* 0 for every BIOS option, else the 1-based option */
} RomLoad;

typedef struct {
    const char *tag;
    uint32_t size;
    uint8_t erase;
    const RomLoad *loads;
    size_t count;
} RomRegion;

/* A DIP switch of a set (mame_table.py, from its driver's INPUT_PORTS): its port's tag,
 * mask and default bits, its key in the settings file, MAME's name, the choices as
 * "key=label|..." after "default=Board default", and each choice's bits. */
typedef struct {
    const char *port;
    uint8_t mask, def;
    const char *key, *label, *choices;
    uint8_t bits[24];
} RomDip;

typedef struct {
    const char *id, *parent, *machine, *inputs, *init, *rotation, *title;
    const RomRegion *regions;
    size_t count;
    const char *const *bios; /* option names, NULL when the set has none */
    uint8_t bios_count, bios_default; /* bios_default is 1-based */
    const RomDip *dips; /* its DIP switches, ending with a NULL port; NULL: none */
} RomGame;

typedef struct {
    const RomGame *game;
    uint8_t **regions;
} RomSet;

const RomGame *rom_find(const RomGame *games, size_t count, const char *id);
/* Archives are supplied in set-to-parent order; bios 0 picks the default.
 * On failure out is empty. */
int rom_load(const RomGame *game, unsigned bios, const Zip *archives, size_t archive_count,
             RomSet *out, char *error, size_t error_size);
/* Opens FOLDER/ID.zip and the ZIPs of its parents, then loads the set. */
int rom_open(const RomGame *games, size_t count, const RomGame *game, unsigned bios,
             const char *folder, RomSet *out, char *error, size_t error_size);
void rom_unload(RomSet *rom);
/* The switch of games' set named key, or NULL. */
const RomDip *rom_dip(const RomGame *game, const char *key);
/* Sets the switch in bank (its port's byte, active low as read) to a choice's key, or
 * "default"; the bank's other bits kept. 0: no such switch or choice. */
int rom_dip_set(const RomDip *dip, uint8_t *bank, const char *value);
const uint8_t *rom_region(const RomSet *rom, const char *tag, size_t *size);

#endif
