/* MSX1 self-checks on cartridges made here (CI has no games): the slots,
 * cartridge placement, mapper guess and banks, the SCC's registers, the
 * keyboard, the PPI, the PSG's joystick port and the AY's envelope. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "input_log.h"
#include "msx.h"

static uint8_t rom[0x4000];
static Msx m;

static uint8_t msx_bios[0x8000];
static uint8_t big[0x20000];

static void psg_set(unsigned r, uint8_t v) { z80_out(&m.cpu, 0xA0, (uint8_t)r), z80_out(&m.cpu, 0xA1, v); }

static void test_vram_addressing(void) {
    static Tms9918 vdp;
    tms9918_reset(&vdp);
    tms9918_write_ctrl(&vdp, 0);
    tms9918_write_ctrl(&vdp, 0x40);
    for (unsigned addr = 0; addr < sizeof vdp.vram; ++addr)
        tms9918_write_data(&vdp, (uint8_t)(addr / 64));

    tms9918_write_ctrl(&vdp, 0x80);
    tms9918_write_ctrl(&vdp, 0x81);
    assert(vdp.buffer == 255);
    assert(vdp.vram[0x0040] == 0x40 && vdp.vram[0x0080] == 1);
    assert(vdp.vram[0x2000] == 0x80);

    /* A register write that keeps the mode preserves the mapping. */
    tms9918_write_ctrl(&vdp, 0xc0);
    tms9918_write_ctrl(&vdp, 0x81);
    tms9918_write_ctrl(&vdp, 0x40);
    tms9918_write_ctrl(&vdp, 0);
    assert(tms9918_read_data(&vdp) == 0x40);

    tms9918_write_ctrl(&vdp, 0);
    tms9918_write_ctrl(&vdp, 0x81);
    for (unsigned addr = 0; addr < sizeof vdp.vram; ++addr)
        assert(vdp.vram[addr] == (uint8_t)(addr / 64));
}

static void test_special_mappers(void) {
    static uint8_t cart[0x60000];
    for (unsigned i = 0; i < sizeof cart; i++) cart[i] = (uint8_t)(i >> 13);
    assert(!msx_init(&m, cart, sizeof cart, msx_bios, sizeof msx_bios, 0));
    m.mapper = MSX_RTYPE;
    msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(z80_read(&m.cpu, 0x3FFF) == 0xFF && z80_read(&m.cpu, 0xC000) == 0xFF);
    assert(msx_code_bank(&m, 0x4000) == 46 && z80_read(&m.cpu, 0x6000) == 47);
    assert(msx_code_bank(&m, 0x8000) == 0);
    z80_write(&m.cpu, 0x4000, 0x8F);
    assert(msx_code_bank(&m, 0x8000) == 30);
    z80_write(&m.cpu, 0x7FFF, 0x9B);
    assert(msx_code_bank(&m, 0x8000) == 38 && z80_read(&m.cpu, 0xA000) == 39);
    z80_write(&m.cpu, 0x8000, 0);
    assert(msx_code_bank(&m, 0x8000) == 38 && msx_code_bank(&m, 0x4000) == 46);

    assert(!msx_init(&m, cart, 0x10000, msx_bios, sizeof msx_bios, 0));
    m.mapper = MSX_CROSSBLAIM;
    msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(msx_code_bank(&m, 0x0000) == 2 && msx_code_bank(&m, 0xC000) == 2);
    z80_write(&m.cpu, 0xFFFF, 0xFE);
    assert(msx_code_bank(&m, 0x8000) == 4 && msx_code_bank(&m, 0x4000) == 0);
    assert(z80_read(&m.cpu, 0x0000) == 0xFF && z80_read(&m.cpu, 0xFFFF) == 0xFF);
    z80_write(&m.cpu, 0x0000, 0xFF);
    assert(z80_read(&m.cpu, 0xA000) == 7);
    z80_out(&m.cpu, 0xA8, 0xD5);  /* page 3 selects RAM */
    z80_write(&m.cpu, 0xFFFF, 1);
    assert(z80_read(&m.cpu, 0xA000) == 7 && m.ram[0xFFFF] == 1);
    z80_write(&m.cpu, 0x4000, 1);
    assert(msx_code_bank(&m, 0x8000) == 2 && msx_code_bank(&m, 0x0000) == 2);
}

