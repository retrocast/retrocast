#include "snes.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return false; \
    } \
} while (0)

static snes_machine s;
static uint8_t rom[98304];

static void make_rom(bool hi)
{
    memset(rom, 0xff, sizeof(rom));
    unsigned base = hi ? 0x8000 : 0;
    unsigned header = base + 0x7fc0;
    uint8_t *h = rom + header;
    memset(h, 0, 64);
    memcpy(h, "RETROCAST MACHINE TEST", 21);
    h[21] = hi ? 0x21 : 0x20;
    h[22] = 2;
    h[24] = 1;
    h[28] = h[29] = 255;
    h[30] = 0x12;
    h[28] ^= 0x12;
    h[61] = 128;
    h[59] = 129;
    rom[base] = 0x78;     /* SEI */
    rom[base + 1] = 0xcb; /* WAI */
    rom[base + 2] = 0x80; /* BRA back to WAI */
    rom[base + 3] = 0xfd;
    rom[base + 256] = 0xe6; /* INC $10 */
    rom[base + 257] = 0x10;
    rom[base + 258] = 0x40; /* RTI */
}

static bool test_maps(bool hi)
{
    make_rom(hi);
    CHECK(snes_power(&s, rom, sizeof(rom), NULL));
    CHECK(s.cpu.pc == 0x8000 && s.hirom == hi);
    CHECK(snes_read(&s, 0x808000) == 0x78);
    unsigned address = hi ? 0x206123 : 0x700123;
    snes_write(&s, address, 0xc3);
    CHECK(snes_read(&s, address | 0x800000) == 0xc3);
    snes_write(&s, 0x801234, 0xa5);
    CHECK(snes_read(&s, 0x7e1234) == 0xa5);
    return true;
}

static bool test_dma_hdma(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom), NULL));
    snes_write(&s, 0x2115, 0x80);
    snes_write(&s, 0x2116, 0x10);
    s.wram[0x100] = 0x11;
    s.wram[0x101] = 0x22;
    s.wram[0x102] = 0x33;
    s.wram[0x103] = 0x44;
    const uint8_t dma[] = {1, 0x18, 0, 1, 0x7e, 4, 0};
    for (unsigned i = 0; i < sizeof(dma); ++i) snes_write(&s, 0x4300 + i, dma[i]);
    snes_write(&s, 0x420b, 1);
    snes_frame(&s);
    CHECK(s.frames == 1 && s.dma_enable == 0);
    CHECK(!memcmp(s.ppu.vram + 32, s.wram + 256, 4));
    CHECK(s.ppu.vmain_addr == 0x12);

    /* Mode 0 writes the brightness register once on each of two lines. */
    s.wram[0x200] = 0x82;
    s.wram[0x201] = 15;
    s.wram[0x202] = 8;
    s.wram[0x203] = 0;
    const uint8_t hdma[] = {0, 0, 0, 2, 0x7e};
    for (unsigned i = 0; i < sizeof(hdma); ++i) snes_write(&s, 0x4300 + i, hdma[i]);
    snes_write(&s, 0x420c, 1);
    s.ppu.color[0] = 31;
    snes_frame(&s);
    snes_frame(&s);
    CHECK(s.ppu.reg[0] == 8);
    CHECK(s.ppu.picture[0][0] == 31);
    CHECK(s.ppu.picture[1][0] == 17);
    return true;
}

static bool test_timing(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom), NULL));
    snes_write(&s, 0x4200, 0x80);
    snes_frame(&s);
    snes_frame(&s);
    CHECK(s.wram[16] == 2);
    CHECK(s.frames == 2);
    return true;
}

int main(void)
{
    if (!test_maps(false) || !test_maps(true) || !test_dma_hdma() || !test_timing())
        return 1;
    puts("SNES machine: 4 checks passed");
    return 0;
}
