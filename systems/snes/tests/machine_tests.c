#include "snes.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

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
    CHECK(snes_power(&s, rom, sizeof(rom)));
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
    CHECK(snes_power(&s, rom, sizeof(rom)));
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
    CHECK(snes_power(&s, rom, sizeof(rom)));
    snes_write(&s, 0x4200, 0x80);
    snes_frame(&s);
    CHECK(!s.refresh_early);
    snes_frame(&s);
    CHECK(s.refresh_early);
    CHECK(s.wram[16] == 2);
    CHECK(s.frames == 2);
    return true;
}

static bool test_bus_span_events(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.cpu.stopped = true; /* Each step advances one six-clock bus cycle. */
    snes_write(&s, 0x4207, 0);
    snes_write(&s, 0x4208, 0);
    snes_write(&s, 0x4200, 0x10);
    s.clock = 12;
    snes_step(&s);
    CHECK(s.clock == 18 && s.irq_flag == 128 && s.cpu.irq);

    s.refresh_early = false;
    s.clock = 532;
    snes_step(&s);
    CHECK(s.clock == 578);

    s.line = 1;
    s.clock = 1090;
    s.ppu.reg[0] = 15;
    s.ppu.color[0] = 31;
    snes_step(&s);
    CHECK(s.clock == 1096 && s.ppu.picture[0][0] == 31);
    return true;
}

static bool test_line_shortened_under_the_clock(void)
{
    /* Interlace off on line 240 of an odd field, past dot 1360: the line ends there, not
     * after the clock wraps 2^32 master clocks later (seconds, the APU far ahead). */
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.line = 240, s.clock = 1362, s.ppu.field = true;
    s.ppu.reg[0x33] = 1;
    snes_write(&s, 0x2133, 0);
    unsigned frames = s.frames;
    clock_t start = clock();
    snes_frame(&s);
    CHECK(s.frames == frames + 1);
    CHECK(clock() - start < CLOCKS_PER_SEC / 2);  /* a frame takes milliseconds */
    return true;
}

static bool test_ppu_latches_and_color(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    snes_write(&s, 0x210d, 3);
    snes_write(&s, 0x210e, 0x2d);
    snes_write(&s, 0x210f, 1);
    CHECK(s.ppu.scroll[2] == 0x12b);

    snes_write(&s, 0x2100, 15);
    snes_write(&s, 0x2130, 2);
    snes_write(&s, 0x2131, 0x20);
    snes_write(&s, 0x2132, 0x24);
    s.ppu.color[0] = 3;
    snes_render_line(&s.ppu, 0);
    CHECK(s.ppu.picture[0][0] == 7);
    snes_write(&s, 0x2133, 8);
    snes_render_line(&s.ppu, 0);
    CHECK(s.ppu.picture[0][0] == 6);
    CHECK(s.ppu.picture[0][1] == 6);
    return true;
}

static bool test_ppu_tile_rows_and_windows(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.ppu.reg[0x00] = 15;
    s.ppu.reg[0x05] = 1;
    s.ppu.reg[0x0b] = 1;
    s.ppu.reg[0x23] = 0x0a;
    s.ppu.reg[0x26] = 2;
    s.ppu.reg[0x27] = 4;
    s.ppu.reg[0x28] = 4;
    s.ppu.reg[0x29] = 5;
    s.ppu.reg[0x2a] = 2; /* BG1 combines its two windows with XOR. */
    s.ppu.reg[0x2c] = 1;
    s.ppu.reg[0x2e] = 1;
    s.ppu.color[1] = 1;
    s.ppu.color[2] = 2;
    s.ppu.color[4] = 4;
    s.ppu.color[8] = 8;
    s.ppu.vram[3] = 0x40; /* Second map entry uses the same tile, flipped. */
    s.ppu.vram[8194] = 0x88;
    s.ppu.vram[8195] = 0x44;
    s.ppu.vram[8210] = 0x22;
    s.ppu.vram[8211] = 0x11;
    snes_render_line(&s.ppu, 0);
    static const uint16_t expected[] = {1, 2, 0, 0, 1, 0, 4, 8, 8, 4, 2, 1, 8, 4, 2, 1};
    CHECK(!memcmp(s.ppu.picture[0], expected, sizeof(expected)));

    s.ppu.reg[0x2c] = 0;
    s.ppu.reg[0x31] = 0xe0; /* Subtract fixed color from the backdrop and halve. */
    s.ppu.color[0] = 28 | (5 << 5) | (19 << 10);
    s.ppu.fixed = 1 | (12 << 5) | (3 << 10);
    snes_render_line(&s.ppu, 0);
    CHECK(s.ppu.picture[0][0] == (13 | (8 << 10)));
    return true;
}

static void dsp_opcode(uint8_t *firmware, unsigned address, uint32_t opcode)
{
    firmware[3 * address] = (uint8_t)opcode;
    firmware[3 * address + 1] = (uint8_t)(opcode >> 8);
    firmware[3 * address + 2] = (uint8_t)(opcode >> 16);
}

static void dsp_fixture(uint8_t *firmware)
{
    dsp_opcode(firmware, 0, 0xc00006); /* LD 0, DR */
    dsp_opcode(firmware, 1, 0x97c004); /* JRQM 1 */
    dsp_opcode(firmware, 2, 0x00009a); /* MOV DR, K without setting RQM */
    dsp_opcode(firmware, 3, 0xd0000d); /* LD $4000, L */
    dsp_opcode(firmware, 4, 0x210000); /* OR product high into A */
    dsp_opcode(firmware, 5, 0x000016); /* MOV A, DR */
    dsp_opcode(firmware, 6, 0x97c018); /* JRQM 6 */
    dsp_opcode(firmware, 7, 0xc10007); /* LD $0400, SR (8-bit host mode) */
    dsp_opcode(firmware, 8, 0xc01fc6); /* LD $007f, DR */
    dsp_opcode(firmware, 9, 0x97c024); /* JRQM 9 */
}

