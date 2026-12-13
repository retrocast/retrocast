/* MBC6 registers, flash commands and save-state round trip. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "gb.h"

static Gb gb;
static uint8_t rom[0x10000];

static void unlock(GbCart *c, uint8_t command) {
    gb_cart_write(c, 0x2000, 2);
    gb_cart_write(c, 0x3000, 1);
    gb_cart_write(c, 0x5555, 0xAA);
    gb_cart_write(c, 0x6AAA, 0x55);
    gb_cart_write(c, 0x5555, command);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    for (unsigned bank = 0; bank < 8; bank++) memset(rom + bank * 0x2000, bank, 0x2000);
    rom[0x147] = 0x20;
    rom[0x148] = 1;
    char err[128];
    assert(!gb_load(&gb, rom, sizeof rom, err, sizeof err));
    GbCart *c = &gb.cart;
    assert(c->mbc == MBC_6 && c->ram_size == 0x8000 && c->battery);
    assert(gb_cart_read(c, 0x3FFF) == 1 && gb_cart_read(c, 0x4000) == 0);
    gb_cart_write(c, 0x27FF, 3);
    gb_cart_write(c, 0x37FF, 5);
    assert(gb_cart_read(c, 0x5FFF) == 3 && gb_cart_read(c, 0x6000) == 5);
    gb_cart_write(c, 0x2000, 0x83);
    assert(gb_cart_read(c, 0x4000) == 0xFF);

    gb_cart_write(c, 0x03FF, 0x0A);
    gb_cart_write(c, 0x07FF, 7);
    gb_cart_write(c, 0x0BFF, 6);
    gb_cart_write(c, 0xA000, 0xAB);
    gb_cart_write(c, 0xB000, 0xCD);
    gb_cart_write(c, 0x0800, 7);
    assert(gb_cart_read(c, 0xB000) == 0xAB);
    gb_cart_write(c, 0, 0);
    assert(gb_cart_read(c, 0xA000) == 0xFF);

    gb_cart_write(c, 0x2800, 8);
    gb_cart_write(c, 0x3800, 8);
    unlock(c, 0x90);
    assert(gb_cart_read(c, 0x4000) == 0xFF);
    gb_cart_write(c, 0x0C00, 1);
    unlock(c, 0x90);
    assert(gb_cart_read(c, 0x4000) == 0xC2 && gb_cart_read(c, 0x6001) == 0x81);
    gb_cart_write(c, 0x4000, 0xF0);
    unlock(c, 0xA0);
    gb_cart_write(c, 0x2000, 16);
    for (unsigned i = 0; i < 128; i++) gb_cart_write(c, (uint16_t)(0x4000 + i), (uint8_t)(0xF0 ^ i));
    assert(gb_cart_read(c, 0x4000) == 0xFF);
    assert(!gb_state_save(&gb, argv[1]));
    gb_cart_write(c, 0x407F, 0);
    assert(gb_cart_read(c, 0x4000) == 0x80);
    gb_cart_write(c, 0x4000, 0xF0);
    assert(gb_cart_read(c, 0x4000) == 0xF0 && gb_cart_read(c, 0x407F) == 0x8F);
    assert(!gb_state_load(&gb, argv[1], err, sizeof err));
    assert(gb_cart_read(c, 0x4000) == 0xFF);
    gb_cart_write(c, 0x407F, 0);
    gb_cart_write(c, 0x4000, 0xF0);
    assert(gb_cart_read(c, 0x4000) == 0xF0);
    unlock(c, 0x80);
    unlock(c, 0x30);
    assert(gb_cart_read(c, 0x4000) == 0x90);
    gb_cart_write(c, 0x4000, 0xF0);
    unlock(c, 0x80);
    gb_cart_write(c, 0x5555, 0xAA);
    gb_cart_write(c, 0x6AAA, 0x55);
    gb_cart_write(c, 0x2000, 16);
    gb_cart_write(c, 0x4000, 0x30);
    gb_cart_write(c, 0x4000, 0xF0);
    assert(gb_cart_read(c, 0x4000) == 0xFF);

    gb_cart_write(c, 0x1000, 1);
    unlock(c, 0x60);
    unlock(c, 0x20);
    assert(gb_cart_read(c, 0x4000) == 0x82);
    gb_cart_write(c, 0x4000, 0xF0);
    unlock(c, 0x60);
    unlock(c, 0xE0);
    for (unsigned i = 0; i < 128; i++) gb_cart_write(c, (uint16_t)(0x4000 + i), 0x5A);
    gb_cart_write(c, 0x407F, 0);
    gb_cart_write(c, 0x4000, 0xF0);
    unlock(c, 0x77);
    unlock(c, 0x77);
    assert(gb_cart_read(c, 0x4000) == 0x5A && gb_cart_read(c, 0x4080) == 0xFF);

    gb_free(&gb);
    puts("MBC6 tests passed");
    return 0;
}
