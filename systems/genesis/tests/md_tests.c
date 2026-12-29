/* Self-checks of the machine (tests/genesis/test_machine.py): a small ROM
 * made here, the 68000 looping on STOP, the checks poking the 68000's
 * bus directly. Covers the version register, work RAM mirrors, Z80 reset,
 * bus request and bank (a Z80 program reads ROM and work RAM through its
 * window and counts its vertical blank interrupts), 3- and 6-button pads,
 * battery RAM, TMSS; the VDP's ports, a DMA, both interrupts and a
 * plane tile and a sprite on screen; save states and the reset button;
 * the PSG's and the YM2612's pitch and level, the release, timer A, the DAC.
 * And the Mega CD: word RAM's two modes and waits, rotation, the drive, its controller, sounds, states.
 * They check this code against the hardware facts in
 * systems/genesis/docs/roadmap.md, not against a console. Prints each failure;
 * exit code 0 when all pass. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input_log.h"
#include "md.h"

static Md m;
static int failed;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failed++; } } while (0)

static unsigned r8(uint32_t a) {
    uint16_t v = m68k_read(&m.cpu, a, 5, a & 1 ? 1 : 2);
    return a & 1 ? v & 0xFF : v >> 8;
}
static unsigned r16(uint32_t a) { return m68k_read(&m.cpu, a, 5, 3); }
static void w8(uint32_t a, unsigned v) { m68k_write(&m.cpu, a, (uint16_t)(v << 8 | v), 5, a & 1 ? 1 : 2); }
static void w16(uint32_t a, unsigned v) { m68k_write(&m.cpu, a, (uint16_t)v, 5, 3); }

static uint8_t rom[0x10000];
static void make_rom(const char *regions, int sram) {
    memset(rom, 0, sizeof rom);
    const uint8_t vec[8] = {0x00, 0xFF, 0xFE, 0x00, 0x00, 0x00, 0x02, 0x00};  /* SSP $FFFE00, PC $200 */
    memcpy(rom, vec, 8);
    memcpy(rom + 0x100, "SEGA GENESIS    ", 16);
    if (sram) memcpy(rom + 0x1B0, "RA\xF8\x20\x00\x20\x00\x01\x00\x20\x3F\xFF", 12);  /* odd bytes $200001-$203FFF */
    memcpy(rom + 0x1F0, regions, strlen(regions));
    static const uint8_t code[] = {
        0x46, 0xFC, 0x20, 0x00,                          /* $200: MOVE.W #$2000,SR (interrupts on) */
        0x4E, 0x72, 0x20, 0x00,                          /* $204: STOP #$2000 */
        0x52, 0x79, 0x00, 0xFF, 0x00, 0x14,              /* ADDQ.W #1,$FF0014: once per interrupt */
        0x60, 0xF4,                                      /* BRA.S $204 */
    }, vint[] = {0x52, 0x79, 0x00, 0xFF, 0x00, 0x10, 0x4E, 0x73},  /* ADDQ.W #1,$FF0010; RTE */
       hint[] = {0x52, 0x79, 0x00, 0xFF, 0x00, 0x12, 0x4E, 0x73};  /* ADDQ.W #1,$FF0012; RTE */
    memcpy(rom + 0x200, code, sizeof code);
    memcpy(rom + 0x300, vint, sizeof vint);
    memcpy(rom + 0x310, hint, sizeof hint);
    rom[0x72] = 0x03, rom[0x73] = 0x10;  /* level 4 autovector: $310 */
    rom[0x7A] = 0x03, rom[0x7B] = 0x00;  /* level 6: $300 */
}
static void load(const char *regions, int sram) {
    char err[64];
    md_free(&m);
    make_rom(regions, sram);
    if (md_load(&m, rom, sizeof rom, err, sizeof err)) { printf("load: %s\n", err); failed++; }
}

static void version(void) {
    load("U  ", 0);
    CHECK(r8(0xA10001) == 0xA0, "version (U) $%02X", r8(0xA10001));
    load("J  ", 0);
    CHECK(r8(0xA10001) == 0x20, "version (J) $%02X", r8(0xA10001));
    load("E  ", 0);
    CHECK(r8(0xA10001) == 0xE0 && m.pal, "version (E) $%02X", r8(0xA10001));
    load("4", 0);  /* the hex form: the Americas */
    CHECK(r8(0xA10001) == 0xA0, "version (4) $%02X", r8(0xA10001));
}

static void ram(void) {
    load("U", 0);
    w16(0xFF1234, 0xBEEF);
    CHECK(r16(0xE01234) == 0xBEEF && r16(0xFF1234) == 0xBEEF, "work RAM mirror $%04X", r16(0xE01234));
    w8(0xFF1235, 0x12);
    CHECK(r16(0xFF1234) == 0xBE12, "work RAM byte write $%04X", r16(0xFF1234));
    CHECK(r16(0x000100) == 0x5345, "ROM \"SE\" $%04X", r16(0x100));
}

static void z80(void) {
    static const uint8_t prog[] = {
        0x31, 0x00, 0x20,              /* LD SP,$2000 */
        0xED, 0x56,                    /* IM 1 */
        0x3A, 0x00, 0x81,              /* LD A,($8100): ROM $000100 through bank 0 */
        0x32, 0x00, 0x10,              /* LD ($1000),A */
        0x21, 0x00, 0x60,              /* LD HL,$6000 */
        0x36, 0x00,                    /* bank bits, low first: $1FE = $FF0000 >> 15 */
        0x36, 0x01, 0x36, 0x01, 0x36, 0x01, 0x36, 0x01, 0x36, 0x01, 0x36, 0x01, 0x36, 0x01, 0x36, 0x01,
        0x3A, 0x00, 0x80,              /* LD A,($8000): work RAM $FF0000 */
        0x32, 0x02, 0x10,              /* LD ($1002),A */
        0xFB,                          /* EI */
        0x18, 0xFE,                    /* JR $ */
    };
    /* $38: INC ($1001), wait out the INT pulse (DJNZ 256 times), EI, RETI */
    static const uint8_t isr[] = {0x21, 0x01, 0x10, 0x34, 0x06, 0x00, 0x10, 0xFE, 0xFB, 0xED, 0x4D};
    load("U", 0);
    w8(0xFF0000, 0x5A);
    CHECK(r16(0xA11100) & 0x100, "bus request reads granted at power-on");
    w16(0xA11100, 0x100);                 /* request the bus; the Z80 is still in reset */
    for (unsigned i = 0; i < sizeof prog; i++) w8(0xA00000 + i, prog[i]);
    for (unsigned i = 0; i < sizeof isr; i++) w8(0xA00038 + i, isr[i]);
    CHECK(r8(0xA00005) == 0x3A && r8(0xA02005) == 0x3A, "Z80 RAM and its mirror");
    w16(0xA11200, 0x100);                 /* out of reset */
    CHECK(!(r16(0xA11100) & 0x100), "bus request not granted");
    w16(0xA11100, 0);                     /* the Z80 runs */
    CHECK(r16(0xA11100) & 0x100, "the Z80 runs but its bus reads granted");
    w8(0xA01000, 0xEE);                   /* without the bus: dropped */
    for (int f = 0; f < 3; f++) md_run_frame(&m);
    w16(0xA11100, 0x100);
    CHECK(r8(0xA01000) == 'S', "Z80 read of ROM through its window: $%02X", r8(0xA01000));
    CHECK(r8(0xA01002) == 0x5A, "Z80 read of work RAM through bank $1FE: $%02X", r8(0xA01002));
    CHECK(m.z80_bank == 0x1FE, "bank $%03X", m.z80_bank);
    CHECK(r8(0xA01001) == 3, "vertical blank interrupts in 3 frames: %u", r8(0xA01001));
    w16(0xA11200, 0);                     /* reset: the Z80 starts over */
    CHECK(m.z80.pc == 0 && m.z80.sp == 0xFFFF, "Z80 reset");
}