static void test_game_master2(void) {
    static uint8_t cart[0x20000];
    for (unsigned i = 0; i < sizeof cart; ++i) cart[i] = (uint8_t)(i >> 13);
    assert(!msx_init(&m, cart, sizeof cart, msx_bios, sizeof msx_bios, 0));
    m.mapper = MSX_GAMEMASTER2;
    msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(z80_read(&m.cpu, 0x3FFF) == 0xFF && z80_read(&m.cpu, 0xC000) == 0xFF);
    assert(z80_read(&m.cpu, 0x4000) == 0 && z80_read(&m.cpu, 0x6000) == 1);
    assert(z80_read(&m.cpu, 0x8000) == 2 && z80_read(&m.cpu, 0xA000) == 3);
    z80_write(&m.cpu, 0x6FFF, 0xCF);
    z80_write(&m.cpu, 0x7000, 0x02);
    assert(z80_read(&m.cpu, 0x6000) == 15 && msx_code_bank(&m, 0x6000) == 15);

    z80_write(&m.cpu, 0xA000, 0x10);  /* SRAM page 0, writable at $B000 */
    z80_write(&m.cpu, 0xB123, 0x56);
    assert(z80_read(&m.cpu, 0xA123) == 0x56 && z80_read(&m.cpu, 0xB123) == 0x56);
    z80_write(&m.cpu, 0x8000, 0x30);  /* SRAM page 1 becomes the write page */
    z80_write(&m.cpu, 0xB123, 0x78);
    z80_write(&m.cpu, 0x9123, 0xFF);  /* SRAM reads in this window only */
    assert(z80_read(&m.cpu, 0x8123) == 0x78 && z80_read(&m.cpu, 0x9123) == 0x78);
    assert(z80_read(&m.cpu, 0xA123) == 0x56 && msx_code_bank(&m, 0x8123) == -1);
    z80_write(&m.cpu, 0xA000, 3);
    z80_write(&m.cpu, 0xB123, 0xFF);
    msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(z80_read(&m.cpu, 0x8000) == 2);
    z80_write(&m.cpu, 0x8000, 0x30);
    assert(z80_read(&m.cpu, 0x8123) == 0x78);
}

