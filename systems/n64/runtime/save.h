/* The cartridge's save chip and player 1's Controller Pak. */
#ifndef N64_SAVE_H
#define N64_SAVE_H

#include "n64.h"

void save_detect(N64 *n);                         /* the chip, from the ROM's header; both memories blank */
void save_power(N64 *n);                          /* power-on or reset: what they hold stays */

/* SRAM and FlashRAM on the cartridge bus, 0x08000000 up: an address, then halves one after another */
bool save_on_bus(const N64 *n, uint32_t address);
void save_address(N64 *n, uint32_t address);
bool save_read(N64 *n, uint16_t *half);           /* false: nothing answers */
void save_write(N64 *n, uint16_t half);

/* EEPROM and the Controller Pak on the joybus: a command in, its answer out. False: no answer. */
bool eeprom_command(N64 *n, const uint8_t *tx, unsigned txn, uint8_t *rx, unsigned rxn);
bool pak_command(N64 *n, const uint8_t *tx, unsigned txn, uint8_t *rx, unsigned rxn);

#endif