static void pads(void) {
    load("U", 0);
    m.pad[0] = PAD_B | PAD_UP | PAD_START;
    w8(0xA10009, 0x40);                    /* TH an output */
    w8(0xA10003, 0x40);
    CHECK((r8(0xA10003) & 0x7F) == 0x6E, "TH 1: ?1CBRLDU $%02X", r8(0xA10003));
    w8(0xA10003, 0x00);
    CHECK((r8(0xA10003) & 0x7F) == 0x12, "TH 0: ?0SA00DU $%02X", r8(0xA10003));
    CHECK((r8(0xA10005) & 0x3F) == 0x3F, "pad 2 idle $%02X", r8(0xA10005));
    w8(0xA10003, 0x40);
    m.pad6[0] = 1;
    m.pad[0] = PAD_X | PAD_A;              /* Y and C */
    md_run_frame(&m);                      /* longer than the 6-button timeout */
    static const uint8_t want[] = {0x33, 0x5F, 0x33, 0x5F, 0x30, 0x5D, 0x3F, 0x5F, 0x33, 0x5F};
    for (int i = 0; i < 10; i++) {         /* from TH 1: the mark on the third 0, X Y Z on the 1 after it, then over */
        w8(0xA10003, i & 1 ? 0x40 : 0x00);
        CHECK((r8(0xA10003) & 0x7F) == want[i], "6-button step %d: $%02X, want $%02X", i, r8(0xA10003) & 0x7F, want[i]);
    }
    for (int i = 0; i < 20; i++) {  /* continuous polling must never repeat the ID or extra buttons */
        w8(0xA10003, i & 1 ? 0x40 : 0x00);
        CHECK((r8(0xA10003) & 0x7F) == (i & 1 ? 0x5F : 0x33), "handshake repeated at step %d", i);
    }
    md_run_frame(&m);
    for (int i = 0; i < 6; i++) {
        w8(0xA10003, i & 1 ? 0x40 : 0x00);
        CHECK((r8(0xA10003) & 0x7F) == want[i], "handshake did not restart after timeout, step %d", i);
    }
}

static void sram(void) {
    load("U", 1);
    CHECK(m.sram && m.sram_start == 0x200000, "battery RAM from the header");
    w8(0x200001, 0x42);
    CHECK(r8(0x200001) == 0x42, "battery RAM write $%02X", r8(0x200001));
    w8(0xA130F1, 2);                       /* write protect */
    w8(0x200001, 0x43);
    CHECK(r8(0x200001) == 0x42, "battery RAM protected");
}

/* ---- serial EEPROM (I2C), driven bit by bit as the games do ---- */
typedef struct { uint32_t sda_out, scl, sda_in; unsigned sda_out_bit, scl_bit, sda_in_bit; } Wiring;
static Wiring wire;
static uint8_t latch[2];  /* what the game last wrote to $200000 / $200001 */
static void lines(int scl, int sda) {
    latch[wire.scl & 1] = (uint8_t)((latch[wire.scl & 1] & ~(1u << wire.scl_bit)) | (unsigned)scl << wire.scl_bit);
    latch[wire.sda_out & 1] = (uint8_t)((latch[wire.sda_out & 1] & ~(1u << wire.sda_out_bit)) | (unsigned)sda << wire.sda_out_bit);
    if (!(wire.scl & 1)) w8(wire.scl, latch[0]);
    w8(wire.sda_out, latch[1]);
}
static int sda_in(void) { return r8(wire.sda_in) >> wire.sda_in_bit & 1; }
static void i2c_start(void) { lines(1, 1); lines(1, 0); lines(0, 0); }
static void i2c_stop(void) { lines(0, 0); lines(1, 0); lines(1, 1); }
static int i2c_send(unsigned byte) {  /* returns the chip's ack (1: acked) */
    for (int i = 7; i >= 0; i--) { int b = byte >> i & 1; lines(0, b); lines(1, b); lines(0, b); }
    lines(0, 1); lines(1, 1);
    int ack = !sda_in();
    lines(0, 1);
    return ack;
}
static unsigned i2c_recv(int ack) {
    unsigned v = 0;
    lines(0, 1);
    for (int i = 0; i < 8; i++) { lines(1, 1); v = v << 1 | (unsigned)sda_in(); lines(0, 1); }
    lines(0, !ack); lines(1, !ack); lines(0, !ack);
    return v;
}
static void load_eeprom(const char *code, int flag) {
    char err[64];
    md_free(&m);
    make_rom("U", 0);
    memcpy(rom + 0x180, code, 14);
    if (flag) memcpy(rom + 0x1B0, "RA\xE8\x40\x00\x20\x00\x01\x00\x20\x00\x01", 12);
    if (md_load(&m, rom, sizeof rom, err, sizeof err)) { printf("load: %s\n", err); failed++; }
    latch[0] = latch[1] = 0xFF;
}

/* Triple Play 96 / Gold: a dump with its byte pairs swapped, and the third megabyte at $300000 */
static void triple_play(void) {
    char err[64];
    uint8_t *big = calloc(1, 0x400000);
    if (!big) { printf("out of memory\n"); failed++; return; }
    memcpy(big + 0x100, "SEGA GENESIS    ", 16);
    memcpy(big + 0x180, "GM T-172026-04", 14);
    memcpy(big + 0x1B0, "RA\xF8\x20\x00\x20\x00\x01\x00\x20\xFF\xFF", 12);
    big[0x100000] = 0x12, big[0x100001] = 0x34;
    big[0x200000] = 0xAB, big[0x200001] = 0xCD;
    for (uint32_t i = 0; i < 0x400000; i += 2) { uint8_t t = big[i]; big[i] = big[i + 1], big[i + 1] = t; }
    md_free(&m);
    if (md_load(&m, big, 0x400000, err, sizeof err)) { printf("load: %s\n", err); failed++; }
    free(big);
    CHECK(r16(0x000100) == 0x5345, "swapped dump: \"SE\" at $100, $%04X", r16(0x100));
    CHECK(r16(0x100000) == 0x1234, "second megabyte $%04X", r16(0x100000));
    CHECK(r16(0x300000) == 0xABCD, "third megabyte at $300000: $%04X", r16(0x300000));
    CHECK(m.sram && m.sram_start == 0x200000, "battery RAM at $200000");
}

