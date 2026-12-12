/* The MSX1 half of the machine (msx.c), called from sg1000.c's bus
 * functions. Not for other callers: sg1000.h is the interface. */
#ifndef SG_MSX_H
#define SG_MSX_H

#include "sg1000.h"

uint8_t msx_read(Sg *s, uint16_t a);
void msx_write(Sg *s, uint16_t a, uint8_t v);
uint8_t msx_in(Sg *s, uint16_t port);
void msx_out(Sg *s, uint16_t port, uint8_t v);
void msx_reset(Sg *s);
uint32_t msx_plain_base(const uint8_t *rom, size_t size);  /* where a plain cartridge's first byte sits */
void msx_audio(Sg *s, uint64_t t);  /* step the PSG and the SCC to T-state t */
float msx_take(Sg *s);               /* one sample of both */

#endif
