/* SG-1000 self-checks on a cartridge made here (CI has no games): the
 * memory map and the cartridges' RAM, the VDP's ports and registers, each
 * mode's drawing, sprites (the fifth-sprite flag and number, collisions),
 * the frame interrupt, Pause and the pads; the ColecoVision's memory map,
 * ports, controllers, its NMI and its wait state, on a BIOS made here. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "input_log.h"
#include "sg1000.h"

static uint8_t rom[0xC000];
static Sg s;

static void vdp_reg(unsigned r, uint8_t v) { z80_out(&s.cpu, 0xBF, v), z80_out(&s.cpu, 0xBF, (uint8_t)(0x80 | r)); }
static void vdp_addr(uint16_t a) { z80_out(&s.cpu, 0xBF, (uint8_t)a), z80_out(&s.cpu, 0xBF, (uint8_t)(0x40 | a >> 8)); }
static void vdp_fill(uint16_t a, uint8_t v, unsigned n) { vdp_addr(a); while (n--) z80_out(&s.cpu, 0xBE, v); }
static uint8_t px(unsigned x, unsigned y) { return s.vdp.frame[y * TMS9918_WIDTH + x]; }

static void test_memory(void) {
    for (unsigned i = 0; i < sizeof rom; i++) rom[i] = (uint8_t)(i >> 8);
    sg_init(&s, rom, 0x4000, 0);  /* 16 KB: repeated through $7FFF, nothing above */
    assert(z80_read(&s.cpu, 0x4123) == 0x01 && z80_read(&s.cpu, 0x8000) == 0xFF);
    z80_write(&s.cpu, 0x0100, 0x55);
    assert(z80_read(&s.cpu, 0x0100) == 0x01);               /* ROM is not written */
    z80_write(&s.cpu, 0xC010, 0x5A);
    assert(z80_read(&s.cpu, 0xC410) == 0x5A && z80_read(&s.cpu, 0xFC10) == 0x5A);  /* 1 KB, mirrored */
    sg_init(&s, rom, 0xA000, 0);  /* 40 KB: $8000-$9FFF repeated to $BFFF */
    assert(z80_read(&s.cpu, 0x8100) == 0x81 && z80_read(&s.cpu, 0xA100) == 0x81);
    assert(sg_cart_ram(rom, 0xA000) == SG_RAM_NONE);
    s.cart_kind = SG_RAM_8K_2000;
    z80_write(&s.cpu, 0x2345, 0x77);
    assert(z80_read(&s.cpu, 0x2345) == 0x77 && z80_read(&s.cpu, 0x4345) == 0x43);
    s.cart_kind = SG_RAM_2K_8000;
    z80_write(&s.cpu, 0x8001, 0x66);
    assert(z80_read(&s.cpu, 0x8801) == 0x66 && z80_read(&s.cpu, 0xB801) == 0x66);
}

static void test_vdp_ports(void) {
    sg_init(&s, rom, 0x8000, 0);
    vdp_reg(1, 0xFF);
    assert(s.vdp.reg[1] == 0xFB);                           /* bit 2 is not there */
    vdp_reg(9, 0x12);
    assert(s.vdp.reg[1] == 0x12);                           /* register numbers wrap at 8 */
    vdp_fill(0x1234, 0xAB, 1);
    z80_out(&s.cpu, 0xBE, 0xCD);
    assert(s.vdp.vram[0x1234] == 0xAB && s.vdp.vram[0x1235] == 0xCD);
    z80_out(&s.cpu, 0xBF, 0x34), z80_out(&s.cpu, 0xBF, 0x12);  /* a read address fills the read-ahead */
    assert(z80_in(&s.cpu, 0xBE) == 0xAB && z80_in(&s.cpu, 0xBE) == 0xCD);
    z80_out(&s.cpu, 0xBF, 0x00);                            /* half an address... */
    (void)z80_in(&s.cpu, 0xBF);                             /* ...dropped by a status read */
    vdp_reg(7, 0x34);
    assert(s.vdp.reg[7] == 0x34);
}

/* Graphics I: pattern 1 at $0800 has its left half set, colours $4E;
 * Graphics II: the same through the split tables; text and multicolour. */