static void eeprom(void) {
    /* Sega's wiring (Evander Holyfield's Boxing): $200001 bit 0 SDA, bit 1 SCL; a 24C01 in mode 1
       (the first byte is the 7-bit address and the read bit, no device select) */
    wire = (Wiring){0x200001, 0x200001, 0x200001, 0, 1, 0};
    load_eeprom("GM MK-1215 -00", 1);
    CHECK(!m.sram && m.eeprom.size == 128, "Evander: a 24C01, not battery RAM (size %u)", m.eeprom.size);
    i2c_start();
    CHECK(i2c_send(0x10 << 1), "mode 1: address acked");
    CHECK(i2c_send(0x5A) && i2c_send(0xA5), "mode 1: data acked");
    i2c_stop();
    i2c_start(); i2c_send(0x10 << 1 | 1);
    unsigned a = i2c_recv(1), b = i2c_recv(0);
    i2c_stop();
    CHECK(a == 0x5A && b == 0xA5, "mode 1 read back %02X %02X", a, b);
    /* a page of 4 bytes: the fifth write wraps to the page's start */
    i2c_start(); i2c_send(0x20 << 1);
    for (unsigned i = 0; i < 5; i++) i2c_send(i + 1);
    i2c_stop();
    CHECK(m.eeprom.mem[0x20] == 5 && m.eeprom.mem[0x21] == 2 && m.eeprom.mem[0x24] != 5, "page wrap: %u %u",
          m.eeprom.mem[0x20], m.eeprom.mem[0x21]);
    /* an unknown game with the header's EEPROM flag: Sega's wiring */
    load_eeprom("GM T-99999 -00", 1);
    CHECK(m.eeprom.size == 128, "flagged, unknown: a 24C01 on Sega's wiring");

    /* Acclaim's (NBA Jam TE): SCL $200000 bit 0, SDA $200001 bit 0; a 24C04, device select, then a random read */
    wire = (Wiring){0x200001, 0x200000, 0x200001, 0, 0, 0};
    load_eeprom("GM T-81406 -00", 0);
    CHECK(m.eeprom.size == 512, "NBA Jam TE: a 24C04 (size %u)", m.eeprom.size);
    i2c_start();
    CHECK(i2c_send(0xA2) && i2c_send(0x33) && i2c_send(0x77), "24C04: block 1, address $33, data");
    i2c_stop();
    CHECK(m.eeprom.mem[0x133] == 0x77, "24C04 write at $133");
    i2c_start(); i2c_send(0xA2); i2c_send(0x33);   /* the address, then a restart to read */
    i2c_start(); i2c_send(0xA3);
    a = i2c_recv(0);
    i2c_stop();
    CHECK(a == 0x77, "24C04 random read %02X", a);
    i2c_start();
    CHECK(!i2c_send(0x50), "not $Ax: no ack");
    i2c_stop();

    /* College Slam: the same wiring, a 24C65: two address bytes */
    load_eeprom("GM T-81576 -00", 1);
    CHECK(m.eeprom.size == 8192, "College Slam: a 24C65 (size %u)", m.eeprom.size);
    i2c_start(); i2c_send(0xA0); i2c_send(0x12); i2c_send(0x34); i2c_send(0x99); i2c_stop();
    CHECK(m.eeprom.mem[0x1234] == 0x99, "24C65 write at $1234");

    /* EA's (NHLPA Hockey 93, no header flag): $200001 bit 7 SDA, bit 6 SCL */
    wire = (Wiring){0x200001, 0x200001, 0x200001, 7, 6, 7};
    load_eeprom("GM T-50396 -00", 0);
    CHECK(m.eeprom.size == 128, "NHLPA 93: a 24C01");
    i2c_start(); i2c_send(0xA0); i2c_send(0x05); i2c_send(0x66); i2c_stop();
    i2c_start(); i2c_send(0xA0); i2c_send(0x05); i2c_start(); i2c_send(0xA1);
    a = i2c_recv(0);
    i2c_stop();
    CHECK(a == 0x66, "EA wiring read back %02X", a);

    wire = (Wiring){0x300001, 0x300001, 0x380001, 0, 1, 7};
    load_eeprom("GM T-120096-00", 0);
    CHECK(m.eeprom.size == 2048, "Micro Machines 2: a 24C16");
    w16(0x340000, 0x0001);
    CHECK(!m.eeprom.line_scl && m.eeprom.line_sda, "Codemasters word write and mirror");
    i2c_start(); i2c_send(0xA6); i2c_send(0x33); i2c_send(0x42); i2c_stop();
    i2c_start(); i2c_send(0xA6); i2c_send(0x33); i2c_start(); i2c_send(0xA7);
    a = i2c_recv(0);
    i2c_stop();
    CHECK(a == 0x42 && m.eeprom.mem[0x333] == 0x42, "Codemasters 24C16 read back %02X", a);

    load("U", 0);
    CHECK(!m.eeprom.size, "no EEPROM without the flag or a listed game");
}

static void tmss(void) {
    load("U", 0);
    w16(0xC00004, 0x8104);
    CHECK(!m.tmss_locked && m.vdp_writes == 1, "VDP locked on a console without TMSS");
    load("U", 0);
    m.io[0] |= 1;                          /* a console with TMSS */
    w16(0xC00004, 0x8104);
    CHECK(m.tmss_locked && m.cpu.halted && !m.vdp_writes, "VDP not locked before \"SEGA\"");
    load("U", 0);
    m.io[0] |= 1;
    w16(0xA14000, 0x5345), w16(0xA14002, 0x4741);
    w16(0xC00004, 0x8104);
    CHECK(!m.tmss_locked && m.vdp_writes == 1, "VDP locked after \"SEGA\"");
}

/* A command word pair: target (1 VRAM, 3 CRAM, 5 VSRAM write; 0 VRAM read) and address; dma: CD5. */
static void cmd(unsigned code, unsigned a, int dma) {
    w16(0xC00004, (code & 3) << 14 | (a & 0x3FFF));
    w16(0xC00004, (code & 0x3C) << 2 | (dma ? 0x80 : 0) | a >> 14);
}

static void sprite_cache(void) {
    load("U", 0);
    w16(0xC00004, 0x8104);
    w16(0xC00004, 0x8578);
    cmd(1, 0xF000, 0);
    w16(0xC00000, 0x0180);
    m.cpu.cycles += 100;
    (void)vdp_port_read(&m, 4);
    CHECK(m.vdp.sat_cache[0] == 1 && m.vdp.sat_cache[1] == 0x80,
          "VRAM port updates the cached sprite Y");
    w16(0xC00004, 0x8570);
    CHECK(m.vdp.vram[0xE001] == 0 && m.vdp.sat_cache[1] == 0x80,
          "changing the sprite table base preserves cached Y");
    cmd(1, 0xE004, 0);
    w16(0xC00000, 0x5555);
    m.cpu.cycles += 100;
    (void)vdp_port_read(&m, 4);
    CHECK(m.vdp.sat_cache[1] == 0x80, "sprite pattern data is not cached");
}

static void cram_write_dot(void) {
    load("U", 0);
    m.vdp.reg[1] = 0x44;
    m.vdp.code = 3;
    m.vdp.addr = 2;  /* write palette entry 1 while the backdrop uses entry 0 */
    m.cpu.cycles = 50;
    vdp_port_write(&m, 0, 0x0004, md_now(&m));
    vdp_finish_line(&m, MD_LINE_CLOCKS);
    CHECK(m.vdp.fb[10] == 0 && m.vdp.fb[11] == 0x570000 && m.vdp.fb[12] == 0,
          "CRAM write drives one visible dot at the FIFO slot");
}

