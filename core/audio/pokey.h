#ifndef RETROCAST_POKEY_H
#define RETROCAST_POKEY_H

#include <stdint.h>

typedef struct {
    uint8_t frequency[4], control[4], counter[4], borrow[4], output[4];
    uint8_t filter[2];
    uint8_t audctl, skctl, irq_enable, irq_pending;
    uint8_t serial_buffer, serial_shift, serial_bits, serial_queued;
    uint8_t serial_phase, serial_delay, tone_delay, stimer_delay;
    unsigned clock28, clock114;
    unsigned poly4, poly5, poly9, poly17;
    unsigned init_cycles; /* cycles since SKCTL entered init mode, up to 16 */
    /* Inverted, so that nothing connected (zero) reads as 255: POT0-7, KBCODE
     * and SKSTAT. allpot: the POTs are connected and their scan always done. */
    uint8_t pot[8], key, skstat, allpot;
} Pokey;

void pokey_tick(Pokey *chip);
/* For a lazy clock: how many of the next cycles change nothing but the
 * polynomials and dividers (no output, no interrupt), and running that many. */
unsigned pokey_quiet(const Pokey *chip);
void pokey_skip(Pokey *chip, unsigned cycles);
uint8_t pokey_read(const Pokey *chip, unsigned reg);
void pokey_write(Pokey *chip, unsigned reg, uint8_t value);
unsigned pokey_level(const Pokey *chip);
enum { POKEY_IRQ_KEY = 0x40, POKEY_IRQ_BREAK = 0x80 };
void pokey_raise(Pokey *chip, uint8_t irq);
int pokey_irq(const Pokey *chip);
#endif