static void test_modes(void) {
    sg_init(&s, rom, 0x8000, 0);
    vdp_reg(0, 0), vdp_reg(1, 0x40), vdp_reg(2, 0x0E), vdp_reg(3, 0x80), vdp_reg(4, 0x01), vdp_reg(5, 0x7E), vdp_reg(7, 0x05);
    vdp_fill(0x3800, 1, 1);                                 /* name (0, 0) = pattern 1 */
    vdp_fill(0x0808, 0xF0, 8);
    vdp_fill(0x2000, 0x4E, 1);                              /* patterns 0-7: fg 4, bg 14 */
    vdp_fill(0x3F00, 208, 1);                               /* no sprites */
    tms9918_line(&s.vdp, 0);
    assert(px(0, 0) == 4 && px(4, 0) == 14 && px(8, 0) == 14);
    vdp_fill(0x0809, 0xF8, 1);                              /* every pixel of row 1 (MSVC 19.51 /O2 once set the last one) */
    tms9918_line(&s.vdp, 1);
    for (unsigned x = 0; x < 8; x++) assert(px(x, 1) == (x < 5 ? 4 : 14));
    vdp_fill(0x2000, 0x40, 1);                              /* bg 0: the backdrop */
    tms9918_line(&s.vdp, 0);
    assert(px(4, 0) == 5);
    vdp_reg(1, 0x00);                                       /* blanked: the backdrop */
    tms9918_line(&s.vdp, 0);
    assert(px(0, 0) == 5);

    vdp_reg(0, 0x02), vdp_reg(1, 0x40), vdp_reg(3, 0xFF), vdp_reg(4, 0x03);  /* Graphics II, tables at $0000/$2000 */
    vdp_fill(0x3800 + 8 * 32, 2, 1);                        /* line 64 (the second third): name 2 -> pattern $102 */
    vdp_fill(0x0810, 0x80, 1);
    vdp_fill(0x2810, 0x3C, 1);
    tms9918_line(&s.vdp, 64);
    assert(px(0, 64) == 3 && px(1, 64) == 12);

    vdp_reg(0, 0), vdp_reg(1, 0x50), vdp_reg(4, 0x01), vdp_reg(7, 0xF4);  /* text: 6-pixel columns from x = 6 */
    vdp_fill(0x3800, 1, 2);
    vdp_fill(0x0808, 0xFC, 1);
    tms9918_line(&s.vdp, 0);
    assert(px(5, 0) == 4 && px(6, 0) == 15 && px(11, 0) == 15 && px(12, 0) == 15 && px(250, 0) == 4);

    vdp_reg(1, 0x48), vdp_reg(7, 0x01);                     /* multicolour: 4x4 blocks */
    vdp_fill(0x0808, 0x9A, 1);
    tms9918_line(&s.vdp, 0);
    assert(px(0, 0) == 9 && px(3, 0) == 9 && px(4, 0) == 10);
}

static void sprite(unsigned i, uint8_t y, uint8_t x, uint8_t name, uint8_t colour) {
    vdp_addr((uint16_t)(0x3F00 + i * 4));
    z80_out(&s.cpu, 0xBE, y), z80_out(&s.cpu, 0xBE, x), z80_out(&s.cpu, 0xBE, name), z80_out(&s.cpu, 0xBE, colour);
}