static void dma_copy_slots(void) {
    load("U", 0);
    w16(0xC00004, 0x8114);
    w16(0xC00004, 0x8C81);
    w16(0xC00004, 0x8F01);
    w16(0xC00004, 0x9301);
    w16(0xC00004, 0x9400);
    w16(0xC00004, 0x9570);
    w16(0xC00004, 0x9600);
    w16(0xC00004, 0x97C0);
    m.vdp.vram[0x71] = 0x5C;
    m.cpu.cycles = 57;  /* master clock 399, before the H40 refresh at slot 26 */
    cmd(1, 0x200, 1);
    CHECK(m.vdp.copy_next == 400 && m.vdp.vram[0x201] == 0, "VRAM copy begins at the next blank slot");
    m.cpu.cycles = 58;
    CHECK((vdp_port_read(&m, 4) & 2) && m.vdp.copy_next == 432 && m.vdp.vram[0x201] == 0,
          "VRAM copy latches its source and skips refresh");
    m.vdp.vram[0x71] = 0xFF;
    m.cpu.cycles = 62;
    CHECK(!(vdp_port_read(&m, 4) & 2) && m.vdp.vram[0x201] == 0x5C && m.vdp.addr == 0x201,
          "VRAM copy writes the latched byte and releases the DMA flag");
}

static void vram_byte_slots(void) {
    load("U", 0);
    m.vdp.reg[1] = 0x44;
    for (unsigned addr = 0; addr < 2; addr++) {
        m.vdp.code = 1;
        m.vdp.addr = (uint16_t)addr;
        m.vdp.vram[0] = m.vdp.vram[1] = 0;
        vdp_port_write(&m, 0, 0x1234, md_now(&m));
        unsigned o = (m.vdp.fifo_w - 1) & 3;
        m.cpu.cycles = (m.vdp.fifo[o].low_at + 6) / 7;
        (void)vdp_port_read(&m, 4);
        CHECK(m.vdp.vram[addr ^ 1] == 0x34 && m.vdp.vram[addr] == 0 &&
              m.vdp.fifo_n == 1, "low byte reaches VRAM first at address %u", addr);
        m.cpu.cycles = (m.vdp.fifo[o].done + 6) / 7;
        (void)vdp_port_read(&m, 4);
        CHECK(m.vdp.vram[addr] == 0x12 && !m.vdp.fifo_n, "high byte drains FIFO at address %u", addr);
    }
}

static void vdp(void) {
    load("U", 0);
    static const unsigned regs[] = {0x8004, 0x8114, 0x8230, 0x8407, 0x8578, 0x8C81, 0x8D3F, 0x8F02, 0x9000};
    for (unsigned i = 0; i < sizeof regs / sizeof *regs; i++) w16(0xC00004, regs[i]);
    cmd(1, 0x0000, 0);
    w16(0xC00000, 0x1234), w16(0xC00000, 0x5678);
    cmd(0, 0x0000, 0);
    CHECK(r16(0xC00000) == 0x1234 && r16(0xC00000) == 0x5678, "VRAM through the data port, increment 2");
    cmd(1, 0x0000, 0), w16(0xC00000, 0), w16(0xC00000, 0);  /* tile 0 blank again: the empty cells show it */
    cmd(3, 0x0022, 0);
    w16(0xC00000, 0xFFFF);
    uint64_t t = m.cpu.cycles;
    m.cpu.cycles += 1000, (void)r16(0xC00004), m.cpu.cycles = t;  /* the FIFO writes it at its slot: look past it */
    CHECK(m.vdp.cram[0x11] == 0x0EEE, "CRAM keeps 9 bits: $%04X", m.vdp.cram[0x11]);
    /* DMA: 16 words of $11 from work RAM to tile 1 */
    for (int i = 0; i < 32; i++) w8(0xFF0100 + (unsigned)i, 0x11);
    static const unsigned dma[] = {0x9310, 0x9400, 0x9580, 0x9680, 0x977F};  /* 16 words from $FF0100 */
    for (unsigned i = 0; i < 5; i++) w16(0xC00004, dma[i]);
    uint64_t before = m.cpu.cycles;
    cmd(1, 0x0020, 1);
    CHECK(m.cpu.cycles > before, "the 68000 waits for DMA source reads");
    cmd(0, 0x0020, 0);
    CHECK(r16(0xC00000) == 0x1111, "DMA to VRAM through the FIFO");
    CHECK(m.vdp.vram[0x3F] == 0x11 && m.vdp.vram[0x40] == 0, "DMA ends at the programmed length");
    /* the picture: plane A cell (0,0) = tile 1 in red; sprite 0 = tile 1, palette 1 (green), at (16, 16) */
    cmd(3, 0x0002, 0), w16(0xC00000, 0x000E);
    cmd(3, 0x0022, 0), w16(0xC00000, 0x00E0);
    cmd(1, 0xC000, 0), w16(0xC00000, 0x0001);
    cmd(1, 0xF000, 0);
    w16(0xC00000, 0x0090), w16(0xC00000, 0x0000), w16(0xC00000, 0x2001), w16(0xC00000, 0x0090);
    w16(0xC00004, 0x8174);                 /* display, VINT, DMA on */
    w16(0xC00004, 0x8014), w16(0xC00004, 0x8A00);  /* HINT every line */
    md_run_frame(&m);
    md_run_frame(&m);
    const uint32_t *f = m.vdp.frame;
    CHECK(m.vdp.frame_w == 320 && m.vdp.frame_h == 224, "H40 V28 frame %dx%d", m.vdp.frame_w, m.vdp.frame_h);
    CHECK(f[0] == 0xFF0000 && f[7 * 320 + 7] == 0xFF0000, "plane A tile: $%06X", f[0]);
    CHECK(f[8] == 0 && f[8 * 320] == 0, "plane A beside the tile: $%06X", f[8]);
    CHECK(f[16 * 320 + 16] == 0x00FF00 && f[23 * 320 + 23] == 0x00FF00 && f[24 * 320 + 24] == 0, "sprite: $%06X",
          f[16 * 320 + 16]);
    CHECK(r16(0xFF0010) == 2, "vertical interrupts in 2 frames: %u", r16(0xFF0010));
    CHECK(r16(0xFF0012) == 2 * 225, "horizontal interrupts in 2 frames: %u", r16(0xFF0012));
    /* one wake per interrupt but at line 224, where H and V come together in this line-step model */
    CHECK(r16(0xFF0014) == 2 * 225, "STOP resumed after the interrupt: %u", r16(0xFF0014));
    CHECK((r16(0xC00004) & 0x0201) == 0x0200, "status: FIFO empty, NTSC $%04X", r16(0xC00004));
}