static bool test_dsp1_core(void)
{
    uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE] = {0};
    dsp_fixture(firmware);
    snes_dsp1 *d = &s.dsp1;
    snes_dsp1_power(d, firmware);
    snes_dsp1_run(d, 24);
    CHECK(snes_dsp1_read(d, true) == 0x80 && d->pc == 1);
    snes_dsp1_write(d, false, 0);
    snes_dsp1_run(d, 24);
    CHECK(snes_dsp1_read(d, true) == 0x90 && d->pc == 1);
    snes_dsp1_write(d, false, 0xc0);
    CHECK(snes_dsp1_read(d, true) == 0);
    snes_dsp1_run(d, 4);
    CHECK(snes_dsp1_read(d, true) == 0);
    snes_dsp1_run(d, 1);
    CHECK(snes_dsp1_read(d, true) == 0x80);
    CHECK(snes_dsp1_read(d, false) == 0);
    CHECK(snes_dsp1_read(d, true) == 0x90);
    CHECK(snes_dsp1_read(d, false) == 0xe0);
    snes_dsp1_run(d, 24);
    CHECK(snes_dsp1_read(d, true) == 0x84);
    CHECK(snes_dsp1_read(d, false) == 0x7f);
    CHECK(snes_dsp1_read(d, true) == 4);
    return true;
}

static bool test_dsp1_board(bool hi)
{
    uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE] = {0};
    dsp_fixture(firmware);
    make_rom(hi);
    uint8_t *header = rom + (hi ? 0xffc0 : 0x7fc0);
    header[22] = hi ? 5 : 3;
    if (!hi) {
        memcpy(header, "PILOTWINGS           ", 21);
        header[24] = 0;
    }
    CHECK(snes_power_cart(&s, rom, sizeof(rom), NULL, NULL) ==
          (hi ? SNES_CART_NEEDS_DSP1B : SNES_CART_NEEDS_DSP1));
    CHECK(snes_power_cart(&s, rom, sizeof(rom), firmware, firmware) == SNES_CART_OK);
    unsigned data = hi ? 0x006000 : 0x308000;
    unsigned status = hi ? 0x007000 : 0x30c000;
    CHECK(snes_read(&s, status | 0x800000) == 0x80);
    snes_write(&s, status, 0xff);
    snes_write(&s, data, 0);
    snes_write(&s, data | 0x800000, 0xc0);
    CHECK(snes_read(&s, status) == 0);
    snes_frame(&s);
    CHECK(snes_read(&s, status) == 0x80);
    CHECK(snes_read(&s, data) == 0);
    CHECK(snes_read(&s, data | 0x800000) == 0xe0);
    if (hi) {
        snes_write(&s, 0x206123, 0x7e);
        CHECK(snes_read(&s, 0xa06123) == 0x7e);
    } else {
        CHECK(snes_read(&s, 0x008000) == 0x78);
        memcpy(header, "TOP GEAR 3000", 13);
        CHECK(snes_power_cart(&s, rom, sizeof(rom), firmware, firmware) == SNES_CART_UNSUPPORTED);
        memcpy(header, "ROCKMAN X2           ", 21);
        CHECK(snes_power_cart(&s, rom, sizeof(rom), firmware, firmware) == SNES_CART_UNSUPPORTED);
    }
    return true;
}

static bool test_dsp1_lorom_sram_boards(void)
{
    static uint8_t large_rom[0x108000];
    uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE] = {0};
    dsp_fixture(firmware);
    make_rom(false);
    rom[0x7fd6] = 5;
    CHECK(snes_power_cart(&s, rom, sizeof(rom), NULL, firmware) == SNES_CART_OK);
    CHECK(snes_read(&s, 0x20c000) == 0x80 && snes_read(&s, 0xbfc000) == 0x80);
    snes_write(&s, 0x708123, 0x5a);
    CHECK(snes_read(&s, 0xf08123) == 0x5a);

    memcpy(large_rom, rom, sizeof(rom));
    CHECK(snes_power_cart(&s, large_rom, sizeof(large_rom), NULL, firmware) == SNES_CART_OK);
    CHECK(snes_read(&s, 0x604000) == 0x80 && snes_read(&s, 0xef4000) == 0x80);
    snes_write(&s, 0x600000, 0);
    snes_write(&s, 0xe00000, 0xc0);
    snes_frame(&s);
    CHECK(snes_read(&s, 0x604000) == 0x80);

    /* Two reads at the fixed DSP address fill one CGRAM word. */
    const uint8_t dma[] = {8, 0x22, 0, 0, 0x60, 2, 0};
    for (unsigned i = 0; i < sizeof(dma); ++i) snes_write(&s, 0x4300 + i, dma[i]);
    snes_write(&s, 0x420b, 1);
    snes_frame(&s);
    CHECK(s.ppu.color[0] == 0x6000);
    return true;
}

int main(void)
{
    if (!test_maps(false) || !test_maps(true) || !test_dma_hdma() || !test_timing() ||
        !test_bus_span_events() ||
        !test_ppu_latches_and_color() || !test_ppu_tile_rows_and_windows() ||
        !test_line_shortened_under_the_clock() ||
        !test_dsp1_core() || !test_dsp1_board(false) || !test_dsp1_board(true) ||
        !test_dsp1_lorom_sram_boards())
        return 1;
    puts("SNES machine: 12 checks passed");
    return 0;
}
