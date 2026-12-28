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

static void count_sample(void *context, int16_t left, int16_t right)
{
    (void)left; (void)right;
    ++*(unsigned *)context;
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
    /* 600 frames give 319,873 samples (319,474 at the nominal 32,000 Hz) */
    unsigned samples = 0;
    while (s.frames < 602) snes_frame_audio(&s, count_sample, &samples);
    CHECK(samples >= 319870 && samples <= 319876);
    /* A register is read four clocks before its bus cycle ends. */
    memcpy(rom, "\xad\x37\x21", 3);  /* LDA $2137 latches the beam */
    CHECK(snes_power(&s, rom, sizeof(rom)));
    snes_step(&s);
    CHECK(s.cpu.pc == 0x8003 && s.ppu.latched_h == (s.clock - 4) / 4 && s.clock % 4 == 0);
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
    s.line = 1;
    s.clock = 4;
    snes_step(&s);
    CHECK(s.clock == 10 && s.irq_flag == 128 && !s.cpu.irq);  /* the CPU's line follows the flag */
    CHECK((snes_read(&s, 0x4211) & 128) && s.irq_flag);       /* and a read before it leaves the flag */
    snes_step(&s);
    CHECK(s.clock == 16 && s.cpu.irq);
    CHECK((snes_read(&s, 0x4211) & 128) && !s.irq_flag && !s.cpu.irq);
    s.line = 225;
    s.clock = 2;
    s.nmi_flag = 128;
    CHECK((snes_read(&s, 0x4210) & 128) && s.nmi_flag);
    s.clock = 6;
    CHECK((snes_read(&s, 0x4210) & 128) && !s.nmi_flag);
    s.line = 1;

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

/* An SA-1 program, one "LDA #value, STA address" at a time. */
static unsigned program;

static void emit(const uint8_t *code, unsigned size)
{
    memcpy(rom + program, code, size);
    program += size;
}

static void store(unsigned address, unsigned value)
{
    emit((uint8_t[]){0xa9, (uint8_t)value, 0x8d, (uint8_t)address, (uint8_t)(address >> 8)}, 5);
}

static void copy(unsigned from, unsigned to)
{
    emit((uint8_t[]){0xad, (uint8_t)from, (uint8_t)(from >> 8), 0x8d, (uint8_t)to, (uint8_t)(to >> 8)}, 6);
}

/* The cartridge, its S-CPU asleep in WAI and its SA-1 program open at $00:9000. */
static bool sa1_begin(void)
{
    make_rom(false);
    rom[0x7fd5] = 0x23;
    rom[0x7fd6] = 0x35;
    rom[0x7fd8] = 3;
    program = 0x1000;
    emit((uint8_t[]){0x18, 0xfb}, 2);  /* CLC, XCE: native mode, eight-bit registers */
    store(0x222a, 0xff);
    store(0x2227, 0x80);
    return true;
}

static bool sa1_start(void)
{
    CHECK(snes_power(&s, rom, sizeof(rom)));
    CHECK(s.has_sa1 && s.battery && s.sram_size == 8192 && s.sram[0] == 255);
    snes_write(&s, 0x2203, 0x00);
    snes_write(&s, 0x2204, 0x90);
    snes_write(&s, 0x2200, 0x00);
    return true;
}

static bool test_sa1_memory(void)
{
    static uint8_t large[0x400000];
    CHECK(sa1_begin());
    memcpy(large, rom, sizeof(rom));
    for (unsigned i = 1; i < 4; ++i) large[i << 20] = (uint8_t)(0xa0 + i);
    CHECK(snes_power(&s, large, sizeof(large)));
    CHECK(snes_read(&s, 0x208000) == 0xa1 && snes_read(&s, 0x808000) == 0xa2 && snes_read(&s, 0xf00000) == 0xa3);
    snes_write(&s, 0x2221, 0x03);  /* the bank moves in $D0-$DF, and in $20-$3F only with bit 7 */
    CHECK(snes_read(&s, 0xd00000) == 0xa3 && snes_read(&s, 0x208000) == 0xa1);
    snes_write(&s, 0x2221, 0x83);
    CHECK(snes_read(&s, 0x208000) == 0xa3);

    snes_write(&s, 0x3000, 0x11);  /* protected until $2229 */
    CHECK(snes_read(&s, 0x3000) == 0);
    snes_write(&s, 0x2229, 1);
    snes_write(&s, 0x3000, 0x11);
    snes_write(&s, 0x3100, 0x11);
    CHECK(snes_read(&s, 0x803000) == 0x11 && snes_read(&s, 0x3100) == 0);

    snes_write(&s, 0x2228, 0);  /* protects 256 bytes */
    snes_write(&s, 0x4000ff, 0x22);
    snes_write(&s, 0x400100, 0x22);
    CHECK(snes_read(&s, 0x6000 + 0xff) == 0xff && snes_read(&s, 0x6100) == 0x22);
    snes_write(&s, 0x2226, 0x80);
    snes_write(&s, 0x60ff, 0x33);
    CHECK(snes_read(&s, 0x4000ff) == 0x33);
    return true;
}

static bool test_sa1_program(void)
{
    CHECK(sa1_begin());
    store(0x2250, 0);                                /* -3 * 5 */
    store(0x2251, 0xfd), store(0x2252, 0xff), store(0x2253, 5), store(0x2254, 0);
    for (unsigned i = 0; i < 4; ++i) copy(0x2306 + i, 0x3000 + i);
    store(0x2250, 1);                                /* -7 / 2, rounded down */
    store(0x2251, 0xf9), store(0x2252, 0xff), store(0x2253, 2), store(0x2254, 0);
    for (unsigned i = 0; i < 4; ++i) copy(0x2306 + i, 0x3004 + i);
    store(0x2250, 2);                                /* 2 * 3 + 4 * 5 */
    store(0x2251, 2), store(0x2252, 0), store(0x2253, 3), store(0x2254, 0);
    store(0x2251, 4), store(0x2253, 5), store(0x2254, 0);
    copy(0x2306, 0x3008);
    store(0x2258, 0x83);                             /* three bits at a time from $00:A000 */
    store(0x2259, 0), store(0x225a, 0xa0), store(0x225b, 0);
    copy(0x230c, 0x3009), copy(0x230d, 0x300a), copy(0x230c, 0x300b);
    store(0x223f, 0);                                /* a four-bit pixel in the bitmap view */
    store(0x2225, 0x80);
    store(0x6003, 0x07);
    copy(0x6003, 0x300c);
    store(0x2238, 4), store(0x2239, 0);              /* DMA: four bytes of ROM to I-RAM $0100 */
    store(0x2230, 0x80);
    store(0x2232, 0), store(0x2233, 0xa0), store(0x2234, 0);
    store(0x2235, 0), store(0x2236, 1);
    copy(0x2301, 0x300d);
    store(0x2230, 0xa0), store(0x2231, 0);           /* type 2 conversion, 8 bits a pixel */
    store(0x2235, 0), store(0x2236, 2);
    for (unsigned i = 0; i < 8; ++i) store(0x2240 + i, 1u << i);
    store(0x2230, 0xb0);                             /* type 1, from BW-RAM $1000 */
    store(0x2232, 0), store(0x2233, 0x10), store(0x2234, 0);
    store(0x2235, 0), store(0x2236, 3);
    store(0x2209, 0x85);                             /* a message to the S-CPU */
    emit((uint8_t[]){0xdb}, 1);                      /* STP */
    memcpy(rom + 0x2000, "\x9a\x5c\x37\x01", 4);
    CHECK(sa1_start());
    s.cpu.stopped = true;
    for (unsigned i = 0; i < 8; ++i) s.sram[0x1000 + i] = (uint8_t)(i & 1 ? 0x81 : 0x02);
    snes_frame(&s);
    CHECK(s.sa1.cpu.stopped);
    static const uint8_t expected[] = {
        0xf1, 0xff, 0xff, 0xff,  0xfc, 0xff, 1, 0,  26,
        0x9a, 0x5c, (0x5c9a >> 3) & 255,  7,  0x20,
    };
    CHECK(!memcmp(s.sa1.iram, expected, sizeof(expected)));
    CHECK(s.sram[1] == 0x7f);  /* the pixel's neighbour is untouched */
    CHECK(!memcmp(s.sa1.iram + 0x100, rom + 0x2000, 4) && s.sa1.iram[0x104] == 0);
    for (unsigned p = 0; p < 8; ++p)                 /* pixel x has only plane x set */
        CHECK(s.sa1.iram[0x200 + ((p & 6) << 3) + (p & 1)] == 0x80 >> p);

    CHECK(snes_read(&s, 0x2300) == 0xa5 && !s.cpu.irq);
    snes_write(&s, 0x2201, 0x80);
    CHECK(s.cpu.irq);
    snes_write(&s, 0x2202, 0x80);
    CHECK(!s.cpu.irq && snes_read(&s, 0x2300) == 0x25);
    CHECK(snes_read(&s, 0x401000) == 0x55 && snes_read(&s, 0x401001) == 0xaa);  /* planes 0 and 1 */
    CHECK(snes_read(&s, 0x401031) == 0x55);                                    /* plane 7 */
    snes_write(&s, 0x2231, 0x80);
    CHECK(snes_read(&s, 0x401000) == 0x02);
    return true;
}

static bool test_sa1_timer_wrap(void)
{
    CHECK(sa1_begin());
    CHECK(snes_power(&s, rom, sizeof rom));
    /* Held in reset, the SA-1 still counts clocks with timer compares off. */
    s.sa1.hcounter = 1360;
    s.sa1.vcounter = 261;
    snes_sa1_run(&s, 2);
    CHECK(s.sa1.hcounter == 1362 && s.sa1.vcounter == 261);
    snes_sa1_run(&s, 2);
    CHECK(!s.sa1.hcounter && !s.sa1.vcounter);
    s.sa1.reg[0x10] = 0x80;  /* linear counter */
    snes_sa1_run(&s, 2046);
    CHECK(s.sa1.hcounter == 2046 && !s.sa1.vcounter);
    snes_sa1_run(&s, 2);
    CHECK(!s.sa1.hcounter && s.sa1.vcounter == 1);
    return true;
}

static bool test_sa1_interrupts(void)
{
    CHECK(sa1_begin());
    store(0x2212, 100);
    store(0x2210, 1);                                /* an interrupt a line */
    store(0x220a, 0x50);
    emit((uint8_t[]){0x58, 0xcb, 0x80, 0xfd}, 4);    /* CLI, WAI, back to WAI */
    program = 0x1800;
    emit((uint8_t[]){0xee, 0x00, 0x30}, 3);          /* IRQ: INC $3000 */
    store(0x220b, 0x40);
    emit((uint8_t[]){0x40}, 1);
    program = 0x1900;
    emit((uint8_t[]){0xee, 0x01, 0x30}, 3);          /* NMI: INC $3001 */
    store(0x220b, 0x10);
    emit((uint8_t[]){0x40}, 1);
    CHECK(sa1_start());
    snes_write(&s, 0x2206, 0x99);
    snes_write(&s, 0x2208, 0x98);
    snes_frame(&s);
    uint8_t lines = s.sa1.iram[0];
    snes_frame(&s);
    CHECK((uint8_t)(s.sa1.iram[0] - lines) == (262 & 255));
    snes_write(&s, 0x2200, 0x10);
    snes_frame(&s);
    CHECK(s.sa1.iram[1] == 1);
    rom[0x1900 + 7] = 0xea, rom[0x1900 + 6] = 0xea, rom[0x1900 + 5] = 0xea;  /* the NMI's STA $220b */
    for (unsigned i = 2; i < 5; ++i) {               /* each message interrupts, the last one cleared or not */
        snes_write(&s, 0x2200, 0x10);
        snes_frame(&s);
        CHECK(s.sa1.iram[1] == i);
    }
    snes_write(&s, 0x2200, 0x40);                    /* told to wait: no more interrupts taken */
    snes_frame(&s);
    lines = s.sa1.iram[0];
    snes_frame(&s);
    CHECK(s.sa1.iram[0] == lines);
    return true;
}

static bool test_superfx(void)
{
    make_rom(false);
    rom[0x7fbd] = 6;     /* 64 KB of RAM */
    rom[0x7fd6] = 0x15;
    rom[0x7fda] = 0x33;
    static const uint8_t code[] = {
        0x02,                       /* CACHE: from here it runs too fast for a store to end */
        0xa0, 0x0c, 0x4e,           /* IBT R0,#12; COLOR */
        0xa1, 5, 0xa2, 3, 0x4c,     /* plot at 5,3 */
        0xa1, 5, 0xa0, 0,
        0x3d, 0x4c,                 /* RPIX to R0 */
        0xf5, 0, 2, 0x35,           /* STW (R5): its second byte is still on the way at STOP */
        0x00, 0x01,
    };
    memcpy(rom + 0x1000, code, sizeof code);
    for (unsigned taken = 0; taken < 2; ++taken) {
        CHECK(snes_power(&s, rom, sizeof rom));
        CHECK(s.has_superfx && s.superfx_oscillator && s.battery && s.sram_size == 65536);
        s.cpu.stopped = true;
        snes_write(&s, 0x3038, 4);  /* the picture at $1000, 4 bits a pixel */
        snes_write(&s, 0x303a, taken ? 0x11 : 0x19);
        snes_write(&s, 0x301e, 0);
        snes_write(&s, 0x301f, 0x90);
        CHECK(snes_read(&s, 0xffea) == 8 && snes_read(&s, 0xffeb) == 1);  /* the chip has the ROM */
        snes_frame(&s);
        if (taken) {                /* the S-CPU has the RAM: the chip waits, and nothing is lost */
            CHECK((snes_read(&s, 0x3030) & 0x20) && !s.cpu.irq && snes_read(&s, 0x700201) == 0xff);
            snes_write(&s, 0x303a, 0x19);
            s.mdr = 0x77;
            CHECK(snes_read(&s, 0x700201) == 0x77);
            snes_frame(&s);
        }
        CHECK(!(snes_read(&s, 0x3030) & 0x20) && s.cpu.irq);
        CHECK((snes_read(&s, 0x3031) & 0x80) && !s.cpu.irq);
        CHECK(snes_read(&s, 0x700200) == 12 && snes_read(&s, 0x6201) == 0);
        CHECK(snes_read(&s, 0x701006) == 0xfb && snes_read(&s, 0x701007) == 0xfb &&
              snes_read(&s, 0x701016) == 0xff && snes_read(&s, 0x701017) == 0xff);
        CHECK(snes_read(&s, 0x408000) == rom[0x8000] && snes_read(&s, 0x9000) == 2);
    }
    rom[0x7fda] = 1;                /* no longer header: the first chip, on the console's clock */
    CHECK(snes_power(&s, rom, sizeof rom) && !s.superfx_oscillator && s.sram_size == 32768);
    return true;
}

static void set16(uint8_t *data, unsigned value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

static bool test_cx4(void)
{
    static const uint16_t first[] = {
        0x6403, 0x9c05, 0x6002, 0xe061,     /* A = 3; times 5; the product to R1 */
        0xe00c, 0xec04,                     /* its low byte to data RAM 4 */
        0x7501, 0x6008, 0xe062,             /* data ROM $101, the root of 1, to R2 */
        0x6058, 0xe013, 0x602e, 0x1c00,     /* read cartridge ROM at $008000, wait for it */
        0x6003, 0xe063,
        0x6701, 0x2a00,                     /* call page 1 */
        0x9401, 0xe065,                     /* A - 1 to R5 */
        0x8501, 0xe066,                     /* (A << 1) + 1 to R6 */
        0xfc00,                             /* HALT */
    };
    static const uint16_t second[] = {0x6442, 0xe064, 0x3c00};
    make_rom(false);
    rom[0x7fbf] = 0x10;
    rom[0x7fd6] = 0xf3;
    for (unsigned i = 0; i < sizeof first / 2; ++i) set16(rom + 0x2000 + i * 2, first[i]);
    for (unsigned i = 0; i < sizeof second / 2; ++i) set16(rom + 0x2200 + i * 2, second[i]);
    CHECK(snes_power(&s, rom, sizeof rom) && s.has_cx4 && !s.battery);
    s.cpu.stopped = true;
    snes_write(&s, 0x7f6e, 0x55);           /* the S-CPU's IRQ vector while the chip has the ROM */
    snes_write(&s, 0x7f41, 0x80);           /* DMA: four bytes of ROM $008000 to data RAM $10 */
    snes_write(&s, 0x7f43, 4);
    snes_write(&s, 0x7f45, 0x10);
    snes_write(&s, 0x7f46, 0x60);
    snes_write(&s, 0x7f47, 0);
    s.mdr = 0x77;
    CHECK(snes_read(&s, 0x7f5f) == 0xc0 && snes_read(&s, 0x8000) == 0x77 && snes_read(&s, 0xffee) == 0x55);
    snes_frame(&s);
    CHECK(snes_read(&s, 0x7f5f) == 0 && snes_read(&s, 0x8000) == rom[0]);
    CHECK(!memcmp(s.cx4.ram + 0x10, rom, 4) && s.cx4.ram[0x14] == 0 && !s.cpu.irq);

    snes_write(&s, 0x7f4a, 0xa0);           /* the program at $00:A000 */
    snes_write(&s, 0x7f4f, 0);
    CHECK(snes_read(&s, 0x7f5f) == 0x40);
    snes_frame(&s);
    CHECK(s.cx4.halted && s.cpu.irq && snes_read(&s, 0x7f5f) == 2);
    CHECK(s.cx4.gpr[1] == 15 && snes_read(&s, 0x6004) == 15 && s.cx4.gpr[2] == 0x100000);
    CHECK(s.cx4.gpr[3] == rom[0] && s.cx4.gpr[4] == 0x42 && s.cx4.gpr[5] == 0x41 && s.cx4.gpr[6] == 0x83);
    CHECK(snes_read(&s, 0x7f86) == 0 && snes_read(&s, 0x7f88) == 0x10);  /* R2's bytes */
    snes_write(&s, 0x7f51, 1);
    CHECK(!s.cpu.irq && snes_read(&s, 0x7f5f) == 0);
    snes_write(&s, 0x700010, 0x12);
    CHECK(snes_read(&s, 0x700010) == 0x12);

    rom[0x7fd6] = 3;                        /* a prototype with a DSP's type byte */
    memcpy(rom + 0x7fc0, "ROCKMAN X2           ", 21);
    CHECK(snes_power(&s, rom, sizeof rom) && s.has_cx4);
    return true;
}

static bool test_sdd1(void)
{
    static const uint8_t packed[11] = {0x93, 0xd5, 0x26, 0x7e, 0x08, 0xf1, 0x5c, 0xa7, 0x3d, 0x60, 0x9e};
    static const uint8_t expected[4][16] = {  /* one for each layout of bit planes, from ares's decompressor */
        {0xd9, 0x50, 0xc9, 0x2a, 0x99, 0x94, 0x85, 0x42, 0x0f, 0x25, 0xff, 0x1d, 0xff, 0x02, 0xff, 0x81},
        {0xd8, 0x50, 0xd1, 0x23, 0x12, 0x24, 0x54, 0x6d, 0x54, 0xac, 0x80, 0x15, 0xaa, 0x00, 0xaa, 0x00},
        {0xd9, 0x50, 0xce, 0x2a, 0xac, 0x81, 0x72, 0x50, 0xdc, 0xa8, 0x3a, 0x42, 0xf5, 0x29, 0xeb, 0x24},
        {0x89, 0x7c, 0xaa, 0x67, 0xb9, 0xdb, 0x7b, 0xa4, 0x7a, 0x1f, 0x83, 0x2c, 0xe0, 0xc6, 0x2a, 0xb5},
    };
    make_rom(false);
    rom[0x7fd5] = 0x32;
    rom[0x7fd6] = 0x45;
    memset(rom + 0x4000, 0, 0x1000);
    for (unsigned kind = 0; kind < 4; ++kind) {
        rom[0x4000] = (uint8_t)(kind << 6 | kind << 4 | 11);
        memcpy(rom + 0x4001, packed, sizeof packed);
        CHECK(snes_power(&s, rom, sizeof rom) && s.has_sdd1 && s.battery && s.sram_size == 2048);
        /* fixed DMA of 16 bytes on channel 2 from $C0:4000 to the WRAM port, then on channel 3 undecompressed */
        const uint8_t dma[] = {0x08, 0x80, 0x00, 0x40, 0xc0, 16, 0};
        for (unsigned i = 0; i < sizeof dma; ++i) {
            snes_write(&s, 0x4320 + i, dma[i]);
            snes_write(&s, 0x4330 + i, dma[i]);
        }
        snes_write(&s, 0x4800, 4);
        snes_write(&s, 0x4801, 4);
        snes_write(&s, 0x420b, 0x0c);
        snes_frame(&s);
        CHECK(!memcmp(s.wram, expected[kind], 16));
        CHECK(s.wram[16] == rom[0x4000] && s.wram[31] == rom[0x4000]);
        CHECK(snes_read(&s, 0x4801) == 0 && snes_read(&s, 0x4800) == 4);
    }
    CHECK(snes_read(&s, 0xc00000) == rom[0] && snes_read(&s, 0xc12345) == rom[0x12345]);
    snes_write(&s, 0x4805, 0);              /* $D0 shows the first megabyte too */
    CHECK(snes_read(&s, 0xd12345) == rom[0x12345]);
    snes_write(&s, 0x306001, 0x5a);
    CHECK(snes_read(&s, 0x700001) == 0x5a && snes_read(&s, 0x806001) == 0x5a);

    static uint8_t large[0x600000];         /* over 4 MB: this board only */
    memcpy(large, rom, sizeof rom);
    large[0x500000] = 0xa5;
    CHECK(snes_power(&s, large, sizeof large));
    snes_write(&s, 0x4807, 5);
    CHECK(snes_read(&s, 0xf00000) == 0xa5);
    large[0x7fd5] = 0x20;
    large[0x7fd6] = 0;
    CHECK(!snes_power(&s, large, sizeof large));
    return true;
}

/* DMA waits for the eight-clock grid and gives the CPU back after a whole number of its cycles. */
static bool test_dma_clocks(void)
{
    static const uint8_t setup[] = {0, 0x22, 0, 0, 0x7e, 4, 0};
    static const struct { uint8_t opcode; unsigned phase, clocks; } cases[] = {
        {0xa5, 0, 8 + 48 + 8},  /* on the grid: a full wait; start, channel and four bytes; a CPU cycle of 8 */
        {0xa5, 2, 6 + 48 + 2},
        {0xa5, 4, 4 + 48 + 4},
        {0x60, 0, 8 + 48 + 4},  /* RTS has no operand: its second cycle is 6 */
        {0x60, 2, 6 + 48 + 6},
    };
    for (unsigned c = 0; c < sizeof(cases) / sizeof(*cases); ++c) {
        make_rom(false);
        CHECK(snes_power(&s, rom, sizeof(rom)));
        for (unsigned i = 0; i < sizeof(setup); ++i) snes_write(&s, 0x4300 + i, setup[i]);
        s.clock = 600;
        s.clocks = cases[c].phase;
        rom[0] = cases[c].opcode;
        snes_write(&s, 0x420b, 1);
        while (s.dma_enable) snes_step(&s);
        CHECK(s.clocks == cases[c].phase + cases[c].clocks && s.clock == 600 + cases[c].clocks);
    }

    /* STA $420B with a 16-bit A: the CPU's extra cycle is the write to $420C. */
    make_rom(false);
    memcpy(rom, "\x8d\x0b\x42\x60", 4);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    for (unsigned i = 0; i < sizeof(setup); ++i) snes_write(&s, 0x4300 + i, setup[i]);
    s.cpu.e = false;
    s.cpu.p &= (uint8_t)~0x20;
    s.cpu.a = 1;
    s.clock = 600;
    s.clocks = 0;
    snes_step(&s);
    CHECK(s.clocks == 24 + 12 && s.dma_enable == 1);
    while (s.dma_enable) snes_step(&s);
    CHECK(s.clocks == 36 + 4 + 48 + 4);

    /* A line's HDMA is due at 1104; the CPU sees it at 1110 and finishes that cycle first. */
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.cpu.stopped = true;
    s.dma[0][10] = 2;
    s.hdma_enable = 1;
    s.line = 10;
    s.clock = s.clocks = 1098;
    for (unsigned i = 0; i < 3; ++i) snes_step(&s);
    CHECK(s.clock == 1116 && s.dma[0][10] == 2);
    snes_step(&s);
    CHECK(s.clock == 1116 + 4 + 16 + 4 + 6 && s.dma[0][10] == 1);  /* the grid, the line, a CPU cycle of 6 */
    return true;
}

static bool test_hdma_enabled_in_the_frame(void)
{
    /* Itoi Shigesato no Bass Tsuri No. 1 sets the table's position itself, then enables HDMA. */
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.cpu.stopped = true;
    memcpy(s.wram + 0x200, "\x81\x0f\x00", 3);
    const uint8_t hdma[] = {0, 0, 0, 2, 0x7e, 0, 0, 0, 0, 2, 1};
    for (unsigned i = 0; i < sizeof(hdma); ++i) snes_write(&s, 0x4300 + i, hdma[i]);
    while (s.line < 50) snes_step(&s);
    snes_write(&s, 0x420c, 1);
    snes_frame(&s);
    CHECK(s.ppu.reg[0] == 0x0f);
    return true;
}

/* Steps to VBlank's line and past the clock; returns the position after VBlank's start. */
static unsigned vblank_step(unsigned until)
{
    while (s.line < 225 || (s.line - 225) * 1364 + s.clock < until) snes_step(&s);
    return (s.line - 225) * 1364 + s.clock;
}

static bool test_automatic_pad_read(void)
{
    make_rom(false);
    CHECK(snes_power(&s, rom, sizeof(rom)));
    s.joy[0] = 0x1000;
    snes_write(&s, 0x4200, 1);
    vblank_step(0);
    CHECK(!(snes_read(&s, 0x4212) & 1));
    /* busy for 33 * 128 clocks from a 256-clock boundary at clock 130-385 */
    vblank_step(400);
    CHECK(snes_read(&s, 0x4212) & 1);
    vblank_step(130 + 33 * 128 - 32);
    CHECK(snes_read(&s, 0x4212) & 1);
    vblank_step(385 + 33 * 128);
    CHECK(!(snes_read(&s, 0x4212) & 1));
    CHECK(snes_read(&s, 0x4219) == 0x10);
    CHECK((snes_read(&s, 0x4016) & 1) == 1);  /* the seventeenth bit: a pad, not a mouse */
    snes_write(&s, 0x4016, 1);
    snes_write(&s, 0x4016, 0);
    CHECK((snes_read(&s, 0x4016) & 1) == 0);
    snes_write(&s, 0x4200, 0);
    CHECK(snes_read(&s, 0x4219) == 0x10);     /* the result stays */
    /* turned on after the start: no read this frame; turned off in the middle: cancelled */
    snes_frame(&s);
    vblank_step(1000);
    snes_write(&s, 0x4200, 1);
    CHECK(!(snes_read(&s, 0x4212) & 1));
    snes_frame(&s);
    vblank_step(1000);
    CHECK(snes_read(&s, 0x4212) & 1);
    snes_write(&s, 0x4200, 0);
    snes_write(&s, 0x4200, 1);
    CHECK(!(snes_read(&s, 0x4212) & 1));
    return true;
}

/* Compare the frame scheduler against one bus-timed instruction at a time.
 * The program wakes on each timer IRQ, acknowledges it and exchanges APU data. */
static bool test_frame_scheduler(void)
{
    static snes_machine single;
    make_rom(false);
    const uint8_t loop[] = {
        0x78, 0xcb,              /* SEI, WAI */
        0xad, 0x11, 0x42,        /* LDA $4211 */
        0xad, 0x40, 0x21,        /* LDA $2140 */
        0x8d, 0x41, 0x21,        /* STA $2141 */
        0x80, 0xf4               /* BRA back to WAI */
    };
    memcpy(rom, loop, sizeof loop);
    CHECK(snes_power(&s, rom, sizeof rom));
    snes_write(&s, 0x4200, 0x91);  /* NMI, H timer and automatic pad read */
    s.joy[0] = 0x1010;
    single = s;
    const unsigned dots[] = {0, 129, 271, 335};
    for (unsigned i = 0; i < sizeof dots / sizeof *dots; ++i) {
        snes_write(&s, 0x4207, (uint8_t)dots[i]);
        snes_write(&s, 0x4208, (uint8_t)(dots[i] >> 8));
        snes_write(&single, 0x4207, (uint8_t)dots[i]);
        snes_write(&single, 0x4208, (uint8_t)(dots[i] >> 8));
        snes_frame(&s);
        while (single.frames < s.frames) snes_step(&single);
        CHECK(!memcmp(&s, &single, sizeof s));
    }
    return true;
}

int main(void)
{
    if (!test_maps(false) || !test_maps(true) || !test_dma_hdma() || !test_timing() ||
        !test_bus_span_events() || !test_frame_scheduler() ||
        !test_ppu_latches_and_color() || !test_ppu_tile_rows_and_windows() ||
        !test_line_shortened_under_the_clock() ||
        !test_dsp1_core() || !test_dsp1_board(false) || !test_dsp1_board(true) ||
        !test_dsp1_lorom_sram_boards() || !test_sa1_memory() || !test_sa1_program() ||
        !test_sa1_interrupts() || !test_sa1_timer_wrap() || !test_superfx() || !test_cx4() || !test_sdd1() ||
        !test_dma_clocks() || !test_hdma_enabled_in_the_frame() || !test_automatic_pad_read())
        return 1;
    puts("SNES machine: 23 checks passed");
    return 0;
}