static void midline_vdp(const char *path) {
    for (int wide = 0; wide <= 1; wide++) {
        load("U", 0);
        m.vdp.reg[1] = 0x44;
        m.vdp.reg[7] = 1;
        m.vdp.reg[12] = (uint8_t)wide;
        m.vdp.cram[1] = 0x000E;
        m.vdp.cram[2] = 0x0E00;
        /* Queue a CRAM write, then change the backdrop register before the
         * end of the line. The palette changes at the FIFO slot, not the CPU write. */
        m.cpu.cycles = 140;  /* master clock 980 */
        cmd(3, 2, 0);
        w16(0xC00000, 0x00E0);
        unsigned slot = wide ? 1056 : 1000;
        CHECK(m.vdp.fifo[0].done == slot, "CRAM FIFO deadline");
        m.cpu.cycles = 240;  /* master clock 1680 */
        w16(0xC00004, 0x8702);
        if (wide) CHECK(md_state_save(&m, path) == 0, "save during a partially drawn scanline");
        vdp_finish_line(&m, MD_LINE_CLOCKS);
        unsigned palette = wide ? 107 : 75;
        unsigned backdrop = wide ? 185 : 143;
        const uint32_t *p = m.vdp.fb;
        CHECK(p[0] == 0xFF0000 && p[palette - 1] == 0xFF0000, "red prefix in H%d", wide ? 40 : 32);
        CHECK(p[palette] == 0x00FF00 && p[backdrop - 1] == 0x00FF00, "green after FIFO commit");
        CHECK(p[backdrop] == 0x0000FF && p[(wide ? 320 : 256) - 1] == 0x0000FF, "blue after R7 write");
        if (wide) {
            uint32_t expected[320];
            memcpy(expected, p, sizeof expected);
            char err[128] = "";
            CHECK(md_state_load(&m, path, err, sizeof err) == 0, "load partial scanline: %s", err);
            vdp_finish_line(&m, MD_LINE_CLOCKS);
            CHECK(!memcmp(p, expected, sizeof expected), "partial scanline resumes pixel for pixel");
        }
    }

    load("U", 0);
    m.vdp.reg[1] = 0x44;
    m.vdp.reg[2] = 0x30;
    m.vdp.reg[4] = 7;
    m.vdp.reg[11] = 4;
    m.vdp.reg[12] = 1;
    m.vdp.cram[1] = 0x000E;
    m.vdp.cram[2] = 0x0E00;
    memset(m.vdp.vram + 32, 0x11, 32);
    memset(m.vdp.vram + 64, 0x22, 32);
    for (unsigned cell = 0; cell < 32; cell++) {
        m.vdp.vram[0xC001 + cell * 2] = 1;
        m.vdp.vram[0xC041 + cell * 2] = 2;
    }
    m.cpu.cycles = 180;  /* VSRAM commits at 1312, during column 8 */
    cmd(5, 18 * 2, 0);
    w16(0xC00000, 8);
    cmd(5, 16 * 2, 0);
    w16(0xC00000, 8);
    vdp_finish_line(&m, MD_LINE_CLOCKS);
    CHECK(m.vdp.fb[128] == 0xFF0000 && m.vdp.fb[143] == 0xFF0000, "fetched column keeps its scroll");
    CHECK(m.vdp.fb[144] == 0x0000FF && m.vdp.fb[159] == 0x0000FF, "next column sees new VSRAM");
    CHECK(m.vdp.fb[160] == 0xFF0000, "independent VSRAM columns");
}

/* n sample frames from now; their left channel in buf */
static float snd[SND_BUF];
static int sound_run(int n) {
    static float buf[2 * SND_BUF];
    snd_take(&m.snd, buf, SND_BUF);
    snd_run(&m, m.snd.next + (uint64_t)(n - 1) * SND_SAMPLE_CLOCKS);
    n = snd_take(&m.snd, buf, SND_BUF);
    for (int i = 0; i < n; i++) snd[i] = buf[2 * i];
    return n;
}
/* Hz from the first to the last rising zero crossing */
static double pitch(int n) {
    int first = -1, last = -1, count = 0;
    for (int i = 1; i < n; i++)
        if (snd[i - 1] < 0 && snd[i] >= 0) {
            if (first < 0) first = i;
            last = i, count++;
        }
    return count > 1 ? (count - 1) * (double)md_sample_rate(&m) / (last - first) : 0;
}
static float peak(int n) {
    float p = 0;
    for (int i = 0; i < n; i++) p = snd[i] > p ? snd[i] : -snd[i] > p ? -snd[i] : p;
    return p;
}
#define YM_GOLDEN 0xE3A858F1u  /* core/audio/opn.c and fm.c as ymfm: the PM table, the LFO counter, the key latch, low envelope rates */
static void ym(unsigned reg, unsigned v) { w8(0xA04000, reg), w8(0xA04001, v); }

static void ym_ssg_eg(void) {
    load("U", 0);
    Opn *y = &m.snd.ym;
    FmOp *op = y->ch[0].op;
    opn_write(y, 0, 0x90, 0x0B);  /* hold at maximum volume */
    op->key = op->keyed = 1;
    op->state = FM_SUSTAIN;
    op->sr = 31;
    op->att = 0x1FF;
    fm_eg_step(op, 0, 0, 1);
    CHECK(op->att == 0x21F, "SSG-EG sustain advances at four times the rate");
    fm_eg_step(op, 0, 1, 0);
    CHECK(op->att == 0x200 && (op->ssg & 16), "SSG-EG hold-high clamps and inverts");
    op->phase = 0x40000;
    CHECK(fm_op_out(op, 0, 0) > 8000, "SSG-EG inversion applies to output");
    fm_key(op, 0);
    fm_eg_step(op, 0, 1, 0);
    CHECK(op->state == FM_RELEASE && op->att == 0 && !(op->ssg & 16),
          "SSG-EG releases from the current effective volume");
    opn_write(y, 0, 0x90, 0x0A);  /* alternating repeat */
    op->state = FM_DECAY;
    op->att = 0x200;
    op->ar = 31;
    fm_eg_step(op, 0, 1, 0);
    CHECK(op->state == FM_ATTACK && op->att == 0 && (op->ssg & 16) && op->phase == 0x40000,
          "SSG-EG alternating repeat restarts attack and keeps phase");
}

static void ym_csm(void) {
    load("U", 0);
    Opn *y = &m.snd.ym;
    FmOp *ch3 = y->ch[2].op;
    int out[6];
    opn_write(y, 0, 0x28, 0x12);  /* manually hold channel 3 operator 1 */
    opn_write(y, 0, 0x24, 0xFF);
    opn_write(y, 0, 0x25, 2);  /* overflow in two samples */
    opn_write(y, 0, 0x27, 0x85);
    opn_sample(y, out, 8191, 0x3f);
    CHECK(ch3[0].keyed && !ch3[1].keyed, "CSM key inactive before Timer A overflow");
    opn_sample(y, out, 8191, 0x3f);
    CHECK((y->status & 1) && ch3[0].keyed && ch3[1].keyed && ch3[2].keyed && ch3[3].keyed,
          "Timer A keys every channel 3 operator in CSM mode");
    opn_sample(y, out, 8191, 0x3f);
    CHECK(ch3[0].keyed && !ch3[1].keyed && !ch3[2].keyed && !ch3[3].keyed,
          "CSM pulse releases without clearing the manual key");
}

static void ym_busy(void) {
    load("U", 0);
    ym_write(&m, 100, 0, 0x22);
    CHECK(ym_read(&m, 100) == 0, "YM2612 address write idle");
    ym_write(&m, 107, 1, 0);
    CHECK(ym_read(&m, 107) == 0x80, "YM2612 data write busy");
    CHECK(ym_read(&m, 1450) == 0x80, "YM2612 busy through clock 1343");
    CHECK(ym_read(&m, 1451) == 0, "YM2612 idle at clock 1344");
    ym_write(&m, 1451, 2, 0x22);
    ym_write(&m, 1451, 3, 0);
    CHECK(ym_read(&m, 1451) == 0, "YM2612 ignores upper port mode data");
    ym_write(&m, 1451, 2, 0x30);
    ym_write(&m, 1451, 3, 0);
    CHECK(ym_read(&m, 1451) == 0x80, "YM2612 upper FM data write busy");
}