static void test_msx(void) {
    /* a 16 KB plain cartridge with its start in page 1: repeated through the slot */
    memset(rom, 0, 0x4000);
    rom[0] = 'A', rom[1] = 'B', rom[2] = 0x10, rom[3] = 0x40, rom[0x10] = 0x77;
    assert(msx_init(&m, rom, 0x4000, msx_bios, 0x1000, 0) && msx_init(&m, rom, 0x4000, NULL, 0x8000, 0));
    assert(!msx_init(&m, rom, 0x4000, msx_bios, sizeof msx_bios, 0) && m.mapper == MSX_PLAIN);
    msx_bios[0x1234] = 0x99;
    assert(z80_read(&m.cpu, 0x1234) == 0x99 && z80_read(&m.cpu, 0xC000) == 0xFF);  /* slot 0 in every page at reset */
    z80_out(&m.cpu, 0xA8, 0x55);                            /* slot 1 everywhere */
    assert(z80_in(&m.cpu, 0xA8) == 0x55);
    assert(z80_read(&m.cpu, 0x4010) == 0x77 && z80_read(&m.cpu, 0x8010) == 0x77 && z80_read(&m.cpu, 0x0010) == 0x77);
    z80_out(&m.cpu, 0xA8, 0xFF);                            /* slot 3: RAM */
    z80_write(&m.cpu, 0x0001, 0x12), z80_write(&m.cpu, 0xFFFF, 0x34);
    assert(z80_read(&m.cpu, 0x0001) == 0x12 && m.ram[0xFFFF] == 0x34);
    z80_out(&m.cpu, 0xA8, 0xAA);                            /* slot 2: nothing */
    assert(z80_read(&m.cpu, 0x0001) == 0xFF);
    rom[3] = 0x80;                                          /* its start in page 2: there only */
    msx_init(&m, rom, 0x4000, msx_bios, sizeof msx_bios, 0);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(z80_read(&m.cpu, 0x8010) == 0x77 && z80_read(&m.cpu, 0x4010) == 0xFF);

    /* the guess: the most LD (nnnn),A to a mapper's registers; ties to the later of openMSX's list */
    unsigned at = 0;
    memset(big, 0, sizeof big);
    for (int i = 0; i < 3; i++) big[at++] = 0x32, big[at++] = 0x00, big[at++] = 0x90;
    assert(msx_mapper(big, sizeof big) == MSX_KONAMI_SCC);
    for (int i = 0; i < 4; i++) big[at++] = 0x32, big[at++] = 0x00, big[at++] = 0xA0;
    assert(msx_mapper(big, sizeof big) == MSX_KONAMI);
    memset(big, 0, sizeof big), at = 0;
    for (int i = 0; i < 3; i++) big[at++] = 0x32, big[at++] = 0x00, big[at++] = 0x70;
    assert(msx_mapper(big, sizeof big) == MSX_ASCII16);  /* $7000: SCC, ASCII 8 and 16 alike */
    for (int i = 0; i < 3; i++) big[at++] = 0x32, big[at++] = 0x00, big[at++] = 0x68;
    assert(msx_mapper(big, sizeof big) == MSX_ASCII8);
    assert(msx_mapper(big, 0x8000) == MSX_PLAIN);       /* up to 32 KB, always plain */

    /* banks: each 8 KB of the ROM holds its number */
    for (unsigned i = 0; i < sizeof big; i++) big[i] = (uint8_t)(i >> 13);
    m.mapper = MSX_KONAMI_SCC;  /* by hand from here: the ROM has no stores */
    msx_init(&m, big, sizeof big, msx_bios, sizeof msx_bios, 0);
    m.mapper = MSX_KONAMI_SCC, msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    assert(z80_read(&m.cpu, 0x4000) == 0 && z80_read(&m.cpu, 0x6000) == 1 && z80_read(&m.cpu, 0x8000) == 2 && z80_read(&m.cpu, 0xA000) == 3);
    z80_write(&m.cpu, 0xB000, 5), z80_write(&m.cpu, 0x5000, 17);
    assert(z80_read(&m.cpu, 0xA000) == 5 && z80_read(&m.cpu, 0x4000) == 1);  /* 16 banks: 17 is 1 */
    z80_write(&m.cpu, 0x9800, 0x42);
    assert(z80_read(&m.cpu, 0x9800) == 2);                  /* no SCC yet: ROM */
    z80_write(&m.cpu, 0x9000, 0x3F);
    z80_write(&m.cpu, 0x9800, 0x42), z80_write(&m.cpu, 0x9861, 0x43), z80_write(&m.cpu, 0x988A, 0x1F), z80_write(&m.cpu, 0x988F, 0x11);
    assert(z80_read(&m.cpu, 0x9800) == 0x42 && z80_read(&m.cpu, 0x98A1) == 0x43);  /* channel 5 reads channel 4's wave */
    assert(m.scc.vol[0] == 15 && m.scc.enable == 0x11);
    m.mapper = MSX_ASCII8, msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    z80_write(&m.cpu, 0x6800, 7), z80_write(&m.cpu, 0x7800, 9);
    assert(z80_read(&m.cpu, 0x6000) == 7 && z80_read(&m.cpu, 0xA000) == 9 && z80_read(&m.cpu, 0x4000) == 0);
    m.mapper = MSX_ASCII16, msx_reset(&m);
    z80_out(&m.cpu, 0xA8, 0x55);
    z80_write(&m.cpu, 0x7000, 3);
    assert(z80_read(&m.cpu, 0x8000) == 6 && z80_read(&m.cpu, 0xA000) == 7);  /* 16 KB bank 3: 8 KB banks 6 and 7 */

    /* the keyboard (rows through the PPI's port C), the PPI's bit set, the joysticks through the PSG */
    m.pad[0] = PAD_B | PAD_UP | PAD_START, m.pad[1] = PAD_A | PAD_RIGHT;
    z80_out(&m.cpu, 0xAA, 8);
    assert(z80_in(&m.cpu, 0xA9) == (uint8_t)~(0x01 | 0x20));  /* Space and up */
    z80_out(&m.cpu, 0xAB, 0x0C);                            /* clear bit 6 of port C... */
    z80_out(&m.cpu, 0xAB, 0x01);                            /* ...set bit 0: row 9 */
    assert(m.ppi_c == 9 && z80_in(&m.cpu, 0xA9) == 0xFF);
    z80_out(&m.cpu, 0xAA, 6);
    assert(z80_in(&m.cpu, 0xA9) == (uint8_t)~0x20);         /* F1 */
    psg_set(15, 0x00), z80_out(&m.cpu, 0xA0, 14);
    assert(z80_in(&m.cpu, 0xA2) == (uint8_t)~(0x01 | 0x10));  /* port 1: up, trigger A */
    psg_set(15, 0x40), z80_out(&m.cpu, 0xA0, 14);
    assert(z80_in(&m.cpu, 0xA2) == (uint8_t)~(0x08 | 0x20));  /* port 2: right, trigger B */
    psg_set(1, 0xFF), z80_out(&m.cpu, 0xA0, 1);
    assert(z80_in(&m.cpu, 0xA2) == 0x0F);                   /* the register's 4 bits */

    /* the AY's envelope: shape 13 rises once and holds at the top; shape 0 falls and stays silent */
    Ay8910 ay;
    ay8910_reset(&ay);
    ay8910_address(&ay, 11), ay8910_write(&ay, 1), ay8910_address(&ay, 12), ay8910_write(&ay, 0);
    ay8910_address(&ay, 13), ay8910_write(&ay, 13);
    assert(ay.env_level == 0);
    ay8910_run(&ay, 16 * 2 * 8);
    assert(ay.env_level == 8);                              /* a step every 2 x period ticks */
    ay8910_run(&ay, 16 * 2 * 40);
    assert(ay.env_level == 15 && ay.env_hold);
    ay8910_address(&ay, 13), ay8910_write(&ay, 0);
    assert(ay.env_level == 15);
    ay8910_run(&ay, ay.next + 16 * 2 * 40);
    assert(ay.env_level == 0 && ay.env_hold);
}

int main(void) {
    test_game_master2();
    test_vram_addressing();
    test_msx();
    test_special_mappers();
    puts("msx_tests: ok");
    return 0;
}