static void test_sprites(void) {
    sg_init(&s, rom, 0x8000, 0);
    vdp_reg(1, 0x40), vdp_reg(2, 0x0E), vdp_reg(3, 0x80), vdp_reg(4, 0x01), vdp_reg(5, 0x7E), vdp_reg(6, 0x00), vdp_reg(7, 0x01);
    vdp_fill(0x0008, 0xFF, 8);                              /* sprite pattern 1: solid */
    for (unsigned i = 0; i < 5; i++) sprite(i, 9, (uint8_t)(i * 20), 1, (uint8_t)(2 + i));  /* first line 10 */
    sprite(5, 208, 0, 0, 0);
    tms9918_line(&s.vdp, 9);
    assert(px(0, 9) == 1 && !(s.vdp.status & 0x40));
    tms9918_line(&s.vdp, 10);
    assert(px(0, 10) == 2 && px(60, 10) == 5 && px(80, 10) == 1);  /* the fifth is not drawn */
    assert((s.vdp.status & 0x5F) == 0x44 && !(s.vdp.status & 0x20));
    assert(z80_in(&s.cpu, 0xBF) == 0x44 && s.vdp.status == 0x04);  /* read: flags cleared, the last sprite looked at */
    sprite(1, 9, 4, 1, 0x80 | 9);                           /* early clock: x = 4 - 32, off the left */
    sprite(2, 9, 4, 1, 0);                                  /* transparent, over sprite 0: still collides */
    tms9918_line(&s.vdp, 10);
    assert(px(4, 10) == 2 && (s.vdp.status & 0x20));
    sprite(0, 0xFF, 100, 1, 6);                             /* Y 255 is line 0 */
    tms9918_line(&s.vdp, 0);
    assert(px(100, 0) == 6 && px(108, 0) == 1);
}

/* IM 1, the frame interrupt enabled; the handler counts at $C000 and the
 * NMI (Pause) at $C001. */
static void test_interrupts_and_pads(void) {
    static const uint8_t prog[] = {0xED, 0x56, 0x3E, 0x60, 0xD3, 0xBF, 0x3E, 0x81, 0xD3, 0xBF, 0xFB, 0x18, 0xFE};
    static const uint8_t irq[] = {0xDB, 0xBF, 0x21, 0x00, 0xC0, 0x34, 0xFB, 0xED, 0x4D};
    static const uint8_t nmi[] = {0x21, 0x01, 0xC0, 0x34, 0xED, 0x45};
    memset(rom, 0, 0x8000);
    memcpy(rom, prog, sizeof prog), memcpy(rom + 0x38, irq, sizeof irq), memcpy(rom + 0x66, nmi, sizeof nmi);
    sg_init(&s, rom, 0x8000, 0);
    for (int i = 0; i < 3; i++) sg_frame(&s, 0, 0);
    assert(s.ram[0] == 3 && s.ram[1] == 0);
    assert(s.cpu.tstates >= 3ull * SG_LINES_NTSC * SG_LINE_TSTATES && s.n_samples >= 735 && s.n_samples <= 736);
    sg_frame(&s, PAD_START, 0), sg_frame(&s, PAD_START, 0);  /* on the press only */
    assert(s.ram[1] == 1 && s.ram[0] == 5);
    s.pad[0] = PAD_UP | PAD_B, s.pad[1] = PAD_DOWN | PAD_RIGHT | PAD_A;
    assert(z80_in(&s.cpu, 0xDC) == (uint8_t)~(0x01 | 0x10 | 0x80) && z80_in(&s.cpu, 0xDD) == (uint8_t)~(0x02 | 0x08));
    z80_out(&s.cpu, 0x7F, 0x9A);                            /* PSG: channel 0 attenuation 10 */
    assert(s.psg.vol[0] == 10);
    sg_init(&s, rom, 0x8000, 1);
    sg_frame(&s, 0, 0);
    assert(s.cpu.tstates >= (uint64_t)SG_LINES_PAL * SG_LINE_TSTATES);
}

/* A BIOS that turns the VDP's interrupt on and waits; its NMI handler counts
 * at $6000 and reads the status (clearing the line) only when $6001 is 0. */