static void sound(void) {
    load("U", 0);
    w8(0xC00011, 0x80), w8(0xC00011, 0x10), w8(0xC00011, 0x90);  /* PSG tone 0: period $100, loudest */
    int n = sound_run(4000);
    double f = pitch(n), want = 53693175.0 / 15 / 32 / 256;
    CHECK(n == 4000 && f > want - 0.5 && f < want + 0.5, "PSG tone: %.2f Hz, want %.2f", f, want);
    w8(0xC00011, 0x9F);                    /* off */
    w16(0xA11100, 0x100), w16(0xA11200, 0x100);  /* the Z80's bus, for the YM2612 */
    ym(0xB0, 0x07), ym(0xB4, 0xC0);        /* channel 1: algorithm 7, both sides */
    ym(0x30, 0x01), ym(0x40, 0x00), ym(0x50, 0x1F), ym(0x60, 0), ym(0x70, 0), ym(0x80, 0x0F);  /* S1 alone */
    ym(0x44, 0x7F), ym(0x48, 0x7F), ym(0x4C, 0x7F);
    ym(0xA4, 4 << 3 | 1000 >> 8), ym(0xA0, 1000 & 0xFF);  /* block 4, F-number 1000 */
    ym(0x28, 0x10);                        /* key on S1 */
    n = sound_run(4000);
    want = 1000 * 8 * md_sample_rate(&m) / 1048576.0;
    f = pitch(n);
    CHECK(f > want - 0.5 && f < want + 0.5, "YM2612 sine: %.2f Hz, want %.2f", f, want);
    CHECK(peak(n) > 0.3f && peak(n) < 0.35f, "YM2612 sine at full: peak %.3f", peak(n));
    ym(0x28, 0x00);                        /* key off: release rate 15 */
    sound_run(1000);                       /* 1023 / 8 every third sample: about 400 samples */
    sound_run(1000);
    CHECK(peak(1000) < 0.0025f && m.snd.ym.ch[0].op[0].att == 0x3FF, "YM2612 release: peak %.4f", peak(1000));
    ym(0x24, 924 >> 2), ym(0x25, 924 & 3), ym(0x27, 0x05);  /* timer A: 100 samples, flag on */
    uint64_t t = m.snd.next;
    CHECK(ym_read(&m, t + 98 * SND_SAMPLE_CLOCKS) == 0, "timer A early");
    CHECK(ym_read(&m, t + 99 * SND_SAMPLE_CLOCKS) == 1, "timer A after 100 samples");
    CHECK((r8(0xA04000) & 3) == 1, "YM2612 status through the 68000's window");
    ym(0x27, 0x15);
    CHECK(r8(0xA04000) == 0x80, "timer A flag reset, YM2612 busy");
    ym(0x2B, 0x80), ym(0x2A, 0xFF);       /* DAC on channel 6 */
    sound_run(10);
    CHECK(snd[9] > 0.3f, "DAC $FF: %.3f", snd[9]);
}

static void ym_ladder(void) {
    load("U", 0);
    ym(0x2B, 0x80);
    ym(0x2A, 0x7F);
    ym(0x2C, 0x08);  /* -1 after setting the low bit */
    sound_run(1);
    float below = snd[0];
    ym(0x2A, 0x80);
    ym(0x2C, 0x00);  /* zero */
    sound_run(1);
    CHECK(below < -0.0028f && below > -0.0031f &&
          snd[0] > -0.0023f && snd[0] < -0.0020f,
          "YM2612 DAC discontinuity: %.5f to %.5f", below, snd[0]);
}

/* A state saved, two frames run, the state loaded: the same two frames again. */
static void states(const char *path) {
    static Md after;
    CHECK(md_state_save(&m, path) == 0, "state save");
    md_run_frame(&m), md_run_frame(&m);
    after = m;
    char err[64] = "";
    CHECK(md_state_load(&m, path, err, sizeof err) == 0, "state load: %s", err);
    CHECK(m.frame_count + 2 == after.frame_count, "state load: frame %u", m.frame_count);
    md_run_frame(&m), md_run_frame(&m);
    CHECK(!memcmp(m.wram, after.wram, sizeof m.wram) && !memcmp(m.vdp.frame, after.vdp.frame, sizeof m.vdp.frame) &&
          m.cpu.cycles == after.cpu.cycles, "the frames after a loaded state differ");
    rom[0x300] ^= 1;  /* another game */
    static Md other;
    md_load(&other, rom, sizeof rom, err, sizeof err);
    CHECK(md_state_load(&other, path, err, sizeof err) != 0, "a state loaded into another game");
    md_free(&other);
    static Vdp keep;
    keep = m.vdp;
    m.vdp.fifo_w = 255, m.vdp.fifo_n = 5;  /* a crafted state (issue 314) */
    CHECK(md_state_save(&m, path) == 0, "save a crafted state");
    m.vdp = keep;
    CHECK(md_state_load(&m, path, err, sizeof err) != 0, "a state with 5 FIFO entries loaded");
    remove(path);
    uint16_t count = (uint16_t)r16(0xFF0010);
    md_reset(&m);
    CHECK(m.cpu.pc == 0x204 && r16(0xFF0010) == count && !m.z80_run, "reset: pc $%06X", m.cpu.pc);
}

