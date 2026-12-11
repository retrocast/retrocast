/* gb_tama5_tests: the TAMA5 board (cartridge type $FD) through its two
 * ports, as Game de Hakken!! Tamagotchi - Osutchi to Mesutchi drives it:
 * ROM banks, the MCU's 32 bytes of RAM, and the clock's minutes and hours
 * counted in emulated seconds. Exit 0, or an assert. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

#include "cart.h"

static GbCart cart;
static uint8_t rom[0x80000];

static void put(unsigned reg, unsigned nibble) {
    gb_cart_write(&cart, 0xA001, (uint8_t)reg);
    gb_cart_write(&cart, 0xA000, (uint8_t)nibble);
}

static uint8_t get(void) {  /* the result's two nibbles */
    gb_cart_write(&cart, 0xA001, 0x0C);
    uint8_t lo = gb_cart_read(&cart, 0xA000);
    gb_cart_write(&cart, 0xA001, 0x0D);
    uint8_t hi = gb_cart_read(&cart, 0xA000);
    assert((lo & 0xF0) == 0xF0 && (hi & 0xF0) == 0xF0);
    return (uint8_t)((hi & 15) << 4 | (lo & 15));
}

static void command(unsigned kind, unsigned at, unsigned byte) {  /* kind: bits 1-3 of register 6 */
    put(4, byte & 15), put(5, byte >> 4);
    put(6, kind << 1 | (at >> 4 & 1));
    put(7, at & 15);  /* register 7 runs it */
}

int main(void) {
    char err[80];
    rom[0x147] = 0xFD;
    rom[0x148] = 4;
    rom[0x13 * 0x4000] = 0x5A;
    assert(gb_cart_load(&cart, rom, sizeof rom, err, sizeof err) == 0 && cart.mbc == MBC_TAMA5 && cart.ram_size == 32);

    put(0, 3), put(1, 1);  /* bank $13 */
    assert(gb_cart_read(&cart, 0x4000) == 0x5A);
    gb_cart_write(&cart, 0xA001, 0x0A);
    assert(gb_cart_read(&cart, 0xA000) == 0xF1);  /* ready */
    assert(gb_cart_read(&cart, 0xA001) == 0xFF);

    command(0, 0x1B, 0xC3);  /* write RAM $1B */
    assert(cart.ram[0x1B] == 0xC3);
    command(1, 0x1B, 0);     /* read it back */
    assert(get() == 0xC3);

    command(2, 0x01, 0);     /* start the clock */
    command(2, 0x05, 0x23);  /* 23 o'clock */
    command(2, 0x04, 0x59);  /* :59 */
    for (int s = 0; s < 59; s++) for (int i = 0; i < 1048576; i++) gb_cart_tick(&cart);
    command(1 << 1, 0x06, 0);
    assert(get() == 0x59);
    for (int i = 0; i < 1048576; i++) gb_cart_tick(&cart);  /* the last second: midnight, the next day */
    command(2, 0x06, 0);
    assert(get() == 0x00);
    command(2, 0x07, 0);
    assert(get() == 0x00);
    assert(cart.tama5.page[0][6] == 1);  /* the weekday moved on */

    command(2, 0x00, 0);     /* stopped: no time passes */
    for (int i = 0; i < 2 * 1048576; i++) gb_cart_tick(&cart);
    assert(cart.tama5.page[0][0] == 0);
    gb_cart_rtc_advance(&cart, 90);
    assert(cart.tama5.page[0][0] == 0);
    command(2, 0x01, 0);
    gb_cart_rtc_advance(&cart, 3600 + 61);  /* while the program was closed */
    command(2, 0x06, 0);
    assert(get() == 0x01);
    command(2, 0x07, 0);
    assert(get() == 0x01);
    gb_cart_free(&cart);
    return 0;
}