static void test_coleco(void) {
    static uint8_t bios[0x2000];
    static const uint8_t prog[] = {0x31, 0x00, 0x64, 0x3E, 0x20, 0xD3, 0xBF, 0x3E, 0x81, 0xD3, 0xBF, 0x18, 0xFE};
    static const uint8_t nmi[] = {0x21, 0x00, 0x60, 0x34, 0x3A, 0x01, 0x60, 0xB7, 0x20, 0x02, 0xDB, 0xBF, 0xED, 0x45};
    memset(bios, 0, sizeof bios);
    memcpy(bios, prog, sizeof prog), memcpy(bios + 0x66, nmi, sizeof nmi);
    for (unsigned i = 0; i < 0x4000; i++) rom[i] = (uint8_t)(i >> 8 | 0x80);
    rom[0] = 0xAA, rom[1] = 0x55;
    assert(sg_is_coleco(rom, 0x4000, "game.bin") && sg_is_coleco(rom + 2, 2, "GAME.COL") && !sg_is_coleco(rom + 2, 2, "game.sg"));
    assert(sg_init_coleco(&s, rom, 0x8001, bios, sizeof bios, 0) && sg_init_coleco(&s, rom, 0x4000, bios, 0x1000, 0));
    assert(!sg_init_coleco(&s, rom, 0x4000, bios, sizeof bios, 0));
    assert(z80_read(&s.cpu, 0x0000) == 0x31 && z80_read(&s.cpu, 0x3000) == 0xFF);  /* the BIOS, then nothing */
    assert(z80_read(&s.cpu, 0x8100) == 0x81 && z80_read(&s.cpu, 0xC100) == 0xFF);  /* 16 KB, then nothing */
    z80_write(&s.cpu, 0x6010, 0x5A), z80_write(&s.cpu, 0x0010, 0x11), z80_write(&s.cpu, 0x8010, 0x22);
    assert(z80_read(&s.cpu, 0x7C10) == 0x5A && z80_read(&s.cpu, 0x0010) == 0 && z80_read(&s.cpu, 0x8010) == 0x80);
    z80_out(&s.cpu, 0xBF, 0x07), z80_out(&s.cpu, 0xBF, 0x87);  /* the VDP at $A0-$BF */
    assert(s.vdp.reg[7] == 0x07);
    z80_out(&s.cpu, 0xBF, 0x00), z80_out(&s.cpu, 0xBF, 0x40), z80_out(&s.cpu, 0xBE, 0x99);
    assert(s.vdp.vram[0] == 0x99);
    z80_out(&s.cpu, 0xFF, 0x9A);                            /* the PSG at $E0-$FF */
    assert(s.psg.vol[0] == 10);
    s.pad[0] = PAD_UP | PAD_LEFT | PAD_B, s.pad[1] = PAD_START | PAD_A;
    z80_out(&s.cpu, 0xC0, 0);                               /* joysticks */
    assert(z80_in(&s.cpu, 0xFC) == (uint8_t)(0x7F & ~(0x01 | 0x08 | 0x40)) && z80_in(&s.cpu, 0xFF) == 0x7F);
    z80_out(&s.cpu, 0x80, 0);                               /* keypads: 1 and the right button on pad 2 */
    assert(z80_in(&s.cpu, 0xFC) == 0x7F && z80_in(&s.cpu, 0xFF) == 0x3D);
    s.pad[1] = PAD_X | PAD_Y;                               /* 3 and 4 together: their codes ANDed */
    assert(z80_in(&s.cpu, 0xE2) == (0x70 | (0x0C & 0x02)));
    s.cart_kind = SG_RAM_CV_E000;                           /* Lord of the Dungeon's RAM: */
    z80_write(&s.cpu, 0xE012, 0x44), z80_write(&s.cpu, 0xE813, 0x45);
    assert(z80_read(&s.cpu, 0xE812) == 0x44 && z80_read(&s.cpu, 0xE012) == 0xFF);  /* written low, read high */
    assert(z80_read(&s.cpu, 0xE813) == 0x00);
    s.cart_kind = SG_RAM_NONE;
    uint64_t t = s.cpu.tstates;
    z80_step(&s.cpu);                                       /* LD SP,nn: 10 T-states and a wait on its M1 */
    assert(s.cpu.tstates - t == 11);

    sg_reset(&s);
    for (int i = 0; i < 3; i++) sg_frame(&s, 0, 0);
    assert(s.ram[0] == 3);                                  /* one NMI a frame */
    s.ram[1] = 1;                                           /* the handler stops reading the status: */
    for (int i = 0; i < 3; i++) sg_frame(&s, 0, 0);
    assert(s.ram[0] == 4);                                  /* the line stays up, with no new rise */
}

int main(void) {
    test_memory();
    test_vdp_ports();
    test_modes();
    test_sprites();
    test_interrupts_and_pads();
    test_coleco();
    puts("sg_tests: ok");
    return 0;
}