/* ---- the Mega CD, with a BIOS and a disc made here ---- */
/* Its 68000 runs these instructions from its reset, then loops, for this many lines of the console. */
static void sub_code(const uint16_t *code, int n, int lines) {
    Mcd *cd = m.mcd;
    static const uint16_t vectors[4] = {0, 0x4000, 0, 0x200};
    w8(0xA12001, 0);  /* held in reset */
    memcpy(cd->pram, vectors, sizeof vectors);
    memcpy(cd->pram + 0x100, code, (size_t)n * 2);
    cd->pram[0x100 + n] = 0x60FE;  /* BRA.S to itself */
    w8(0xA12001, 1);
    while (lines--) md_run_line(&m);
    r16(0xA12000);  /* it runs when the console looks */
}
static void sub_w16(uint32_t a, unsigned v) {
    sub_code((const uint16_t[]){0x33FC, (uint16_t)v, (uint16_t)(a >> 16), (uint16_t)a}, 4, 2);  /* MOVE.W #v,a */
}
static void sub_w8(uint32_t a, unsigned v) {
    sub_code((const uint16_t[]){0x13FC, (uint16_t)v, (uint16_t)(a >> 16), (uint16_t)a}, 4, 2);  /* MOVE.B #v,a */
}
static void cdc_reg(int r, unsigned v) { sub_w8(0xFF8005, (unsigned)r), sub_w8(0xFF8007, v); }
static void drive_play(int sector) {  /* the ten digits of a command, the last one their checksum */
    int at = sector + 150, sum = 3;
    uint8_t c[10] = {3, 0, 0, 0, (uint8_t)(at / 75 / 10), (uint8_t)(at / 75 % 10), (uint8_t)(at % 75 / 10), (uint8_t)(at % 75 % 10)};
    for (int i = 4; i < 8; i++) sum += c[i];
    c[9] = ~sum & 15;
    for (int i = 0; i < 10; i += 2) sub_w16(0xFF8042 + (uint32_t)i, (unsigned)c[i] << 8 | c[i + 1]);
    for (int i = 0; i < 20; i++) md_run_frame(&m);  /* the seek, then a few sectors */
    r16(0xA12000);
}
/* 60 sectors of data, each byte its sector's number and its place, and 75 of audio, 8192 left and -4096 right */
static uint8_t disc_byte(int sector, int i) { return (uint8_t)(sector * 7 + i); }
static Disc *make_disc(const char *path, int first) {
    char bin[1100], cue[1100], err[256] = "";
    snprintf(bin, sizeof bin, "%s.bin", path), snprintf(cue, sizeof cue, "%s.cue", path);
    const char *name = bin;
    for (const char *p = bin; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    FILE *f = fopen(bin, "wb");
    if (!f) return NULL;
    for (int s = 0; s < 60; s++)
        for (int i = 0; i < 2048; i++) fputc(s ? disc_byte(s, i) : i < 8 ? "SEGADISC"[i] : i == 0x20B ? first : 0, f);
    for (int i = 0; i < 75 * 588; i++) fwrite("\x00\x20\x00\xF0", 1, 4, f);
    fclose(f);
    if (!(f = fopen(cue, "w"))) return NULL;
    fprintf(f, "FILE \"%s\" BINARY\n TRACK 01 MODE1/2048\n  INDEX 01 00:00:00\n TRACK 02 AUDIO\n  INDEX 01 00:00:60\n", name);
    fclose(f);
    Disc *d = disc_open(cue, err, sizeof err);
    CHECK(d, "the made disc: %s", err);
    return d;
}
static void load_cd(const char *path, int first) {
    static uint8_t bios[MCD_BIOS_SIZE];
    char err[128] = "";
    md_free(&m);
    make_rom("U", 0);
    memcpy(bios, rom, sizeof rom), memcpy(bios + 0x180, "BR ", 3);
    CHECK(md_load_cd(&m, bios, sizeof bios, make_disc(path, first), err, sizeof err) == 0, "load: %s", err);
}
static void mega_cd(const char *path) {
    load_cd(path, 0x7A);
    if (!m.mcd) return;
    Mcd *cd = m.mcd;
    CHECK(r8(0xA10001) == 0x80, "version with the unit $%02X", r8(0xA10001));
    CHECK(r16(0x000100) == 0x5345 && r16(0x000180) == 0x4252, "the BIOS at 0");
    w16(0xA12006, 0x1234);
    CHECK(r16(0x70) == 0xFFFF && r16(0x72) == 0x1234, "the gate array overrides the BIOS H-interrupt vector");

    /* program RAM through the console's 128 KB window, while it has the bus */
    w8(0xA12003, 0x40), w16(0x020010, 0xABCD);
    CHECK(r16(0x020010) == 0xABCD && cd->pram[0x10008] == 0xABCD, "program RAM, second bank");
    w8(0xA12003, 0);
    CHECK(r16(0x020010) != 0xABCD, "program RAM, first bank");

    /* word RAM is one side's at a time: the 68000 without it waits, for a read as for a write */
    w16(0x200000, 0x1234), w16(0x200004, 0);
    static const uint16_t share[] = {
        0x3039, 0x0008, 0x0000, 0x33C0, 0x0000, 0x1000,  /* MOVE.W $80000,D0; MOVE.W D0,$1000 */
        0x33FC, 0xBEEF, 0x0008, 0x0002,                  /* MOVE.W #$BEEF,$80002 */
        0x13FC, 0x0001, 0x00FF, 0x8003,                  /* MOVE.B #1,$FF8003: the console's again */
        0x33FC, 0xCAFE, 0x0008, 0x0004,                  /* MOVE.W #$CAFE,$80004 */
        0x33FC, 0x600D, 0x0000, 0x1002};                 /* MOVE.W #$600D,$1002 */
    cd->pram[0x800] = cd->pram[0x801] = 0;
    sub_code(share, sizeof share / 2, 20);
    CHECK(cd->pram[0x800] == 0 && r16(0x200000) == 0x1234, "a read of word RAM the console has did not wait");
    w8(0xA12003, 2), md_run_line(&m);
    CHECK((r8(0xA12003) & 3) == 1 && cd->pram[0x800] == 0x1234 && r16(0x200002) == 0xBEEF, "word RAM there and back: $%04X $%04X",
          cd->pram[0x800], r16(0x200002));
    CHECK(cd->pram[0x801] == 0 && r16(0x200004) == 0, "a write to word RAM the console has did not wait");
    w8(0xA12003, 2), md_run_line(&m), r16(0xA12000);
    CHECK(cd->pram[0x801] == 0x600D && cd->wram[2] == 0xCAFE, "the write after its wait: $%04X", cd->wram[2]);

    /* rotation: a line of eight pixels of stamp 1, then of every second one */
    for (int half = 0; half < 2; half++) {
        cd->wram[0x40] = 0x1234, cd->wram[0x41] = 0x5678, cd->wram[0x8000] = 1;
        static const uint32_t REG[] = {0xFF8058, 0xFF805A, 0xFF805C, 0xFF805E, 0xFF8060, 0xFF8062, 0xFF8064, 0xFF8066};
        const uint16_t value[] = {0, 0x4000, 0, 0x6000, 0, half ? 4 : 8, 1, 0x7000}, vector[4] = {0, 0, half ? 0x1000 : 0x800, 0};
        memcpy(cd->wram + 0xE000, vector, sizeof vector);
        for (int i = 0; i < 8; i++) sub_w16(REG[i], value[i]);
        CHECK(cd->wram[0xC000] == (half ? 0x1357 : 0x1234) && cd->wram[0xC001] == 0x5678 && !cd->gpu.active, "stamp drawn: $%04X $%04X",
              cd->wram[0xC000], cd->wram[0xC001]);
    }

    /* 1 Mbit mode: a bank each, the console's also as columns of cells */
    sub_w8(0xFF8003, 4);
    w16(0x200100, 0x4321);
    CHECK(cd->wram[0x100] == 0x4321 && r16(0x220004) == 0x4321, "word RAM as cells: $%04X", r16(0x220004));
    sub_w16(0x0C0100, 0x7777);
    CHECK(cd->wram[0x101] == 0x7777 && r16(0x200100) == 0x4321, "the other bank");
    sub_w8(0xFF8003, 5);
    CHECK(r16(0x200100) == 0x7777, "the banks exchanged: $%04X", r16(0x200100));

    /* the drive: data through the controller to program RAM */
    sub_w8(0xFF8037, 4);
    cdc_reg(10, 0x84), cdc_reg(1, 2);
    drive_play(20);
    cdc_reg(10, 0);
    const uint16_t from = (uint16_t)((cd->cdc.pointer & 0x3FFE) + 4);
    const uint8_t *head = cd->cdc.header;
    const int sector = (head[1] >> 4) * 750 + (head[1] & 15) * 75 + (head[2] >> 4) * 10 + (head[2] & 15) - 150;
    CHECK(sector > 20 && sector < 60, "sector %d under the laser", sector);
    sub_w8(0xFF8004, 5), sub_w16(0xFF800A, 0x10000 >> 3);
    cdc_reg(2, 2047 & 0xFF), cdc_reg(3, 2047 >> 8), cdc_reg(4, from & 0xFF), cdc_reg(5, from >> 8), cdc_reg(6, 0);
    for (int i = 0; i < 20; i++) md_run_line(&m);
    CHECK(r8(0xA12004) & 0x80, "the transfer has not ended");
    int wrong = 0;
    for (int i = 0; i < 1024; i++) wrong += cd->pram[0x8000 + i] != (disc_byte(sector, 2 * i) << 8 | disc_byte(sector, 2 * i + 1));
    CHECK(!wrong, "%d words of sector %d wrong", wrong, sector);

    /* CD audio, and a voice of the PCM chip over it */
    drive_play(70);
    CHECK(cd->cdd.sample[3][0] == 8192 && cd->cdd.sample[3][1] == -4096, "CD audio: %d %d", cd->cdd.sample[3][0], cd->cdd.sample[3][1]);
    memset(cd->pcm.ram, 0x80 | 64, sizeof cd->pcm.ram);
    static const uint8_t voice[][2] = {{7, 0xC0}, {0, 0x80}, {1, 0x0F}, {2, 0}, {3, 8}, {6, 0}, {8, 0xFE}};
    for (unsigned i = 0; i < sizeof voice / sizeof *voice; i++) sub_w8(0xFF0001 + 2u * voice[i][0], voice[i][1]);
    CHECK(cd->pcm.out[0] == 64 * 0x80 * 15 >> 5 && cd->pcm.out[1] == 0, "PCM voice: %d %d", cd->pcm.out[0], cd->pcm.out[1]);

    uint32_t size;
    const uint8_t *battery = md_battery(&m, &size);
    CHECK(size == 0x2000 && !memcmp(battery + 0x1FE0, "SEGA_CD_ROM", 11), "backup RAM formatted");

    /* a state while the disc plays: the same frames after it */
    static Mcd after;
    char err[128] = "";
    CHECK(md_state_save(&m, path) == 0, "state save");
    for (int i = 0; i < 3; i++) md_run_frame(&m);
    r16(0xA12000), after = *cd;
    CHECK(md_state_load(&m, path, err, sizeof err) == 0 && m.mcd == cd, "state load: %s", err);
    for (int i = 0; i < 3; i++) md_run_frame(&m);
    r16(0xA12000);
    CHECK(!memcmp(cd, &after, sizeof after), "the unit after a loaded state differs");
    after = *cd;
    cd->held = 200;
    CHECK(md_state_save(&m, path) == 0 && (cd->held = 0, md_state_load(&m, path, err, sizeof err)) != 0, "200 kept writes loaded");
    CHECK(!memcmp(cd, &after, sizeof after), "a refused state changed the unit");
    CHECK(md_state_save(&m, path) == 0, "state save");
    md_reset(&m);
    CHECK(m.mcd == cd && !cd->run && cd->request && !cd->mode_1m && !cd->pcm.enable, "the reset button");
    sub_w16(0x001000, 0xC0DE);
    CHECK(cd->pram[0x800] == 0xC0DE, "the sub-CPU can write program RAM after a console reset");
    /* Stacking the main CPU's address error in word RAM catches up the
     * running sub-CPU before the main interpreter aborts its instruction. */
    m.rom[0x0E] = 2;  /* vector 3 points to $200 */
    m.cpu.pc = 0x204, m.cpu.ir = 0x3010, m.cpu.a[0] = 1;  /* MOVE.W (A0),D0 */
    m.cpu.stopped = m.cpu.trace = m.cpu.ipl = m.cpu.ipl_late = 0;
    m.cpu.a[7] = 0x200100;
    m.cpu.cycles += 200;
    uint64_t sub_cycles = cd->cpu.cycles;
    m68k_step(&m.cpu);
    CHECK(m.cpu.pc == 0x204 && m.cpu.ir == 0x46FC && !m.cpu.group0 && !m.cpu.halted && cd->cpu.cycles > sub_cycles,
          "the main CPU took an address error while the sub-CPU ran");
    load_cd(path, 0x64);
    CHECK(md_state_load(&m, path, err, sizeof err) != 0, "a state loaded with another disc");
    md_free(&m);
    remove(path);
    char file[1100];
    snprintf(file, sizeof file, "%s.bin", path), remove(file);
    snprintf(file, sizeof file, "%s.cue", path), remove(file);
}

/* The YM2612's samples for a fixed program, pinned: moving the operator
 * (core/audio/fm.c) must not change one bit. */
static void ym_golden(void) {
    load("U", 0);
    for (int c = 0; c < 4; c++) w8(0xC00011, (uint8_t)(0x9F | c << 5));  /* the PSG silent: only the integer FM path */
    static const uint8_t ops[4][7] = {  /* DT/MUL, TL, KS/AR, AM/DR, SR, SL/RR per operator */
        {0x71, 0x23, 0x5F, 0x8C, 0x05, 0x27}, {0x02, 0x10, 0x1F, 0x05, 0x02, 0x1A},
        {0x34, 0x2C, 0x9A, 0x0A, 0x03, 0x45}, {0x01, 0x00, 0x1F, 0x86, 0x04, 0x1F}};
    ym(0x22, 0x0B);                              /* the LFO on */
    for (int ch = 0; ch < 2; ch++) {
        for (int o = 0; o < 4; o++)
            for (int r = 0; r < 6; r++) ym(0x30 + r * 0x10 + o * 4 + ch, ops[o][r]);
        ym(0xB0 + ch, ch ? 0x07 : 0x2C);         /* algorithm 4 with feedback 5; algorithm 7 */
        ym(0xB4 + ch, 0xF5);                     /* both sides, AMS 3, FMS 5 */
        ym(0xA4 + ch, 0x22 + ch), ym(0xA0 + ch, 0x69);
        ym(0x28, 0xF0 | ch);                     /* key on */
    }
    uint32_t h = 2166136261u;
    for (int part = 0; part < 2; part++) {
        int n = sound_run(4096);
        for (int i = 0; i < n; i++) {  /* 16-bit integers: the same on every compiler and C library */
            uint16_t v = (uint16_t)(int16_t)lrintf(snd[i] * 32767);
            h = (h ^ (v & 0xFF)) * 16777619u, h = (h ^ (v >> 8)) * 16777619u;
        }
        if (part == 0) CHECK(peak(n) > 0.05f, "YM2612 program silent: %f", peak(n));
        if (part == 0) ym(0x28, 0x00), ym(0x28, 0x01);  /* key off */
    }
    CHECK(h == YM_GOLDEN, "YM2612 samples changed: hash %08X", (unsigned)h);
}

static void h_counter(void) {
    load("U", 0);
    static const struct { unsigned clock; uint8_t count; } h32[] = {
        {0, 0}, {2940, 147}, {2961, 233}, {3416, 255}, {3423, 0}
    }, h40[] = {
        {0, 0}, {2926, 182}, {2933, 229}, {2947, 230}, {2954, 230},
        {2968, 231}, {3262, 246}, {3276, 247}, {3416, 255}, {3423, 0}
    };
    for (unsigned i = 0; i < sizeof h32 / sizeof *h32; i++) {
        m.cpu.cycles = h32[i].clock / 7;
        CHECK((vdp_port_read(&m, 8) & 255) == h32[i].count, "H32 count at %u", h32[i].clock);
    }
    m.vdp.reg[12] = 1;
    for (unsigned i = 0; i < sizeof h40 / sizeof *h40; i++) {
        m.cpu.cycles = h40[i].clock / 7;
        CHECK((vdp_port_read(&m, 8) & 255) == h40[i].count, "H40 count at %u", h40[i].clock);
    }
}

int main(int argc, char **argv) {
    (void)argc;
    char path[1024];
    snprintf(path, sizeof path, "%s.state", argv[0]);  /* next to the program */
    version();
    ram();
    z80();
    pads();
    sram();
    triple_play();
    eeprom();
    tmss();
    vdp();
    midline_vdp(path);
    sound();
    h_counter();
    vram_byte_slots();
    dma_copy_slots();
    cram_write_dot();
    sprite_cache();
    ym_busy();
    ym_csm();
    ym_ssg_eg();
    ym_ladder();
    ym_golden();
    states(path);
    mega_cd(path);
    md_free(&m);
    printf(failed ? "%d failed\n" : "all passed\n", failed);
    return failed != 0;
}
