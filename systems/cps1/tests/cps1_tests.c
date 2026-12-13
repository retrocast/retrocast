/* CPS-1 self-checks: matching a zip to the game table and the load layouts
 * (with a test-only game), the detector, and the machine: VBlank, inputs,
 * the CPS-B ID and multiplier, unmapped reads; the palette, the three
 * scroll layers, sprites and priority. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "cps1.h"
#include "detect.h"
#include "eeprom93c46.h"
#include "input_log.h"
#include "kabuki.h"
#include "oki6295.h"
#include "qsound.h"
#include "ym2151.h"

extern const SystemDetector cps1_detector;

/* ---- a stored-only zip built in memory ---- */

static uint8_t zbuf[1 << 21];
static size_t zlen;
static struct { const char *name; const uint8_t *data; uint32_t size, header; } zent[16];
static int zcount;

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v), put16(p + 2, v >> 16); }

static void zip_add(const char *name, const uint8_t *data, uint32_t size) {
    zent[zcount].name = name, zent[zcount].data = data, zent[zcount].size = size, zent[zcount].header = (uint32_t)zlen;
    zcount++;
}

static size_t zip_build(void) {  /* local headers and data, the directory, the end record */
    zlen = 0;
    for (int i = 0; i < zcount; i++) {
        uint8_t *h = zbuf + zlen;
        size_t n = strlen(zent[i].name);
        memset(h, 0, 30);
        put32(h, 0x04034B50u), put32(h + 14, zip_crc32(zent[i].data, zent[i].size));
        put32(h + 18, zent[i].size), put32(h + 22, zent[i].size), put16(h + 26, (uint32_t)n);
        zent[i].header = (uint32_t)zlen;
        memcpy(h + 30, zent[i].name, n), memcpy(h + 30 + n, zent[i].data, zent[i].size);
        zlen += 30 + n + zent[i].size;
    }
    size_t dir = zlen;
    for (int i = 0; i < zcount; i++) {
        uint8_t *h = zbuf + zlen;
        size_t n = strlen(zent[i].name);
        memset(h, 0, 46);
        put32(h, 0x02014B50u), put32(h + 16, zip_crc32(zent[i].data, zent[i].size));
        put32(h + 20, zent[i].size), put32(h + 24, zent[i].size), put16(h + 28, (uint32_t)n);
        put32(h + 42, zent[i].header);
        memcpy(h + 46, zent[i].name, n);
        zlen += 46 + n;
    }
    uint8_t *e = zbuf + zlen;
    memset(e, 0, 22);
    put32(e, 0x06054B50u), put16(e + 8, (uint32_t)zcount), put16(e + 10, (uint32_t)zcount);
    put32(e + 12, (uint32_t)(zlen - dir)), put32(e + 16, (uint32_t)dir);
    zlen += 22;
    return zlen;
}

/* ---- a test game: one file of each layout ---- */

static uint8_t even[4] = {1, 2, 5, 6}, odd[4] = {3, 4, 7, 8}, swapped[4] = {0x22, 0x11, 0x44, 0x33};
static uint8_t gfx[2][4] = {{0xA0, 0xA1, 0xA2, 0xA3}, {0xB0, 0xB1, 0xB2, 0xB3}}, plain[3] = {9, 8, 7};
static Cps1Game test_game = {"test", "Test", CPS1_PLAIN, {16, 16, 3, 0}, {0}, 6, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};

static void make_test_game(void) {
    Cps1File f[6] = {
        {zip_crc32(even, 4), 4, CPS1_R_MAIN, CPS1_LOAD_EVEN, 0, 0, 0, 0},
        {zip_crc32(odd, 4), 4, CPS1_R_MAIN, CPS1_LOAD_ODD, 1, 0, 0, 0},
        {zip_crc32(swapped, 4), 4, CPS1_R_MAIN, CPS1_LOAD_SWAP16, 8, 0, 0, 0},
        {zip_crc32(gfx[0], 4), 4, CPS1_R_GFX, CPS1_LOAD_GFX4, 0, 0, 0, 0},
        {zip_crc32(gfx[1], 4), 4, CPS1_R_GFX, CPS1_LOAD_GFX4, 6, 0, 0, 0},
        {zip_crc32(plain, 3), 3, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0, 0, 0, 0},
    };
    memcpy(test_game.files, f, sizeof f);
}

static void zip_test_game(int skip) {
    static const char *names[6] = {"even", "odd", "swapped", "gfx0", "gfx1", "plain"};
    const uint8_t *data[6] = {even, odd, swapped, gfx[0], gfx[1], plain};
    static const uint8_t pal[279] = {0};
    zcount = 0;
    zip_add("buf1", pal, sizeof pal);  /* a PAL dump the table does not list */
    for (int i = 0; i < 6; i++)
        if (i != skip) zip_add(names[i], data[i], test_game.files[i].size);
    zip_build();
}

static void test_layouts(void) {
    Zip z;
    Cps1Rom r;
    char err[128];
    zip_test_game(-1);
    assert(zip_open(&z, zbuf, zlen) == 0);
    assert(cps1_match_in(&z, &test_game, 1) == &test_game);
    assert(cps1_load(&test_game, &z, &r, err, sizeof err) == 0);
    static const uint8_t main_[16] = {1, 3, 2, 4, 5, 7, 6, 8, 0x11, 0x22, 0x33, 0x44, 0, 0, 0, 0};
    assert(r.size[CPS1_R_MAIN] == 16 && memcmp(r.region[CPS1_R_MAIN], main_, 16) == 0);
    static const uint8_t gfx_[16] = {0xA0, 0xA1, 0, 0, 0, 0, 0xB0, 0xB1, 0xA2, 0xA3, 0, 0, 0, 0, 0xB2, 0xB3};
    assert(memcmp(r.region[CPS1_R_GFX], gfx_, 16) == 0);
    assert(memcmp(r.region[CPS1_R_SOUND], plain, 3) == 0);
    assert(r.size[CPS1_R_OKI] == 0);
    cps1_unload(&r);
    zip_close(&z);
}

static void test_missing(void) {
    Zip z;
    Cps1Rom r;
    char err[128] = "";
    zip_test_game(2);
    assert(zip_open(&z, zbuf, zlen) == 0);
    assert(cps1_match_in(&z, &test_game, 1) == &test_game);  /* most of its own chips: still known, the rest looked for */
    assert(cps1_load(&test_game, &z, &r, err, sizeof err) == -1);
    char crc[16];
    snprintf(crc, sizeof crc, "%08x", (unsigned)test_game.files[2].crc);
    assert(strstr(err, crc));
    zip_close(&z);
}

static void test_detector(void) {
    static uint8_t junk[1 << 20];
    for (size_t i = 0; i < sizeof junk; i++) junk[i] = (uint8_t)(i * 2654435761u >> 13);
    zcount = 0;
    zip_add("game.bin", junk, sizeof junk);
    zip_build();
    assert(cps1_detector.score(zbuf, zlen) == 0);
    assert(cps1_detector.score(junk, sizeof junk) == 0);  /* not a zip at all */
}

/* ---- the machine, on a hand-assembled program ---- */

