/* pce_machine_test: a HuCard made here (no game needed) that sets up the
 * VCE, a background tile and the display, and counts the VDC's vblank and
 * the timer's interrupts. Checks the picture's pixels and the counts. */
#include <stdio.h>
#include <string.h>

#include "pce.h"

static const uint8_t CODE[] = {  /* at $E000 */
    0x78, 0xD4,                          /* SEI; CSH */
    0xA9, 0xFF, 0x53, 0x01,              /* MPR0 = $FF: I/O at $0000 */
    0xA9, 0xF8, 0x53, 0x02,              /* MPR1 = $F8: RAM at $2000 */
    0x9C, 0x02, 0x04, 0x9C, 0x03, 0x04,  /* VCE address 0 */
    0xA9, 0x38, 0x8D, 0x04, 0x04, 0x9C, 0x05, 0x04,  /* colour 0: red */
    0xA9, 0x07, 0x8D, 0x04, 0x04, 0x9C, 0x05, 0x04,  /* colour 1: blue */
    0x03, 0x00, 0x13, 0x00, 0x23, 0x00,  /* MAWR = 0 */
    0x03, 0x02, 0x13, 0x00, 0x23, 0x01,  /* BAT[0] = tile $100 */
    0x03, 0x00, 0x13, 0x00, 0x23, 0x10,  /* MAWR = $1000: tile $100 */
    0x03, 0x02,                          /* its 8 rows: plane 0 all set */
    0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00,
    0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00, 0x13, 0xFF, 0x23, 0x00,
    0x03, 0x0B, 0x13, 0x1F, 0x23, 0x00,  /* HDR: 256 wide */
    0x03, 0x0C, 0x13, 0x02, 0x23, 0x0F,  /* VPR: VSW 2, VDS 15 */
    0x03, 0x0D, 0x13, 0xEF, 0x23, 0x00,  /* VDW: 240 lines */
    0x03, 0x05, 0x13, 0x88, 0x23, 0x00,  /* CR: background, vblank interrupt */
    0xA9, 0x01, 0x8D, 0x00, 0x0C, 0x8D, 0x01, 0x0C,  /* timer: reload 1, on */
    0x9C, 0x02, 0x14,                    /* no interrupt disabled */
    0x58, 0x80, 0xFE,                    /* CLI; BRA * */
};
static const uint8_t VBLANK[] = {0xAD, 0x00, 0x00, 0xEE, 0x00, 0x20, 0x40};  /* LDA $0000; INC $2000; RTI */
static const uint8_t TIMER[] = {
    0xA9, 0x04, 0x8D, 0x02, 0x14, 0x58,  /* mask timer; CLI */
    0x9C, 0x02, 0x14, 0x9C, 0x03, 0x14,  /* unmask; acknowledge before re-entry */
    0xEE, 0x01, 0x20, 0x40,              /* INC $2001; RTI */
};

static uint8_t rom[0x2000];
static Pce m;

/* The I/O port as games read it: raise CLR, then for each pad SEL high
 * (directions) and SEL low (buttons). */
static void port(unsigned v) { huc6280_write(&m.cpu, 0x1FF000, (uint8_t)v); }
static unsigned nibble(unsigned sel) {
    port(sel);
    return ~huc6280_read(&m.cpu, 0x1FF000) & 15;
}
static void scan(uint16_t *pads, int n) {
    port(1);
    port(3);
    port(3);  /* held: one edge only */
    for (int i = 0; i < n; i++) {
        unsigned directions = nibble(1);
        pads[i] = (uint16_t)(directions << 4 | nibble(0));
    }
}