static Cps1 m;
static uint8_t prog[1 << 20];
static Cps1Game prog_game = {"prog", "Program", CPS1_PLAIN, {1 << 20, 0, 0, 0},
                             {0x20, 0x0004, 0x00, 0x02, 0x04, 0x06, 0x2E, {0x26, 0x28, 0x2A, 0x2C}, 0x30, {0}}, 0, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
static Cps1Rom prog_rom;

static void w16(uint32_t a, uint16_t v) { prog[a] = (uint8_t)(v >> 8), prog[a + 1] = (uint8_t)v; }

static void boot_program(void) {
    memset(prog, 0, sizeof prog);
    w16(0, 0x00FF), w16(2, 0x8000);              /* SSP $FF8000 */
    w16(4, 0x0000), w16(6, 0x0400);              /* PC $400 */
    w16(26 * 4, 0x0000), w16(26 * 4 + 2, 0x0500);  /* level 2 autovector: $500 */
    static const uint16_t main_[] = {0x46FC, 0x2000,                       /* move #$2000,sr */
                                     0x33F9, 0x0080, 0x0000, 0x00FF, 0x0002,  /* move.w $800000,$FF0002 */
                                     0x60F4};                              /* bra.s the move */
    for (unsigned i = 0; i < sizeof main_ / 2; i++) w16(0x400 + i * 2, main_[i]);
    static const uint16_t irq[] = {0x5279, 0x00FF, 0x0000, 0x4E73};      /* addq.w #1,$FF0000; rte */
    for (unsigned i = 0; i < sizeof irq / 2; i++) w16(0x500 + i * 2, irq[i]);
    prog_rom.game = &prog_game;
    prog_rom.region[CPS1_R_MAIN] = prog;
    prog_rom.size[CPS1_R_MAIN] = sizeof prog;
    cps1_init(&m, &prog_rom);
}

static uint16_t ram16(uint32_t a) { return (uint16_t)(m.ram[a & 0xFFFF] << 8 | m.ram[(a + 1) & 0xFFFF]); }

static void test_vblank(void) {
    boot_program();
    for (int i = 0; i < 3; i++) cps1_frame(&m);
    assert(ram16(0xFF0000) == 3);
}

/* ---- recompiled code (recomp_rt.h): a stand-in program whose one block
 * runs one interpreted step and counts its calls ---- */
static int block_calls;
static void test_block(M68k *c) { block_calls++, m68k_step(c); }
static Cps1RecompFn test_lookup(uint32_t at) { (void)at; return test_block; }
static Cps1RecompProgram test_program = {.game_id = "prog", .lookup = test_lookup};

static void test_recomp_gate(void) {  /* the program runs only on the code it was made from */
    boot_program();
    test_program.rom_hash = cps1_code_hash(&prog_rom);
    cps1_init_with(&m, &prog_rom, &test_program);
    assert(m.recomp_on);
    block_calls = 0;
    for (int i = 0; i < 3; i++) cps1_frame(&m);
    assert(block_calls > 0 && ram16(0xFF0000) == 3);
    test_program.rom_hash ^= 1;  /* another game's */
    cps1_init_with(&m, &prog_rom, &test_program);
    assert(!m.recomp_on);
    block_calls = 0;
    for (int i = 0; i < 3; i++) cps1_frame(&m);
    assert(block_calls == 0 && ram16(0xFF0000) == 3);
}

static void test_recomp_embedded(void) {  /* a program with the game built in: the same Cps1Rom as the zip gives */
    static const uint8_t code[8] = {1, 2, 3, 4, 5, 6, 7, 8}, gfx[4] = {9, 10, 11, 12}, op[0x8000] = {0x3E};
    static const uint16_t dsp[4096] = {0x1234};
    Cps1RecompProgram p = {.game_id = "ffight", .region = {code, gfx}, .size = {8, 4}, .z80_op = op, .dsp = dsp};
    Cps1Rom r;
    char err[128];
    assert(cps1_open_embedded(&p, &r, err, sizeof err) == 0);
    assert(!strcmp(r.game->id, "ffight") && r.size[CPS1_R_MAIN] == 8 && r.size[CPS1_R_GFX] == 4);
    assert(!memcmp(r.region[CPS1_R_MAIN], code, 8) && !memcmp(r.region[CPS1_R_GFX], gfx, 4) && r.region[CPS1_R_MAIN] != code);
    assert(r.z80_op && r.z80_op[0] == 0x3E && !r.z80_raw && r.dsp[0] == 0x1234);
    cps1_unload(&r);
    p.game_id = "nosuchgame";
    assert(cps1_open_embedded(&p, &r, err, sizeof err) == -1 && strstr(err, "nosuchgame"));
}

static void test_recomp_state(void) {  /* a state from the interpreter, loaded with recompiled code: still on */
    boot_program();  /* recomp_none.c: off */
    cps1_frame(&m);
    const char *path = "cps1_recomp_state.tmp";
    assert(!cps1_state_save(&m, path));
    test_program.rom_hash = cps1_code_hash(&prog_rom);
    cps1_init_with(&m, &prog_rom, &test_program);
    static uint8_t misses[16];
    m.misses = misses;
    char err[256];
    assert(!cps1_state_load(&m, path, err, sizeof err));
    assert(m.recomp_on && m.misses == misses && m.recomp == &test_program);
    remove(path);
}

static void test_inputs(void) {
    boot_program();
    cps1_frame(&m);
    assert(ram16(0xFF0002) == 0xFFFF);           /* nothing pressed: all high */
    cps1_set_input(&m, 0, PAD_RIGHT | PAD_B);
    cps1_set_input(&m, 1, PAD_UP);
    cps1_frame(&m);
    assert(ram16(0xFF0002) == (uint16_t)~(0x01 | 0x10 | 0x0800));  /* P1 right, button 1; P2 up */
    cps1_set_input(&m, 0, PAD_START | PAD_SELECT);
    assert((m68k_read(&m.cpu, 0x800018, 5, 3) >> 8) == (uint8_t)~(0x10 | 0x01));  /* start 1, coin 1 */
}

static void test_cpsb(void) {
    boot_program();
    assert(m68k_read(&m.cpu, 0x800140 + 0x20, 5, 3) == 0x0004);  /* the ID port */
    m68k_write(&m.cpu, 0x800140 + 0x00, 300, 5, 3);
    m68k_write(&m.cpu, 0x800140 + 0x02, 400, 5, 3);
    uint32_t p = (uint32_t)m68k_read(&m.cpu, 0x800140 + 0x06, 5, 3) << 16 | m68k_read(&m.cpu, 0x800140 + 0x04, 5, 3);
    assert(p == 120000);
}

static void test_cpsb_high(void) {  /* Street Fighter II revision E: the CPS-B at $8001C0, nothing at $800140 */
    boot_program();
    prog_game.cpsb_high = 1;
    cps1_init(&m, &prog_rom);
    assert(m68k_read(&m.cpu, 0x8001C0 + 0x20, 5, 3) == 0x0004);  /* the ID port */
    assert(m68k_read(&m.cpu, 0x800140 + 0x20, 5, 3) == 0xFFFF);
    m68k_write(&m.cpu, 0x8001C0 + 0x2E, 0x1234, 5, 3);
    assert(m.cpsb[0x2E >> 1] == 0x1234);
    prog_game.cpsb_high = 0;
}

static void test_unmapped(void) {
    boot_program();
    assert(m68k_read(&m.cpu, 0x600000, 5, 3) == 0xFFFF);
    prog_rom.size[CPS1_R_MAIN] = 0x1000;          /* the ROM space past the chips: 0, as MAME's zero-filled region (sf2accp2) */
    assert(m68k_read(&m.cpu, 0x180CA6, 5, 3) == 0);
    prog_rom.size[CPS1_R_MAIN] = sizeof prog;
    m68k_write(&m.cpu, 0x900010, 0xABCD, 5, 3);  /* graphics RAM is RAM */
    assert(m68k_read(&m.cpu, 0x900010, 5, 3) == 0xABCD);
}

static void test_byte_writes(void) {  /* a byte write keeps the register's other byte */
    boot_program();
    m68k_write(&m.cpu, 0x800110, 0x1234, 5, 3);
    m68k_write(&m.cpu, 0x800111, 0x5656, 5, 1);   /* lower byte only */
    assert(m.cpsa[0x10 >> 1] == 0x1256);
    m68k_write(&m.cpu, 0x80016E, 0xABCD, 5, 3);
    m68k_write(&m.cpu, 0x80016E, 0x7777, 5, 2);   /* upper byte only */
    assert(m.cpsb[0x2E >> 1] == 0x77CD);
}

/* ---- video ---- */

static uint8_t gfxrom[1 << 20];

static void boot_video(void) {
    boot_program();
    memset(gfxrom, 0xFF, sizeof gfxrom);  /* every pen 15: transparent */
    prog_rom.region[CPS1_R_GFX] = gfxrom;
    prog_rom.size[CPS1_R_GFX] = sizeof gfxrom;
    prog_game.b.layer_enable[0] = 0x02, prog_game.b.layer_enable[1] = 0x04, prog_game.b.layer_enable[2] = 0x08;
}

static void cpsa(unsigned off, uint16_t v) { m68k_write(&m.cpu, 0x800100 + off, v, 5, 3); }
static void cpsb(unsigned off, uint16_t v) { m68k_write(&m.cpu, 0x800140 + off, v, 5, 3); }
static void gram(uint32_t off, uint16_t v) { m68k_write(&m.cpu, 0x900000 + off, v, 5, 3); }

/* pen at (x, y) of a tile at addr with rows of rowbytes; 8 pixels per 4 bytes */
static void pixel(uint32_t addr, unsigned rowbytes, unsigned x, unsigned y, unsigned pen) {
    uint8_t *b = gfxrom + addr + y * rowbytes + (x / 8) * 4;
    for (unsigned p = 0; p < 4; p++) {
        b[p] = (uint8_t)(b[p] & ~(0x80 >> x % 8));
        b[p] |= (uint8_t)(((pen >> p) & 1) << (7 - x % 8));
    }
}

/* bottom to top: scroll3, scroll2, sprites, scroll1; all three enabled */
#define ORDER (3 << 6 | 2 << 8 | 0 << 10 | 1 << 12 | 0x0E)

static void test_palette(void) {
    boot_video();
    cpsb(0x30, 0x3F);                    /* upload all six pages */
    gram(0x20000 + 0x13 * 2, 0xFF08);    /* brightest: red 15, blue 8 */
    gram(0x20000 + 0x14 * 2, 0x0F00);    /* darkest: red 15 */
    cpsa(0x0A, 0x9200);                  /* palette base $920000: the upload */
    assert(cps1_color(&m, 0x13) == 0xFF0088);
    assert(cps1_color(&m, 0x14) == 0x550000);
}

static void test_scroll1_tile(void) {
    boot_video();
    cpsb(0x2E, ORDER);
    cpsa(0x02, 0x9080);                  /* scroll1 map at $908000 */
    unsigned col = 9, row = 2, i = (row & 0x1F) + ((col & 0x3F) << 5) + ((row & 0x20) << 6);
    gram(0x8000 + i * 4, 3), gram(0x8000 + i * 4 + 2, 4);  /* code 3, palette 4 */
    pixel(3 * 64, 8, 8 + 0, 0, 5);       /* an odd column: the right half (bytes 4-7) */
    cps1_render(&m);
    assert(m.frame[0 * CPS1_WIDTH + 8] == 0x200 + 4 * 16 + 5);
    assert(m.frame[0 * CPS1_WIDTH + 9] == 0xBFF);  /* the background */
}

static void test_scroll2_tile(void) {
    boot_video();
    cpsb(0x2E, ORDER);
    cpsa(0x04, 0x9040);                  /* scroll2 map at $904000 */
    cpsa(0x10, 16), cpsa(0x12, 0);       /* scrolled 16 right */
    unsigned col = 6, row = 2, i = (row & 0x0F) + ((col & 0x3F) << 4) + ((row & 0x30) << 6);
    gram(0x4000 + i * 4, 5), gram(0x4000 + i * 4 + 2, 2);
    pixel(5 * 128, 8, 3, 4, 7);          /* tile pixel (3, 4): map (99, 36) */
    cps1_render(&m);
    assert(m.frame[(36 - 16) * CPS1_WIDTH + (99 - 64 - 16)] == 0x400 + 2 * 16 + 7);
}

static void test_scroll3_tile(void) {
    static const Cps1Mapper mapper = {{0x8000}, 1, {{CPS1_GFX_SCROLL3, 0x10, 0x17, 0}}};
    boot_video();
    prog_game.mapper = mapper;
    cpsb(0x2E, ORDER);
    cpsa(0x06, 0x90C0);                  /* scroll3 map at $90C000 */
    unsigned col = 3, row = 0, i = (row & 0x07) + ((col & 0x3F) << 3) + ((row & 0x38) << 6);
    gram(0xC000 + i * 4, 0xC002), gram(0xC000 + i * 4 + 2, 0);  /* only the low 14 bits reach the PAL */
    pixel(2 * 512, 16, 8, 26, 9);        /* map (104, 26): screen (40, 10) */
    cps1_render(&m);
    assert(m.frame[10 * CPS1_WIDTH + 40] == 0x600 + 9);
    prog_game.mapper = (Cps1Mapper){{0}, 0, {{0}}};
}

static void test_row_scroll(void) {
    boot_video();
    cpsb(0x2E, ORDER);
    cpsa(0x04, 0x9040);
    cpsa(0x08, 0x9200);
    cpsa(0x12, 32);
    cpsa(0x20, 0x3f8);   /* raw line 16 samples entry 8 after wrapping */
    cpsa(0x22, 5);
    gram(0x20000 + 8 * 2, 16);
    gram(0x4000 + (5 * 16 + 3) * 4, 5);
    pixel(5 * 128, 8, 0, 0, 7);
    cps1_render(&m);
    assert(m.frame[0] == 0x407);
}

static void sprite_scene(uint16_t prio) {
    boot_video();
    cpsb(0x2E, ORDER);
    cpsb(0x28, prio);                    /* the mask of group 1 */
    cpsa(0x00, 0x9100);                  /* sprites at $910000 */
    gram(0x10000, 64 + 100), gram(0x10002, 16 + 50), gram(0x10004, 0x20);
    gram(0x10006, 1 | 0x20 | 1 << 8);    /* palette 1, flipped in X, 2 blocks wide */
    gram(0x1000E, 0xFF00);               /* the end */
    pixel(0x20 * 128, 8, 0, 0, 3);
    cpsa(0x04, 0x9040);                  /* a scroll2 tile under the sprite's pixel, group 1, pen 7 */
    unsigned col = 12, row = 4, i = (row & 0x0F) + ((col & 0x3F) << 4) + ((row & 0x30) << 6);
    gram(0x4000 + i * 4, 6), gram(0x4000 + i * 4 + 2, 1 << 7);
    pixel(6 * 128, 8, 3, 2, 7);          /* map (195, 66): screen (131, 50) */
    cps1_render(&m);
}

static void test_sprite_flip(void) {
    sprite_scene(0);
    assert(m.frame[50 * CPS1_WIDTH + 131] == 0x13);   /* block $20, flipped, on the right */
    assert(m.frame[50 * CPS1_WIDTH + 100] == 0xBFF);  /* block $21 (empty) on the left */
}

static void test_priority(void) {
    sprite_scene(1 << 7);                /* pen 7 of group 1 goes over sprites */
    assert(m.frame[50 * CPS1_WIDTH + 131] == 0x400 + 0 * 16 + 7);
}

static void test_priority_none(void) {  /* a board without the mask's port (qad, CPS_B_21_BT7): no pen goes over */
    prog_game.b.prio[1] = CPS1_NONE;
    sprite_scene(1 << 7);
    assert(m.frame[50 * CPS1_WIDTH + 131] == 0x13);
    prog_game.b.prio[1] = 0x28;
}

static void test_gfx_mapper(void) {  /* S224B: a tile outside its layer's range is not drawn */
    static const Cps1Mapper s224b = {{0x8000}, 4, {{CPS1_GFX_SPRITES, 0x0000, 0x43FF, 0}, {CPS1_GFX_SCROLL1, 0x4400, 0x4BFF, 0},
                                                   {CPS1_GFX_SCROLL3, 0x4C00, 0x5FFF, 0}, {CPS1_GFX_SCROLL2, 0x6000, 0x7FFF, 0}}};
    assert(cps1_gfx_map(&s224b, CPS1_GFX_SCROLL2, 0x3000) == 0x3000);  /* << 1: unit $6000, scroll2's */
    assert(cps1_gfx_map(&s224b, CPS1_GFX_SCROLL2, 0x0005) == -1);      /* a sprite's */
    assert(cps1_gfx_map(&s224b, CPS1_GFX_SCROLL1, 0x4400) == 0x4400);
    assert(cps1_gfx_map(&s224b, CPS1_GFX_SCROLL3, 0x0980) == 0x0980);  /* << 3: unit $4C00 */
    assert(cps1_gfx_map(&s224b, CPS1_GFX_SPRITES, 0x3000) == -1);
    static const Cps1Mapper none = {{0}, 0, {{0}}};
    assert(cps1_gfx_map(&none, CPS1_GFX_SCROLL2, 0x0005) == 0x0005);   /* no ranges: every code */

    boot_video();                                  /* the same scroll2 tile, drawn without a mapper, hidden with it */
    cpsb(0x2E, ORDER);
    cpsa(0x04, 0x9040);
    unsigned col = 6, row = 2, i = (row & 0x0F) + ((col & 0x3F) << 4) + ((row & 0x30) << 6);
    gram(0x4000 + i * 4, 5), gram(0x4000 + i * 4 + 2, 2);
    pixel(5 * 128, 8, 3, 4, 7);
    cps1_render(&m);
    assert(m.frame[(36 - 16) * CPS1_WIDTH + (99 - 64)] == 0x400 + 2 * 16 + 7);
    prog_game.mapper = s224b;
    cps1_render(&m);
    assert(m.frame[(36 - 16) * CPS1_WIDTH + (99 - 64)] == 0xBFF);
    prog_game.mapper = none;
}

static void test_layout_gfx8(void) {  /* 8-bit graphics chips: one byte into every 8, at the offset's slot */
    static uint8_t a[2] = {0xA0, 0xA1}, b[2] = {0xB0, 0xB1};
    static Cps1Game g8 = {"g8", "G8", CPS1_PLAIN, {0, 16, 0, 0}, {0}, 2, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    g8.files[0] = (Cps1File){zip_crc32(a, 2), 2, CPS1_R_GFX, CPS1_LOAD_GFX8, 1, 0, 0, 0};
    g8.files[1] = (Cps1File){zip_crc32(b, 2), 2, CPS1_R_GFX, CPS1_LOAD_GFX8, 6, 0, 0, 0};
    zcount = 0;
    zip_add("a", a, 2), zip_add("b", b, 2);
    zip_build();
    Zip z;
    Cps1Rom r;
    char err[128];
    assert(zip_open(&z, zbuf, zlen) == 0 && cps1_load(&g8, &z, &r, err, sizeof err) == 0);
    static const uint8_t want[16] = {0, 0xA0, 0, 0, 0, 0, 0xB0, 0, 0, 0xA1, 0, 0, 0, 0, 0xB1, 0};
    assert(memcmp(r.region[CPS1_R_GFX], want, 16) == 0);
    cps1_unload(&r);
    zip_close(&z);
}

/* Chips loaded in parts (MAME's ROM_CONTINUE, ROM_RELOAD, ROM_IGNORE): rows
 * with skip and len; and an 8-bit chip one byte in every 4 (ROM_LOAD32_BYTE). */
static void test_continue(void) {
    static uint8_t w[8] = {0xA0, 0xA1, 0xA2, 0xA3, 0xB0, 0xB1, 0xB2, 0xB3}, q[4] = {1, 2, 3, 4};
    static Cps1Game gp = {"gp", "GP", CPS1_PLAIN, {0, 16, 4, 0}, {0}, 4, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    gp.files[0] = (Cps1File){zip_crc32(w, 8), 8, CPS1_R_GFX, CPS1_LOAD_GFX4, 0, 0, 4, 0};  /* the first half at slot 0 */
    gp.files[1] = (Cps1File){zip_crc32(w, 8), 8, CPS1_R_GFX, CPS1_LOAD_GFX4, 4, 4, 4, 0};  /* ROM_CONTINUE: the second at slot 4 */
    gp.files[2] = (Cps1File){zip_crc32(q, 4), 4, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 0, 0, 2, 0};  /* ROM_IGNORE: 2 bytes used */
    gp.files[3] = (Cps1File){zip_crc32(q, 4), 4, CPS1_R_SOUND, CPS1_LOAD_PLAIN, 2, 0, 2, 0};  /* ROM_RELOAD: again at 2 */
    zcount = 0, zip_add("w", w, 8), zip_add("q", q, 4), zip_build();
    Zip z;
    Cps1Rom r;
    char err[128];
    assert(zip_open(&z, zbuf, zlen) == 0 && cps1_load(&gp, &z, &r, err, sizeof err) == 0);
    static const uint8_t gfx_[16] = {0xA0, 0xA1, 0, 0, 0xB0, 0xB1, 0, 0, 0xA2, 0xA3, 0, 0, 0xB2, 0xB3, 0, 0};
    static const uint8_t snd[4] = {1, 2, 1, 2};
    assert(!memcmp(r.region[CPS1_R_GFX], gfx_, 16) && !memcmp(r.region[CPS1_R_SOUND], snd, 4));
    cps1_unload(&r);
    zip_close(&z);
}

static void test_load32(void) {  /* four byte chips interleaved by 4 */
    static uint8_t c[4][2] = {{0x10, 0x11}, {0x20, 0x21}, {0x30, 0x31}, {0x40, 0x41}};
    static Cps1Game g4 = {"g4", "G4", CPS1_PLAIN, {0, 8, 0, 0}, {0}, 4, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    static const char *names[4] = {"c0", "c1", "c2", "c3"};
    zcount = 0;
    for (int i = 0; i < 4; i++) {
        g4.files[i] = (Cps1File){zip_crc32(c[i], 2), 2, CPS1_R_GFX, CPS1_LOAD_BYTE4, (uint32_t)i, 0, 0, 0};
        zip_add(names[i], c[i], 2);
    }
    zip_build();
    Zip z;
    Cps1Rom r;
    char err[128];
    assert(zip_open(&z, zbuf, zlen) == 0 && cps1_load(&g4, &z, &r, err, sizeof err) == 0);
    static const uint8_t want[8] = {0x10, 0x20, 0x30, 0x40, 0x11, 0x21, 0x31, 0x41};
    assert(!memcmp(r.region[CPS1_R_GFX], want, 8));
    cps1_unload(&r);
    zip_close(&z);
}

static void test_mapper_wrap(void) {  /* a mapper bank larger than the populated graphics ROM */
    static const Cps1Mapper big = {{0x10000}, 1, {{CPS1_GFX_SCROLL2, 0x0000, 0xFFFF, 0}}};
    boot_video();
    prog_rom.size[CPS1_R_GFX] = 0x10000;           /* 64 KB: tile codes up to $1FF */
    prog_game.mapper = big;
    cpsb(0x2E, ORDER);
    cpsa(0x04, 0x9040);
    gram(0x4000 + (4 * 16 + 1) * 4, 0x201);  /* visible scroll2 tile, alias of tile 1 */
    pixel(128, 8, 0, 0, 7);
    cps1_render(&m);
    assert(m.frame[0] == 0x407);

    static const Cps1Mapper sprite = {{0x10000}, 1, {{CPS1_GFX_SPRITES, 0x400, 0x400, 0}}};
    prog_game.mapper = sprite;
    cpsa(0x00, 0x9100);
    gram(0x10000, 64), gram(0x10002, 16), gram(0x10004, 0x200);
    gram(0x10006, 1 << 8), gram(0x1000E, 0xFF00);  /* the second tile uses the block's bank */
    pixel(0, 8, 0, 0, 3);
    cps1_render(&m);
    assert(m.frame[0] == 3 && m.frame[16] == 7);
    prog_game.mapper = (Cps1Mapper){{0}, 0, {{0}}};
}

static void test_flip(void) {  /* video control bit 15: the picture turned 180 degrees */
    boot_video();
    cpsb(0x2E, ORDER);
    cpsa(0x02, 0x9080);
    unsigned col = 9, row = 2, i = (row & 0x1F) + ((col & 0x3F) << 5) + ((row & 0x20) << 6);
    gram(0x8000 + i * 4, 3), gram(0x8000 + i * 4 + 2, 4);
    pixel(3 * 64, 8, 8 + 0, 0, 5);                /* the tile pixel at screen (8, 0) */
    cpsa(0x22, 0x8000);
    cps1_render(&m);
    assert(m.frame[(CPS1_HEIGHT - 1) * CPS1_WIDTH + (CPS1_WIDTH - 1 - 8)] == 0x200 + 4 * 16 + 5);
    assert(m.frame[8] == 0xBFF);
    cpsa(0x22, 0);
}

static void test_stars(void) {  /* a star of layer 2 (ROM byte +0, scroll 1, colours $800) */
    boot_video();
    prog_game.stars = 0;
    prog_game.b.layer_enable[3] = 0x10, prog_game.b.layer_enable[4] = 0x20;
    unsigned offs = 3 * 256 + 40;
    gfxrom[8 * offs] = 0x05;                       /* column 3 x 32 + 5, row 40: raw (101, 40) */
    cpsb(0x2E, ORDER | 0x20);
    cps1_render(&m);
    assert(m.frame[(40 - 16) * CPS1_WIDTH + (101 - 64)] == 0x800);
    cpsb(0x2E, ORDER);                             /* its enable off */
    cps1_render(&m);
    assert(m.frame[(40 - 16) * CPS1_WIDTH + (101 - 64)] == 0xBFF);
    prog_game.stars = -1;
    prog_game.b.layer_enable[3] = prog_game.b.layer_enable[4] = 0;
}

static void test_rotate(void) {  /* ROT270: raw (x, y) shows at (y, 383 - x) of a 224 x 384 picture */
    static uint32_t rgb[CPS1_WIDTH * CPS1_HEIGHT];
    boot_video();
    cps1_render(&m);
    m.frame[20 * CPS1_WIDTH + 10] = 0x13;
    m.pal[0x13] = 0x0F00;                          /* full red */
    int w, h;
    prog_game.rotate = 270;
    cps1_picture(&m, rgb, &w, &h);
    assert(w == CPS1_HEIGHT && h == CPS1_WIDTH);
    assert(rgb[(CPS1_WIDTH - 1 - 10) * w + 20] == cps1_color(&m, 0x13));
    prog_game.rotate = 0;
    cps1_picture(&m, rgb, &w, &h);
    assert(w == CPS1_WIDTH && rgb[20 * CPS1_WIDTH + 10] == cps1_color(&m, 0x13));
}

/* ---- the YM2151 ---- */

static Opm opm;
static void opm_reg(uint8_t r, uint8_t v) { opm_write(&opm, 0, r), opm_write(&opm, 1, v); }

static void opm_tone(uint8_t kc) {  /* channel 0, algorithm 7, only C2 sounding */
    opm_reset(&opm);
    opm_reg(0x20, 0xC7);
    for (int slot = 0; slot < 4; slot++) opm_reg((uint8_t)(0x60 + slot * 8), 127);
    opm_reg(0x40 + 24, 0x01), opm_reg(0x60 + 24, 0), opm_reg(0x80 + 24, 0x1F), opm_reg(0xE0 + 24, 0x0F);
    opm_reg(0x28, kc), opm_reg(0x30, 0);
    opm_reg(0x08, 0x40);                 /* key on C2 of channel 0 */
}

static double opm_pitch(void) {
    int prev = opm_sample(&opm), crossings = 0;
    for (int i = 1; i < OPM_RATE; i++) {
        int v = opm_sample(&opm);
        if (prev < 0 && v >= 0) crossings++;
        prev = v;
    }
    return crossings;
}

static void test_opm_pitch(void) {
    opm_tone(0x4A);                      /* A4 */
    double f = opm_pitch();
    assert(f >= 437 && f <= 443);
}

static void test_opm_octave(void) {
    opm_tone(0x5A);                      /* A5 */
    double f = opm_pitch();
    assert(f >= 874 && f <= 886);
}

static void test_opm_timer_a(void) {
    opm_reset(&opm);
    opm_reg(0x10, 1000 >> 2), opm_reg(0x11, 1000 & 3);  /* 24 samples */
    opm_reg(0x14, 0x05);                 /* load A, its IRQ on */
    for (int i = 0; i < 23; i++) opm_sample(&opm);
    assert(!opm.irq && !(opm_status(&opm) & 1));
    opm_sample(&opm);
    assert(opm.irq && (opm_status(&opm) & 1));
    opm_reg(0x14, 0x15);                 /* reset A's flag (keep it running) */
    assert(!opm.irq && !(opm_status(&opm) & 1));
}

static void test_opm_timer_b(void) {
    opm_reset(&opm);
    opm_reg(0x12, 255);                  /* 16 samples */
    opm_reg(0x14, 0x0A);
    for (int i = 0; i < 15; i++) opm_sample(&opm);
    assert(!opm.irq);
    opm_sample(&opm);
    assert(opm.irq && (opm_status(&opm) & 2));
}

static void test_opm_release(void) {
    opm_tone(0x4A);
    for (int i = 0; i < 1000; i++) opm_sample(&opm);
    opm_reg(0x08, 0x00);                 /* key off */
    int last = 1;
    for (int i = 0; i < 2000; i++) last = opm_sample(&opm);
    for (int i = 0; i < 100; i++) last |= opm_sample(&opm);
    assert(last == 0);
}

static void test_opm_sustain_hold(void) {  /* D1L 0: the decay holds at full level, no extra step */
    opm_tone(0x4A);
    opm_reg(0xA0 + 24, 31);              /* D1R 31 */
    for (int i = 0; i < 2000; i++) opm_sample(&opm);
    assert(opm.ch[0].op[3].att == 0);
}

static void test_opm_lfo_rate(void) {  /* LFRQ $C0: (16 << 12) a sample, a cycle in 2^30 / 65,536 samples */
    opm_reset(&opm);
    opm_reg(0x18, 0xC0);
    for (int i = 0; i < 16384; i++) opm_sample(&opm);
    assert(opm.lfo_phase == 1u << 30);
}

static void test_opm_carriers_sum(void) {  /* algorithm 7: four loud carriers pass the YM2612's 14-bit clip */
    opm_tone(0x4A);
    for (int slot = 0; slot < 4; slot++)
        opm_reg((uint8_t)(0x40 + slot * 8), 0x01), opm_reg((uint8_t)(0x60 + slot * 8), 0), opm_reg((uint8_t)(0x80 + slot * 8), 0x1F);
    opm_reg(0x08, 0x78);
    int peak = 0;
    for (int i = 0; i < 2000; i++) {
        int v = opm_sample(&opm);
        peak = v > peak ? v : -v > peak ? -v : peak;
    }
    assert(peak > 8191 * 2);             /* both sides, (L + R) / 2: four carriers near 8,168 each */
}

/* ---- the OKI MSM6295 ---- */

static uint8_t okirom[0x1000];
static Oki oki;

static void oki_phrase(int n, uint32_t start, uint32_t end) {
    uint8_t *e = okirom + n * 8;
    e[0] = (uint8_t)(start >> 16), e[1] = (uint8_t)(start >> 8), e[2] = (uint8_t)start;
    e[3] = (uint8_t)(end >> 16), e[4] = (uint8_t)(end >> 8), e[5] = (uint8_t)end;
}

static void oki_setup(void) {
    memset(okirom, 0, sizeof okirom);
    oki_phrase(1, 0x400, 0x401);
    okirom[0x400] = 0x08, okirom[0x401] = 0x80;  /* nibbles 0, 8, 8, 0 */
    oki_phrase(2, 0x500, 0x4FF);                 /* ends before it starts */
    oki_phrase(3, 0x3FFFF, 0x3FFFF);             /* past the ROM */
    oki_phrase(4, 0xFF0, 0xFFF0);                /* runs off the ROM's end */
    oki_reset(&oki, okirom, sizeof okirom);
}

static void test_oki_decode(void) {
    oki_setup();
    oki_write(&oki, 0x81), oki_write(&oki, 0x10);  /* phrase 1 on voice 1, full volume */
    assert(oki_sample(&oki) == 2 * 32);  /* signal x volume (32: full) */
    assert(oki_sample(&oki) == 0);
    assert(oki_sample(&oki) == -2 * 32);
    assert(oki_sample(&oki) == 0);
}

static void test_oki_status(void) {
    oki_setup();
    assert(oki_status(&oki) == 0xF0);
    oki_write(&oki, 0x81), oki_write(&oki, 0x20);  /* voice 2 */
    assert(oki_status(&oki) == 0xF2);
    for (int i = 0; i < 3; i++) oki_sample(&oki);
    assert(oki_status(&oki) == 0xF2);
    oki_sample(&oki);                              /* the last nibble ends it */
    assert(oki_status(&oki) == 0xF0);
}

static void test_oki_as_mame(void) {  /* MAME's okim6295: busy voices ignore a start; start = end is no phrase */
    oki_setup();
    oki_phrase(5, 0x600, 0x600);
    okirom[0x400] = 0x77;                          /* a large first nibble: a restart would show */
    oki_write(&oki, 0x81), oki_write(&oki, 0x10);
    oki_sample(&oki);
    oki_write(&oki, 0x81), oki_write(&oki, 0x17); /* again, at volume 7 */
    assert(oki.v[0].nibble == 1 && oki.v[0].vol == 32);
    oki_write(&oki, 0x85), oki_write(&oki, 0x20);
    assert(!(oki_status(&oki) & 2));
    oki_write(&oki, 0x81), oki_write(&oki, 0x47); /* voice 3 at volume 7: 3/32 */
    assert(oki.v[2].vol == 3);
}

static void test_oki_stop(void) {
    oki_setup();
    oki_write(&oki, 0x81), oki_write(&oki, 0x10);
    oki_write(&oki, 0x08);                         /* stop voice 1 */
    assert(oki_status(&oki) == 0xF0 && oki_sample(&oki) == 0);
}

static void test_oki_bad_phrase(void) {
    oki_setup();
    oki_write(&oki, 0x82), oki_write(&oki, 0x10);
    oki_write(&oki, 0x83), oki_write(&oki, 0x20);
    assert(oki_status(&oki) == 0xF0);
    oki_write(&oki, 0x84), oki_write(&oki, 0x40);  /* runs off the ROM: no read past it */
    for (int i = 0; i < 0x1000; i++) oki_sample(&oki);
    assert(oki.v[2].playing && oki.v[2].start + oki.v[2].nibble / 2 > sizeof okirom);  /* zeros, as MAME reads them */
}

/* ---- the Z80 side ---- */

static uint8_t zrom[0x20000];  /* 128 KB: the Q-Sound tests' banks too */

static void boot_sound(const uint8_t *code, size_t n) {
    memset(zrom, 0, sizeof zrom);
    memcpy(zrom, code, n);
    boot_program();
    prog_rom.region[CPS1_R_SOUND] = zrom;
    prog_rom.size[CPS1_R_SOUND] = sizeof zrom;
    cps1_init(&m, &prog_rom);
}

static void test_latch(void) {
    static const uint8_t code[] = {0x3A, 0x08, 0xF0, 0x32, 0x00, 0xD0, 0x18, 0xF8};  /* ld a,($F008); ld ($D000),a; jr */
    boot_sound(code, sizeof code);
    m68k_write(&m.cpu, 0x800180, 0x0023, 5, 1);  /* the low byte: $800181 */
    cps1_frame(&m);
    assert(m.z80_ram[0] == 0x23);
    m68k_write(&m.cpu, 0x800180, 0x0011, 5, 1);
    m68k_write(&m.cpu, 0x800180, 0x0042, 5, 1);  /* only the last one stays */
    cps1_frame(&m);
    assert(m.z80_ram[0] == 0x42);
}

static void test_bank(void) {
    static const uint8_t code[] = {0x3E, 0x01, 0x32, 0x04, 0xF0,   /* ld a,1; ld ($F004),a */
                                   0x3A, 0x00, 0x80, 0x32, 0x00, 0xD0, 0x18, 0xFE};  /* ld a,($8000); ld ($D000),a */
    boot_sound(code, sizeof code);
    zrom[0xC000] = 0x5A;                         /* bank 1: ROM $8000 + $4000 */
    cps1_frame(&m);
    assert(m.z80_ram[0] == 0x5A);
}

static void test_ym_irq(void) {
    static const uint8_t code[] = {
        0x31, 0x00, 0xD8, 0xED, 0x56,            /* ld sp,$D800; im 1 */
        0x3E, 0x10, 0x32, 0x00, 0xF0, 0x3E, 0x80, 0x32, 0x01, 0xF0,  /* timer A = 512: 512 samples */
        0x3E, 0x14, 0x32, 0x00, 0xF0, 0x3E, 0x15, 0x32, 0x01, 0xF0,  /* load A, its IRQ on */
        0xFB, 0x18, 0xFE};                       /* ei; jr $ */
    static const uint8_t irq[] = {0x21, 0x01, 0xD0, 0x34,  /* ld hl,$D001; inc (hl) */
        0x3E, 0x14, 0x32, 0x00, 0xF0, 0x3E, 0x15, 0x32, 0x01, 0xF0,  /* reset A's flag */
        0xFB, 0xC9};                             /* ei; ret */
    boot_sound(code, sizeof code);
    memcpy(zrom + 0x38, irq, sizeof irq);
    cps1_frame(&m), cps1_frame(&m);
    assert(m.z80_ram[1] >= 2);                   /* ~1,876 samples: 3 interrupts */
}

static void test_sound_buffer(void) {
    static const uint8_t code[] = {0x18, 0xFE};
    static int16_t out[CPS1_SND_BUF];
    boot_sound(code, sizeof code);
    for (int i = 0; i < 20; i++) cps1_frame(&m);  /* nobody takes the samples */
    assert(m.snd_n <= CPS1_SND_BUF);
    cps1_take_sound(&m, out, CPS1_SND_BUF);
    cps1_frame(&m);
    int n = cps1_take_sound(&m, out, CPS1_SND_BUF);
    assert(n >= 936 && n <= 940);
}

/* ---- per-game machine: clock, extra inputs, DIPs, the dial ---- */

static void test_clock_12mhz(void) {
    boot_program();
    prog_game.clock_mhz = 12;
    cps1_init(&m, &prog_rom);
    uint64_t c0 = m.cpu.cycles;
    int16_t out[CPS1_SND_BUF];
    cps1_take_sound(&m, out, CPS1_SND_BUF);
    cps1_frame(&m);
    uint64_t ran = m.cpu.cycles - c0;
    assert(ran >= 262 * 768 - 40 && ran <= 262 * 768 + 40);
    assert(ram16(0xFF0000) == 1);                  /* VBlank still once a frame */
    int n = cps1_take_sound(&m, out, CPS1_SND_BUF);
    assert(n >= 936 && n <= 940);                  /* the Z80 and the sound as at 10 MHz */
    prog_game.clock_mhz = 10;
}

static void test_in2_port(void) {
    boot_program();
    prog_game.in2 = 0x36, prog_game.extra = CPS1_EXTRA_P3;
    cps1_init(&m, &prog_rom);
    cps1_set_input(&m, 2, PAD_RIGHT | PAD_B | PAD_START | PAD_SELECT);
    assert(m68k_read(&m.cpu, 0x800140 + 0x36, 5, 3) == (uint8_t)~(0x01 | 0x10 | 0x80 | 0x40));
    prog_game.extra = CPS1_EXTRA_KICKS;
    cps1_init(&m, &prog_rom);
    cps1_set_input(&m, 0, PAD_Y | PAD_R), cps1_set_input(&m, 1, PAD_L);
    assert(m68k_read(&m.cpu, 0x800140 + 0x36, 5, 3) == (uint8_t)~(0x01 | 0x04 | 0x20));  /* P1 kicks 4, 6; P2 kick 5 */
    prog_game.in2 = CPS1_NONE, prog_game.extra = CPS1_EXTRA_NONE;
}

static void test_dip_defaults(void) {
    boot_program();
    prog_game.dip[0] = 0xFF, prog_game.dip[1] = 0xF4, prog_game.dip[2] = 0x9F;
    cps1_init(&m, &prog_rom);
    assert(m68k_read(&m.cpu, 0x80001A, 5, 3) >> 8 == 0xFF && m68k_read(&m.cpu, 0x80001C, 5, 3) >> 8 == 0xF4 &&
           m68k_read(&m.cpu, 0x80001E, 5, 3) >> 8 == 0x9F);
    prog_game.dip[0] = prog_game.dip[1] = prog_game.dip[2] = 0xFF;
}

static const Cps1Dip *dip_named(const Cps1Game *g, const char *key) {
    for (const Cps1Dip *d = g->dips; d && d->key; d++)
        if (!strcmp(d->key, key)) return d;
    return NULL;
}

static void test_dip_choices(void) {  /* Final Fight's switches, as MAME names them, through the 68000's ports */
    boot_program();
    const Cps1Game *game = cps1_games;
    while (game->id && strcmp(game->id, "ffight")) ++game;
    assert(game->id);
    memcpy(prog_game.dip, game->dip, sizeof prog_game.dip);
    cps1_init(&m, &prog_rom);
    const Cps1Dip *level1 = dip_named(game, "difficulty_level_1"), *coin_a = dip_named(game, "coin_a");
    assert(level1 && strstr(level1->choices, "|normal=Normal|") && !strcmp(coin_a->label, "Coin A"));
    assert(strstr(coin_a->choices, "|2c-1c=2 Coins/1 Credit|"));
    assert(cps1_dip_set(level1, game->dip, m.dip, "hardest"));
    assert(cps1_dip_set(dip_named(game, "difficulty_level_2"), game->dip, m.dip, "easy"));
    unsigned bank_b = (game->dip[1] & ~0x1f) | 0x18;
    assert(m68k_read(&m.cpu, 0x80001c, 5, 3) >> 8 == bank_b);
    assert(cps1_dip_set(coin_a, game->dip, m.dip, "2c-1c"));
    assert(m68k_read(&m.cpu, 0x80001a, 5, 3) >> 8 == ((game->dip[0] & ~7) | 2));

    assert(cps1_dip_set(dip_named(game, "free_play"), game->dip, m.dip, "on"));
    assert(cps1_dip_set(dip_named(game, "lives"), game->dip, m.dip, "4"));
    unsigned bank_c = (game->dip[2] & ~7) | 1;
    assert(m68k_read(&m.cpu, 0x80001e, 5, 3) >> 8 == bank_c);
    assert(!cps1_dip_set(dip_named(game, "lives"), game->dip, m.dip, "99") && m.dip[2] == bank_c);
    assert(cps1_dip_set(dip_named(game, "free_play"), game->dip, m.dip, "default"));
    assert((m.dip[2] & 7) == ((game->dip[2] & 4) | 1));
    assert(!dip_named(game, "lives_2") && !cps1_dip_set(NULL, game->dip, m.dip, "on"));
    memset(prog_game.dip, 0xff, sizeof prog_game.dip);
}

static void test_dial(void) {  /* Forgotten Worlds: R turns player 1's dial 20 steps a frame */
    boot_program();
    prog_game.dial = 1;
    cps1_init(&m, &prog_rom);
    cps1_set_input(&m, 0, PAD_R);
    for (int i = 0; i < 3; i++) cps1_frame(&m);
    unsigned lo = m68k_read(&m.cpu, 0x800052, 5, 3) & 0xFF, hi = m68k_read(&m.cpu, 0x800054, 5, 3) & 0x0F;
    assert((hi << 8 | lo) == 60);
    cps1_set_input(&m, 0, PAD_L);
    for (int i = 0; i < 4; i++) cps1_frame(&m);   /* back past zero: 12 bits */
    lo = m68k_read(&m.cpu, 0x800052, 5, 3) & 0xFF, hi = m68k_read(&m.cpu, 0x800054, 5, 3) & 0x0F;
    assert((hi << 8 | lo) == (unsigned)(-20 & 0xFFF));
    m68k_write(&m.cpu, 0x800040, 0, 5, 1);         /* reset player 1's counter */
    assert((m68k_read(&m.cpu, 0x800052, 5, 3) & 0xFF) == 0);
    prog_game.dial = 0;
}

/* ---- clones and their parent's zip ---- */

static void write_zip(const char *path) {
    FILE *f = fopen(path, "wb");
    fwrite(zbuf, 1, zlen, f), fclose(f);
}

static void test_clone_parent(void) {
    static uint8_t own[4] = {1, 2, 3, 4}, shared[4] = {5, 6, 7, 8};
    static Cps1Game clone = {"clone", "Clone", CPS1_PLAIN, {8, 0, 0, 0}, {0}, 2, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, "cps1_par", 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    clone.files[0] = (Cps1File){zip_crc32(own, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0, 0, 0, 0};
    clone.files[1] = (Cps1File){zip_crc32(shared, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 4, 0, 0, 1};
    zcount = 0, zip_add("own", own, 4), zip_build(), write_zip("cps1_clone.zip");
    static uint8_t clone_zip[256];
    size_t clone_len = zlen;
    memcpy(clone_zip, zbuf, zlen);
    Zip z;
    assert(zip_open(&z, clone_zip, clone_len) == 0);
    assert(cps1_match_in(&z, &clone, 1) == &clone);  /* its own files are enough to know it */
    zip_close(&z);
    Cps1Rom r;
    char err[256] = "";
    remove("cps1_par.zip");
    assert(cps1_open_in("cps1_clone.zip", clone_zip, clone_len, &clone, 1, &r, err, sizeof err) == -1);
    assert(strstr(err, "cps1_par.zip"));
    zcount = 0, zip_add("shared", shared, 4), zip_build(), write_zip("cps1_par.zip");
    assert(cps1_open_in("cps1_clone.zip", clone_zip, clone_len, &clone, 1, &r, err, sizeof err) == 0);
    static const uint8_t want[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    assert(memcmp(r.region[CPS1_R_MAIN], want, 8) == 0);
    cps1_unload(&r);
    remove("cps1_clone.zip"), remove("cps1_par.zip");
}

static void test_name_partial(void) {  /* wof.zip holding wofr1: a set whole in the zip beats the one named like it, partly there */
    static uint8_t a[4] = {1, 1, 1, 1}, b[4] = {2, 2, 2, 2}, c[4] = {3, 3, 3, 3};
    static Cps1Game two[2] = {
        {"cps1_nm", "Named", CPS1_PLAIN, {12, 0, 0, 0}, {0}, 3, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL},
        {"cps1_r1", "R1", CPS1_PLAIN, {8, 0, 0, 0}, {0}, 2, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL}};
    two[0].files[0] = (Cps1File){zip_crc32(a, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0, 0, 0, 0};
    two[0].files[1] = (Cps1File){zip_crc32(b, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 4, 0, 0, 0};
    two[0].files[2] = (Cps1File){zip_crc32(c, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 8, 0, 0, 0};
    two[1].files[0] = two[0].files[0], two[1].files[1] = two[0].files[1];
    zcount = 0, zip_add("a", a, 4), zip_add("b", b, 4), zip_build();
    Cps1Rom r;
    char err[256] = "";
    assert(cps1_open_in("cps1_nm.zip", zbuf, zlen, two, 2, &r, err, sizeof err) == 0 && r.game == &two[1]);
    cps1_unload(&r);
}

static void test_chip_elsewhere(void) {  /* an own chip the zip lacks, found by CRC in another zip of the folder */
    static uint8_t a[4] = {1, 2, 3, 4}, b[4] = {5, 6, 7, 8}, c[4] = {9, 10, 11, 12};
    static Cps1Game g = {"cps1_lack", "Lack", CPS1_PLAIN, {12, 0, 0, 0}, {0}, 3, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    g.files[0] = (Cps1File){zip_crc32(a, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0, 0, 0, 0};
    g.files[1] = (Cps1File){zip_crc32(b, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 4, 0, 0, 0};
    g.files[2] = (Cps1File){zip_crc32(c, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 8, 0, 0, 0};
    zcount = 0, zip_add("a", a, 4), zip_add("b", b, 4), zip_build();
    static uint8_t mine[256];
    size_t len = zlen;
    memcpy(mine, zbuf, zlen);
    Cps1Rom r;
    char err[256] = "";
    remove("cps1_other.zip");
    assert(cps1_open_in("cps1_lack.zip", mine, len, &g, 1, &r, err, sizeof err) == -1);
    char crc[16];
    snprintf(crc, sizeof crc, "%08x", (unsigned)g.files[2].crc);
    assert(strstr(err, crc));
    zcount = 0, zip_add("whatever.bin", c, 4), zip_build(), write_zip("cps1_other.zip");
    assert(cps1_open_in("cps1_lack.zip", mine, len, &g, 1, &r, err, sizeof err) == 0);
    static const uint8_t want[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    assert(memcmp(r.region[CPS1_R_MAIN], want, 12) == 0);
    cps1_unload(&r);
    remove("cps1_other.zip");
}

static void test_match_order(void) {  /* a zip two games match: the one with more of its own files */
    static uint8_t a[4] = {9, 9, 9, 1}, b[4] = {9, 9, 9, 2};
    static Cps1Game two[2] = {
        {"small", "Small", CPS1_PLAIN, {8, 0, 0, 0}, {0}, 1, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL},
        {"big", "Big", CPS1_PLAIN, {8, 0, 0, 0}, {0}, 2, {{0}}, {{0}, 0, {{0}}}, 10, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL}};
    two[0].files[0] = (Cps1File){zip_crc32(a, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0, 0, 0, 0};
    two[1].files[0] = two[0].files[0];
    two[1].files[1] = (Cps1File){zip_crc32(b, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 4, 0, 0, 0};
    zcount = 0, zip_add("a", a, 4), zip_add("b", b, 4), zip_build();
    Zip z;
    assert(zip_open(&z, zbuf, zlen) == 0);
    assert(cps1_match_in(&z, two, 2) == &two[1]);
    zip_close(&z);
}

/* ---- the Q-Sound board ---- */

static void test_kabuki(void) {  /* bytes 0..31 decoded with each key: MAME 0.289 kabuki.cpp's output */
    static const uint8_t want[4][2][32] = {
        {{0x46,0x66,0x56,0x6E,0xC6,0xE6,0xD6,0x2E,0x56,0x6E,0x5E,0x7E,0xD6,0xEE,0xDE,0x3E,0x44,0x64,0x54,0x6C,0xC4,0xE4,0xD4,0x2F,0x57,0x6F,0x5F,0x7F,0xD7,0xEF,0xDF,0x3C},
         {0x86,0x82,0x8E,0x8A,0x8E,0x8A,0x9E,0x9A,0x06,0x02,0xCE,0xCA,0xCE,0xCA,0x1E,0x1A,0x84,0x80,0x8C,0x88,0x8C,0x88,0x9F,0x9B,0x07,0x03,0xCF,0xCB,0xCF,0xCB,0x1C,0x18}},
        {{0x07,0x03,0x03,0x23,0x47,0x13,0x13,0x63,0x17,0x43,0x43,0x33,0x57,0x53,0x53,0x73,0x87,0x0B,0x0B,0x2B,0x4F,0x93,0x93,0xE3,0x97,0x4B,0x4B,0x3B,0x5F,0xD3,0xD3,0xF3},
         {0x07,0x17,0x17,0x13,0x47,0x57,0x37,0x33,0x27,0x37,0x57,0x53,0x67,0x77,0x77,0x73,0x0F,0x1F,0x1F,0x1B,0xC7,0xD7,0xB7,0xB3,0x2F,0x3F,0x5F,0x5B,0xE7,0xF7,0xF7,0xF3}},
        {{0x88,0x80,0xA8,0xA0,0x98,0xC0,0x90,0xE0,0xC8,0xB8,0xC0,0xB0,0xD8,0xF8,0x38,0x30,0x89,0x81,0xE8,0xE0,0x99,0x01,0xD0,0x60,0x09,0xB9,0x40,0xF0,0x19,0x39,0x78,0x7C},
         {0x90,0x92,0xB0,0xB2,0xD0,0xB8,0xD2,0xBA,0x98,0xF0,0x9A,0xF2,0xD8,0x1A,0x38,0x3A,0x94,0xD2,0xF0,0xB6,0x14,0xF8,0x52,0xBE,0x9C,0x70,0xDA,0x36,0x1C,0x60,0x78,0xF2}},
        {{0x58,0x50,0x18,0x10,0x78,0x70,0x38,0x30,0xD8,0xD0,0x98,0x90,0xF8,0xF0,0xB8,0x2C,0x59,0xF8,0x5D,0xFC,0x1A,0xB8,0x1E,0x2C,0xD9,0xE8,0xDD,0xEC,0x9A,0xA8,0x9E,0xAC},
         {0xA8,0x88,0xA0,0x80,0x28,0x08,0xE0,0xC0,0xB8,0x98,0xB0,0x90,0xF8,0xD8,0x18,0x1C,0xE8,0xAD,0xF8,0xBE,0x68,0x2E,0x18,0x3D,0xC8,0xED,0xD8,0xFE,0x48,0x6E,0x58,0x1D}}};
    static uint8_t rom[0x8000], op[0x8000], data[0x8000];
    for (int i = 0; i < 0x8000; i++) rom[i] = (uint8_t)i;
    for (int k = 0; k < 4; k++) {
        cps1_kabuki(CPS1_INIT_WOF + k, rom, op, data);
        assert(!memcmp(op, want[k][0], 32) && !memcmp(data, want[k][1], 32));
    }
}

/* MAME 0.289 qsoundhle.cpp's output (copied into a C++20 harness in the scratchpad)
 * for one voice keyed on with a pan and an echo, on a made-up chip ROM and
 * samples: the 512 stereo samples after the 4 of the boot, as an FNV-1a hash
 * of their 16-bit values, and the first 8 pairs. */
static void test_qsound_as_mame(void) {
    static uint16_t dsp[4096];
    static uint8_t samples[0x10000];
    static QSound q;
    for (int i = 0; i < 4096; i++) dsp[i] = (uint16_t)((i * 7919) % 8191 - 4095);
    for (int i = 0; i < 0x10000; i++) samples[i] = (uint8_t)((i * 73) ^ (i >> 5));
    qsound_init(&q, dsp, samples, sizeof samples);
    int16_t o[2];
    for (int i = 0; i < 4; i++) qsound_sample(&q, o);  /* the boot: init, then the filters */
    static const uint16_t writes[][2] = {
        {0x78, 0x8000},                                                 /* voice 0's bank (voice 15's slot) */
        {0x01, 0x0100}, {0x02, 0x1800}, {0x04, 0x0400}, {0x05, 0x0F00},  /* start, rate 1.5, loop, end */
        {0x80, 0x0118},                                                 /* its pan */
        {0xBA, 0x2000}, {0x93, 0x1800}, {0xD9, 0x0554 + 200},           /* its echo, the feedback, the length */
        {0x06, 0x3000}};                                                /* key on: the volume */
    for (unsigned i = 0; i < sizeof writes / sizeof writes[0]; i++)
        qsound_write(&q, 0, (uint8_t)(writes[i][1] >> 8)), qsound_write(&q, 1, (uint8_t)writes[i][1]),
            qsound_write(&q, 2, (uint8_t)writes[i][0]);
    static const int16_t first[16] = {-156, 201, 7, -303, -4, -62, -1, -229, -15, 101, -16, 143, -28, 576, -24, 696};
    uint32_t h = 2166136261u;
    for (int i = 0; i < 512; i++) {
        qsound_sample(&q, o);
        if (i < 8) assert(o[0] == first[i * 2] && o[1] == first[i * 2 + 1]);
        for (int c = 0; c < 2; c++) h = (h ^ (uint16_t)o[c]) * 16777619u;
    }
    assert(h == 0x53BEE610u);
    assert(qsound_ready(&q) == 0x80);
}

/* The hand-made program's board as a Q-Sound one, its Z80 code plain (no Kabuki key). */
static void boot_qsound(const uint8_t *code, size_t n) {
    memset(zrom, 0, sizeof zrom);
    memcpy(zrom, code, n);
    boot_program();
    prog_game.group = CPS1_QSOUND, prog_game.clock_mhz = 12;
    prog_rom.region[CPS1_R_SOUND] = zrom, prog_rom.size[CPS1_R_SOUND] = sizeof zrom;
    prog_rom.z80_op = zrom;
    cps1_init(&m, &prog_rom);
}

static void end_qsound(void) {
    prog_game.group = CPS1_PLAIN, prog_game.clock_mhz = 10;
    prog_rom.region[CPS1_R_SOUND] = NULL, prog_rom.size[CPS1_R_SOUND] = 0, prog_rom.z80_op = NULL;
}

static void test_qsound_sharedram(void) {  /* the 68000's low bytes are the Z80's RAM; high bytes read $FF */
    static const uint8_t code[] = {0x3A, 0x00, 0xC0, 0x32, 0x01, 0xC0, 0x18, 0xF8};  /* ld a,($C000); ld ($C001),a; jr */
    boot_qsound(code, sizeof code);
    m68k_write(&m.cpu, 0xF18000, 0x005A, 5, 1);  /* $F18001 */
    cps1_frame(&m);
    assert(m.qram[0][1] == 0x5A);
    assert(m68k_read(&m.cpu, 0xF18000, 5, 3) == 0xFF5A && m68k_read(&m.cpu, 0xF18002, 5, 3) == 0xFF5A);
    m68k_write(&m.cpu, 0xF1E010, 0x1234, 5, 2);  /* the high byte alone: nothing */
    assert(m.qram[1][8] == 0);
    end_qsound();
}

static void test_qsound_irq(void) {  /* 250 interrupts a second: 60 frames, 1.006 s */
    static const uint8_t code[] = {0x31, 0x00, 0x00, 0xED, 0x56, 0xFB, 0x18, 0xFE};  /* ld sp,0; im 1; ei; jr $ */
    static const uint8_t irq[] = {0x2A, 0x00, 0xC0, 0x23, 0x22, 0x00, 0xC0, 0xFB, 0xC9};  /* (hl)++ at $C000; ei; ret */
    boot_qsound(code, sizeof code);
    memcpy(zrom + 0x38, irq, sizeof irq);
    for (int i = 0; i < 60; i++) cps1_frame(&m);
    int n = m.qram[0][0] | m.qram[0][1] << 8;
    assert(n >= 250 && n <= 252);  /* 60 x 134,144 T-states / 32,000 = 251.5 */
    end_qsound();
}

static void test_qsound_bank(void) {  /* $D003 = 2: $8000 shows ROM $10000 (MAME's $18000) */
    static const uint8_t code[] = {0x3E, 0x02, 0x32, 0x03, 0xD0, 0x3A, 0x00, 0x80, 0x32, 0x00, 0xC0, 0x18, 0xFE};
    boot_qsound(code, sizeof code);
    zrom[0x10000] = 0x5A;
    cps1_frame(&m);
    assert(m.qbank == 2 && m.qram[0][0] == 0x5A);
    end_qsound();
}

static void test_qsound_needs_zip(void) {  /* no qsound.zip beside the game: refused, the file named */
    static uint8_t chip[4] = {1, 2, 3, 4};
    static Cps1Game qs = {"qs", "Q", CPS1_QSOUND, {4, 0, 0, 0}, {0}, 1, {{0}}, {{0}, 0, {{0}}}, 12, {0xFF, 0xFF, 0xFF}, CPS1_NONE, CPS1_NONE, NULL, 0, -1, CPS1_EXTRA_NONE, 0, 0, CPS1_INIT_NONE, 0, 0, NULL};
    qs.files[0] = (Cps1File){zip_crc32(chip, 4), 4, CPS1_R_MAIN, CPS1_LOAD_PLAIN, 0, 0, 0, 0};
    zcount = 0, zip_add("chip", chip, 4), zip_build();
    Cps1Rom r;
    char err[256] = "";
    remove("qsound.zip");
    assert(cps1_open_in("cps1_qs.zip", zbuf, zlen, &qs, 1, &r, err, sizeof err) == -1);
    assert(strstr(err, "qsound.zip") && strstr(err, "qs"));
}

static void ee_port_bits(unsigned bits, int n) {  /* n bits on DI (bit 0) of $F1C006, clocked by bit 6, CS (bit 7) high */
    for (int i = n - 1; i >= 0; i--) {
        uint16_t di = (uint16_t)(bits >> i & 1);
        m68k_write(&m.cpu, 0xF1C006, 0x80 | di, 5, 1), m68k_write(&m.cpu, 0xF1C006, 0xC0 | di, 5, 1);
    }
}

static void ee_port(unsigned bits, int n) {  /* a command: CS down and up, then its bits */
    m68k_write(&m.cpu, 0xF1C006, 0x00, 5, 1), m68k_write(&m.cpu, 0xF1C006, 0x80, 5, 1);
    ee_port_bits(bits, n);
}

static void test_qsound_eeprom_state(void) {  /* a byte written through the port survives a save state */
    static const uint8_t code[] = {0x18, 0xFE};
    boot_qsound(code, sizeof code);
    ee_port(0x260, 10);                            /* EWEN */
    ee_port(0x283, 10), ee_port_bits(0xA5, 8);          /* WRITE 3 = $A5: 1 01 0000011 */
    m68k_write(&m.cpu, 0xF1C006, 0x00, 5, 1);
    assert(m.eeprom.data[3] == 0xA5);
    assert(cps1_state_save(&m, "cps1_qs.state") == 0);
    static Cps1 other;
    cps1_init(&other, &prog_rom);
    assert(other.eeprom.data[3] == 0xFF);
    char err[128];
    assert(cps1_state_load(&other, "cps1_qs.state", err, sizeof err) == 0 && other.eeprom.data[3] == 0xA5);
    assert(other.qs.dsp == prog_rom.dsp);          /* the ROM's pointers, not the file's */
    remove("cps1_qs.state");
    end_qsound();
}

/* ---- Pang! 3 ---- */

static void test_pang3_decrypt(void) {  /* MAME's init_pang3: the low byte of each word from $80000, by bit rules */
    static uint8_t rom[0x100000];
    rom[0x7FFFE] = 0x12, rom[0x7FFFF] = 0xAB;
    rom[0x80000] = 0x12, rom[0x80001] = 0xAB;
    cps1_pang3_decrypt(rom, sizeof rom);
    assert(rom[0x7FFFE] == 0x12 && rom[0x7FFFF] == 0xAB);  /* the first half plain */
    assert(rom[0x80000] == 0x12 && rom[0x80001] == 0x23);  /* $AB: bits 0, 1, 5 flip $04, $21, $06; bits 3, 7 only when clear */
    assert(rom[0x80003] == (0x50 ^ 0x88));                  /* $00: the two rules for clear bits */
}

static void test_pang3_eeprom(void) {  /* the 16-bit EEPROM on the CPS-B's port $80017A: DI bit 0, CLK 6, CS 7; DO bit 0 */
    boot_program();
    prog_game.init = CPS1_INIT_PANG3;
    cps1_init(&m, &prog_rom);
    m.eeprom.data[2 * 2] = 0x34, m.eeprom.data[2 * 2 + 1] = 0x12;  /* cell 2 = $1234 */
    unsigned bits = 0x182, v = 0;                                  /* READ 2: 1 10 000010 */
    m68k_write(&m.cpu, 0x80017A, 0x00, 5, 1), m68k_write(&m.cpu, 0x80017A, 0x80, 5, 1);
    for (int i = 8; i >= 0; i--)
        m68k_write(&m.cpu, 0x80017A, (uint16_t)(0x80 | (bits >> i & 1)), 5, 1), m68k_write(&m.cpu, 0x80017A, (uint16_t)(0xC0 | (bits >> i & 1)), 5, 1);
    for (int i = 0; i < 17; i++) {  /* the dummy 0, then 16 bits */
        v = v << 1 | (m68k_read(&m.cpu, 0x80017A, 5, 3) & 1);
        m68k_write(&m.cpu, 0x80017A, 0x80, 5, 1), m68k_write(&m.cpu, 0x80017A, 0xC0, 5, 1);
    }
    assert(v == 0x1234);
    assert(m.cpsb[0x3A >> 1] == 0);  /* the port is the EEPROM's, not a CPS-B register */
    prog_game.init = CPS1_INIT_NONE;
}

/* ---- the bootlegs' inits (MAME's init functions) ---- */

static void with_init(uint8_t init) {
    boot_program();
    prog_game.init = init;
    cps1_init(&m, &prog_rom);
}

static void test_init_sf2hack_dsw(void) {  /* the DIP switches on both bytes */
    with_init(CPS1_INIT_SF2HACK);
    m.dip[1] = 0xF4;
    assert(m68k_read(&m.cpu, 0x80001C, 5, 3) == 0xF4F4);
    cps1_set_input(&m, 0, PAD_START);
    assert(m68k_read(&m.cpu, 0x800018, 5, 3) == (uint16_t)(0xEF << 8 | 0xEF));
    prog_game.init = CPS1_INIT_NONE;
    cps1_init(&m, &prog_rom);
    m.dip[1] = 0xF4;
    assert(m68k_read(&m.cpu, 0x80001C, 5, 3) == 0xF4FF);  /* the boards: the high byte */
}

static void test_init_sf2thndr_mirror(void) {  /* the CPS-B also at $8001C0 */
    with_init(CPS1_INIT_SF2THNDR);
    m68k_write(&m.cpu, 0x8001C0 + 0x2E, 0x1234, 5, 3);
    assert(m.cpsb[0x2E >> 1] == 0x1234 && m68k_read(&m.cpu, 0x800140 + 0x20, 5, 3) == 0x0004 &&
           m68k_read(&m.cpu, 0x8001C0 + 0x20, 5, 3) == 0x0004);
    prog_game.init = CPS1_INIT_NONE;
}

static void test_init_prot_reads(void) {  /* MAME's values at MAME's addresses; elsewhere in the range 0 */
    with_init(CPS1_INIT_SF2RB);
    assert(m68k_read(&m.cpu, 0x201200, 5, 3) == 0x0002 && m68k_read(&m.cpu, 0x281200, 5, 3) == 0x0040 &&
           m68k_read(&m.cpu, 0x201202, 5, 3) == 0);
    with_init(CPS1_INIT_SF2RB2);
    assert(m68k_read(&m.cpu, 0x201200, 5, 3) == 0x0000 && m68k_read(&m.cpu, 0x281200, 5, 3) == 0x0040);
    with_init(CPS1_INIT_SF2DONGB);
    assert(m68k_read(&m.cpu, 0x180000, 5, 3) == 0x0210 && m68k_read(&m.cpu, 0x1F7040, 5, 3) == 0x0210 &&
           m68k_read(&m.cpu, 0x180002, 5, 3) == 0);
    with_init(CPS1_INIT_SF2CEBLP);  /* a latch written at $5762B0, answered at $57A2B0 */
    m68k_write(&m.cpu, 0x5762B0, 0x0004, 5, 3);
    assert(m68k_read(&m.cpu, 0x57A2B0, 5, 3) == 0x0408);
    m68k_write(&m.cpu, 0x5762B0, 0x0000, 5, 3);
    assert(m68k_read(&m.cpu, 0x57A2B0, 5, 3) == 0x1992);
    with_init(CPS1_INIT_PANG3B4);
    m68k_write(&m.cpu, 0x5762B0, 0x0005, 5, 3);
    assert(m68k_read(&m.cpu, 0x57A2B0, 5, 3) == 0x0025);
    m68k_write(&m.cpu, 0x5762B0, 0x0017, 5, 3);
    assert(m68k_read(&m.cpu, 0x57A2B0, 5, 3) == 0x7321);
    with_init(CPS1_INIT_DINOHUNT);
    cps1_set_input(&m, 2, PAD_UP);
    assert(m68k_read(&m.cpu, 0xF18000, 5, 3) == 0x00FF && m68k_read(&m.cpu, 0xFC0000, 5, 3) == (uint8_t)~0x08);
    prog_game.init = CPS1_INIT_NONE;
}

static void test_init_gfx_bitswap(void) {  /* sf2rk: graphics bits 0 and 7 swapped, but $400000-$47FFFF */
    static uint8_t gfx_rom[0x600000];
    gfx_rom[0x000010] = 0x81 ^ 0x01, gfx_rom[0x400010] = 0x01, gfx_rom[0x480010] = 0x80;
    cps1_sf2rk_descramble(gfx_rom, sizeof gfx_rom);
    assert(gfx_rom[0x000010] == 0x01 && gfx_rom[0x400010] == 0x01 && gfx_rom[0x480010] == 0x01);
}

/* ---- the 93C46 serial EEPROM ---- */

static uint64_t ee_now;  /* microseconds */
static void ee_bit(Eeprom93c46 *e, int di) {  /* one bit clocked in */
    eeprom_write_lines(e, 1, 0, di, ee_now), eeprom_write_lines(e, 1, 1, di, ee_now), ee_now += 2;
}
static void ee_command(Eeprom93c46 *e, unsigned bits, int n) {  /* CS up, then n bits, high first */
    eeprom_write_lines(e, 0, 0, 0, ee_now), eeprom_write_lines(e, 1, 0, 0, ee_now), ee_now += 2;
    for (int i = n - 1; i >= 0; i--) ee_bit(e, bits >> i & 1);
}
static unsigned ee_read(Eeprom93c46 *e, unsigned cmd, int n, int bits) {  /* a READ: the dummy 0, then the cell */
    ee_command(e, cmd, n);
    unsigned v = 0;
    for (int i = 0; i <= bits; i++) v = v << 1 | (unsigned)eeprom_do(e, ee_now), ee_bit(e, 0);
    assert(v >> bits == 0);  /* the dummy 0 */
    eeprom_write_lines(e, 0, 0, 0, ee_now);
    return v;
}

static void test_eeprom_write_read(void) {  /* 16 bits: start, opcode 2 bits, address 6 bits */
    static Eeprom93c46 e;
    eeprom_init(&e, 0);
    ee_command(&e, 0x130, 9);                          /* EWEN: 1 00 11xxxx */
    ee_command(&e, 0x145, 9);                          /* WRITE 5: 1 01 000101 */
    for (int i = 15; i >= 0; i--) ee_bit(&e, 0x1234 >> i & 1);
    eeprom_write_lines(&e, 0, 0, 0, ee_now), eeprom_write_lines(&e, 1, 0, 0, ee_now);
    assert(eeprom_do(&e, ee_now) == 0);                /* busy: 1.75 ms */
    ee_now += 1750;
    assert(eeprom_do(&e, ee_now) == 1);                /* ready */
    assert(ee_read(&e, 0x185, 9, 16) == 0x1234);       /* READ 5: 1 10 000101; the dummy 0 leads */
    assert(e.data[10] == 0x34 && e.data[11] == 0x12);  /* MAME's layout: cells little-endian */
}

static void test_eeprom_protected(void) {  /* WRITE before EWEN changes nothing */
    static Eeprom93c46 e;
    eeprom_init(&e, 0);
    ee_command(&e, 0x145, 9);
    for (int i = 15; i >= 0; i--) ee_bit(&e, 0x1234 >> i & 1);
    eeprom_write_lines(&e, 0, 0, 0, ee_now);
    ee_now += 2000;
    assert(ee_read(&e, 0x185, 9, 16) == 0xFFFF);
}

static void test_eeprom_org8(void) {  /* 8 bits: address 7 bits, byte cells */
    static Eeprom93c46 e;
    eeprom_init(&e, 1);
    ee_command(&e, 0x260, 10);                         /* EWEN: 1 00 11xxxxx */
    ee_command(&e, 0x2FF, 10);                         /* WRITE 127: 1 01 1111111 */
    for (int i = 7; i >= 0; i--) ee_bit(&e, 0xA5 >> i & 1);
    eeprom_write_lines(&e, 0, 0, 0, ee_now);
    ee_now += 2000;
    assert(ee_read(&e, 0x37F, 10, 8) == 0xA5 && e.data[127] == 0xA5);
    ee_command(&e, 0x3FF, 10);                         /* ERASE 127: 1 11 1111111 */
    eeprom_write_lines(&e, 0, 0, 0, ee_now);
    ee_now += 2000;
    assert(ee_read(&e, 0x37F, 10, 8) == 0xFF);
}

/* ---- save states ---- */

static Cps1 m2;

static void state_scene(void) {  /* the 68000's VBlank program and the Z80 with the YM2151's timer IRQ */
    static const uint8_t code[] = {
        0x31, 0x00, 0xD8, 0xED, 0x56, 0x3E, 0x10, 0x32, 0x00, 0xF0, 0x3E, 0x80, 0x32, 0x01, 0xF0,
        0x3E, 0x14, 0x32, 0x00, 0xF0, 0x3E, 0x15, 0x32, 0x01, 0xF0, 0xFB, 0x18, 0xFE};
    static const uint8_t irq[] = {0x21, 0x01, 0xD0, 0x34, 0x3E, 0x14, 0x32, 0x00, 0xF0, 0x3E, 0x15, 0x32, 0x01, 0xF0, 0xFB, 0xC9};
    boot_sound(code, sizeof code);
    memcpy(zrom + 0x38, irq, sizeof irq);
    cps1_init(&m, &prog_rom);
}

static void test_state_roundtrip(void) {
    static int16_t a[CPS1_SND_BUF], b[CPS1_SND_BUF];
    static uint16_t frame[CPS1_WIDTH * CPS1_HEIGHT];
    state_scene();
    for (int i = 0; i < 30; i++) cps1_frame(&m), cps1_take_sound(&m, a, CPS1_SND_BUF);
    m68k_write(&m.cpu, 0x800180, 0x0033, 5, 1);   /* a command still waiting for the Z80 */
    assert(cps1_state_save(&m, "cps1_test.state") == 0);
    int na = 0;
    for (int i = 0; i < 20; i++) cps1_frame(&m), na += cps1_take_sound(&m, a + na, CPS1_SND_BUF - na);
    memcpy(frame, m.frame, sizeof frame);
    cps1_init(&m2, &prog_rom);
    char err[128];
    assert(cps1_state_load(&m2, "cps1_test.state", err, sizeof err) == 0);
    int nb = 0;
    for (int i = 0; i < 20; i++) cps1_frame(&m2), nb += cps1_take_sound(&m2, b + nb, CPS1_SND_BUF - nb);
    assert(na == nb && memcmp(a, b, (size_t)na * sizeof *a) == 0);
    assert(memcmp(frame, m2.frame, sizeof frame) == 0);
    assert(m2.frames == m.frames && m2.z80_ram[1] == m.z80_ram[1]);
}

static void test_state_refused(void) {
    static Cps1 before;
    char err[128] = "";
    state_scene();
    for (int i = 0; i < 3; i++) cps1_frame(&m);
    assert(cps1_state_save(&m, "cps1_test.state") == 0);
    FILE *f = fopen("cps1_test.state", "rb");
    static uint8_t buf[sizeof(Cps1) + 4096];  /* and the PNG around it */
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    prog_game.id = "other";                        /* another game's state */
    memcpy(&before, &m, sizeof m);
    assert(cps1_state_load(&m, "cps1_test.state", err, sizeof err) == 1 && strstr(err, "another game"));
    assert(memcmp(&before, &m, sizeof m) == 0);
    prog_game.id = "prog";
    f = fopen("cps1_test.state", "wb"), fwrite(buf, 1, n / 2, f), fclose(f);  /* cut short */
    assert(cps1_state_load(&m, "cps1_test.state", err, sizeof err) == 1 && memcmp(&before, &m, sizeof m) == 0);
    buf[0] ^= 1;                                   /* a wrong magic */
    f = fopen("cps1_test.state", "wb"), fwrite(buf, 1, n, f), fclose(f);
    assert(cps1_state_load(&m, "cps1_test.state", err, sizeof err) == 1 && memcmp(&before, &m, sizeof m) == 0);
    buf[0] ^= 1;
    buf[n / 2] ^= 0x40;                            /* damaged inside, the right length */
    f = fopen("cps1_test.state", "wb"), fwrite(buf, 1, n, f), fclose(f);
    assert(cps1_state_load(&m, "cps1_test.state", err, sizeof err) == 1 && memcmp(&before, &m, sizeof m) == 0);
    remove("cps1_test.state");
}

int main(void) {
    make_test_game();
    test_layouts();
    test_missing();
    test_detector();
    test_vblank();
    test_inputs();
    test_cpsb();
    test_unmapped();
    test_cpsb_high();
    test_byte_writes();
    test_palette();
    test_scroll1_tile();
    test_scroll2_tile();
    test_row_scroll();
    test_scroll3_tile();
    test_sprite_flip();
    test_priority();
    test_priority_none();
    test_gfx_mapper();
    test_layout_gfx8();
    test_mapper_wrap();
    test_continue();
    test_load32();
    test_flip();
    test_stars();
    test_rotate();
    test_opm_pitch();
    test_opm_octave();
    test_opm_timer_a();
    test_opm_timer_b();
    test_opm_release();
    test_opm_sustain_hold();
    test_opm_lfo_rate();
    test_opm_carriers_sum();
    test_oki_decode();
    test_oki_status();
    test_oki_stop();
    test_oki_as_mame();
    test_oki_bad_phrase();
    test_latch();
    test_bank();
    test_ym_irq();
    test_sound_buffer();
    test_clock_12mhz();
    test_recomp_gate();
    test_recomp_state();
    test_recomp_embedded();
    test_in2_port();
    test_dip_defaults();
    test_dip_choices();
    test_dial();
    test_clone_parent();
    test_match_order();
    test_chip_elsewhere();
    test_name_partial();
    test_state_roundtrip();
    test_state_refused();
    test_kabuki();
    test_eeprom_write_read();
    test_eeprom_protected();
    test_eeprom_org8();
    test_qsound_as_mame();
    test_qsound_sharedram();
    test_qsound_irq();
    test_qsound_bank();
    test_qsound_needs_zip();
    test_qsound_eeprom_state();
    test_pang3_decrypt();
    test_pang3_eeprom();
    test_init_sf2hack_dsw();
    test_init_sf2thndr_mirror();
    test_init_prot_reads();
    test_init_gfx_bitswap();
    puts("cps1_tests: ok");
    return 0;
}