int main(void) {
    int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)
    memcpy(rom, CODE, sizeof CODE);
    memcpy(rom + 0x100, VBLANK, sizeof VBLANK);
    memcpy(rom + 0x120, TIMER, sizeof TIMER);
    rom[0x1FF8] = 0x00, rom[0x1FF9] = 0xE1;  /* IRQ1 (VDC) */
    rom[0x1FFA] = 0x20, rom[0x1FFB] = 0xE1;  /* timer */
    rom[0x1FFE] = 0x00, rom[0x1FFF] = 0xE0;  /* reset */
    CHECK(pce_load(&m, rom, sizeof rom) == 0);
    pce_frame(&m, 0);
    pce_frame(&m, 0);

    /* one vblank a frame: the set-up is done long before the first one */
    CHECK(m.ram[0] == 2);
    /* the timer: every 2 x 1,024 fast cycles, 6,144 master clocks; two frames hold 116.9 */
    CHECK(m.ram[1] >= 110 && m.ram[1] <= 117);
    /* The display starts 2 + 1 + 15 + 2 = 20 lines after vsync and the picture at line 22
     * (PCE_FIRST_LINE): rows 0-5 are the tile's rows 2-7, row 6 the next row of tiles. */
    const uint32_t *row = &m.video.frame[0];
    CHECK(m.video.width == 256);
    CHECK(row[0] == 0x0000FF && row[7] == 0x0000FF);  /* the tile, colour 1 */
    CHECK(row[8] == 0xFF0000);                       /* BAT[1]: tile 0 is blank here: the backdrop */
    CHECK(m.video.frame[5 * PCE_MAX_WIDTH] == 0x0000FF && m.video.frame[6 * PCE_MAX_WIDTH] == 0xFF0000);
    CHECK(m.video.frame[241 * PCE_MAX_WIDTH] == 0);  /* line 0, in vsync: the border, black */
    pce_video_line(&m.video, m.video.start - 2);
    CHECK(m.video.raster == 64);
    pce_vdc_write(&m.video, 0, 8);  /* BYR */
    pce_vdc_write(&m.video, 2, 5);
    CHECK(m.video.bg_y == 5);
    pce_video_line(&m.video, m.video.start - 1);
    CHECK(m.video.raster == 65 && m.video.bg_y == 5);
    uint16_t got[6];
    for (int i = 0; i < 5; i++) m.pads[i] = (uint16_t)(0x21 + i * 0x11);
    for (int i = 0; i < 3; i++) CHECK(nibble(1) == 2 && nibble(0) == 1);  /* no CLR yet: pad 1 only */
    for (int twice = 0; twice < 2; twice++) {
        scan(got, 6);
        for (int i = 0; i < 5; i++) CHECK(got[i] == 0x21 + i * 0x11);
        CHECK(got[5] == 0);  /* past the last pad */
    }
    m.six = 1, m.six_scan = 0;
    m.pads[0] = PCE_PAD_III | PCE_PAD_VI | PCE_PAD_I;
    scan(got, 1);
    CHECK(got[0] == 0xF9);  /* the extra buttons: all directions, VI and III */
    scan(got, 1);
    CHECK(got[0] == PCE_PAD_I);
    /* a state keeps Street Fighter II's bank, the backup RAM and the tap, not the settings */
    static uint8_t big[0x280000];
    const char *path = "pce_machine_test.state";
    char err[64];
    memcpy(big, rom, sizeof rom);
    pce_free(&m);
    CHECK(pce_load(&m, big, sizeof big) == 0);
    huc6280_write(&m.cpu, 0x1FF2, 0);
    port(1), port(3), port(1);
    m.bram[5] = 0x77;
    m.japan = 1;
    pce_frame(&m, 0);
    CHECK(pce_state_save(&m, path) == 0);
    huc6280_write(&m.cpu, 0x1FF0, 0);
    m.bram[5] = 0, m.tap = 4, m.japan = 0, m.six = 1;
    m.line = 5;
    CHECK(pce_state_load(&m, path, err, sizeof err) == 0);
    CHECK(m.sf2 == 3 && m.cpu.read_map[0x40] == m.rom + 3 * 0x80000);
    CHECK(m.bram[5] == 0x77 && m.tap == 0 && m.line == 0 && !m.japan && m.six);
    remove(path);
    CHECK(pce_state_load(&m, path, err, sizeof err) == -1);
    /* misses: what the file lists stays, nothing is written without news */
    const char *list = "pce_machine_test.misses";
    static uint8_t slots[(sizeof big / 0x2000) << 16];
    char text[128] = {0};
    m.misses = slots;
    FILE *f = fopen(list, "w");
    if (f) fputs("MISS $E010 page 1\nMISS $FFFFF page 0\nMISS $E000 page 999\n", f), fclose(f);
    slots[pce_code_index(1, 0xE010)] = 1;
    CHECK(pce_misses_save(&m, list) == 0);
    if ((f = fopen(list, "r"))) { CHECK(fread(text, 1, sizeof text - 1, f) == 57); fclose(f); }
    slots[pce_code_index(2, 0x4000)] = 1;
    CHECK(pce_misses_save(&m, list) == 0);
    memset(text, 0, sizeof text);
    if ((f = fopen(list, "r"))) { CHECK(fread(text, 1, sizeof text - 1, f) > 0); fclose(f); }
    CHECK(!strcmp(text, "MISS $E010 page 1\nMISS $4000 page 2\n"));
    remove(list);
    m.misses = NULL;
    pce_free(&m);
    CHECK(pce_load_card(&m, rom, sizeof rom, "fixture.SGX") == 0 && m.sgx.enabled);
    for (unsigned bank = 0; bank < 4; bank++)
        m.cpu.write_map[0xF8 + bank][12] = (uint8_t)bank;
    for (unsigned bank = 0; bank < 4; bank++)
        CHECK(m.cpu.read_map[0xF8 + bank][12] == bank);
    huc6280_write(&m.cpu, 0x1FE00E, 1);
    huc6280_st(&m.cpu, 0x1FE000, 5);
    huc6280_st(&m.cpu, 0x1FE002, 0x80);
    CHECK(m.sgx.video.reg[5] == 0x80 && m.video.reg[5] == 0);
    huc6280_write(&m.cpu, 0x1FE000, 5);
    huc6280_write(&m.cpu, 0x1FE002, 0x80);
    CHECK(m.video.reg[5] == 0x80);
    m.video.status = 4;
    m.sgx.video.status = 4;
    CHECK(huc6280_read(&m.cpu, 0x1FE010) & 4);
    CHECK(huc6280_read(&m.cpu, 0x1FF403) & HUC_IRQ1);
    CHECK(huc6280_read(&m.cpu, 0x1FE000) & 4);
    CHECK(!(huc6280_read(&m.cpu, 0x1FF403) & HUC_IRQ1));

    m.video.start = m.sgx.video.start = PCE_FIRST_LINE;
    m.video.end = m.sgx.video.end = PCE_FIRST_LINE + 1;
    m.video.reg[11] = m.sgx.video.reg[11] = 31;
    m.video.vram[0] = m.sgx.video.vram[0] = 1;
    m.video.vram[16] = 0xFF;
    m.sgx.video.vram[16] = 0xFF00;
    m.video.rgb[1] = 0xFF0000;
    m.video.rgb[2] = 0x0000FF;
    huc6280_write(&m.cpu, 0x1FE009, 0x21);
    huc6280_write(&m.cpu, 0x1FE00A, 68);  /* first four pixels inside window 1 */
    pce_video_mix_line(&m.video, &m.sgx.video, m.sgx.vpc, PCE_FIRST_LINE);
    CHECK(m.video.frame[3] == 0xFF0000 && m.video.frame[4] == 0x0000FF);
    CHECK(pce_state_save(&m, path) == 0);
    m.sgx.video.reg[5] = 0;
    m.sgx.ram[2][12] = 0;
    CHECK(pce_state_load(&m, path, err, sizeof err) == 0);
    CHECK(m.sgx.video.reg[5] == 0x80 && m.cpu.read_map[0xFB][12] == 3 && m.sgx.vpc[2] == 68);
    remove(path);
    if (!failures) puts("pce machine: all checks passed");
    pce_free(&m);
    return failures != 0;
}
