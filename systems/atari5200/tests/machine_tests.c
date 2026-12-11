#include "machine.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

static A52Machine machine;
static uint8_t bios[2048], rom[40960], super[65536 + 16];

static uint8_t video_read(void *bus, uint16_t address) {
    return ((uint8_t *)bus)[address & 0x3fff];
}

static void video_setup(unsigned instruction) {
    memset(&machine, 0, sizeof machine);
    machine.video.reg[0] = 0x22;
    machine.video.reg[9] = 4;
    machine.video.list = 0x200;
    machine.ram[0x200] = (uint8_t)(instruction | 0x40); /* LMS $0300. */
    machine.ram[0x202] = 3;
    machine.ram[0x203] = 0x41;
    machine.ram[0x205] = 2;
    machine.gtia.reg[0x16] = 0x24;
    machine.gtia.reg[0x17] = 0x0e;
    machine.gtia.reg[0x18] = 0x32;
}

static unsigned video_line(unsigned row) { /* the line's fetches, then all of its pixels */
    unsigned clocks = a52_antic_line(&machine.video, &machine.gtia, A52_FIRST_LINE + row,
                                     video_read, machine.ram, 15, &machine.cpu.nmi);
    a52_antic_draw(&machine.video, &machine.gtia, video_read, machine.ram, A52_WIDTH);
    return clocks;
}

static int player_missile_vdelay(void) {
    video_setup(0x0e);
    machine.video.reg[0] = 0x39; /* One-line P/M DMA. */
    machine.video.reg[7] = 0x20;
    machine.gtia.reg[0x1d] = 3;
    machine.gtia.reg[0x1c] = 0x5a; /* Players 0 and 2, missiles 1 and 3. */

    for (unsigned row = 0; row < 3; ++row) {
        unsigned line = A52_FIRST_LINE + row;
        uint8_t value = row == 1 ? 0x55 : 0xff;
        for (unsigned block = 3; block <= 7; ++block)
            machine.ram[0x2000 + block * 256 + line] = value;
        video_line(row);
        for (unsigned player = 0; player < 4; ++player) {
            uint8_t expected = player & 1 ? value : row ? 0x55 : 0;
            CHECK(machine.gtia.graphics[player] == expected);
        }
        CHECK(machine.gtia.graphics[4] == (row == 0 ? 0x33 : row == 1 ? 0x55 : 0x77));
    }
    return 0;
}

static int mode3_descenders(void) {
    video_setup(3);
    machine.ram[0x300] = 0x60;
    for (unsigned i = 0; i < 8; ++i) machine.ram[0x700 + i] = (uint8_t)(0x80 >> i);
    for (unsigned row = 0; row < 10; ++row) {
        video_line(row);
        for (unsigned x = 0; x < 8; ++x)
            CHECK(machine.video.frame[row][32 + x] == (row >= 2 && x == (row & 7) ? 0x3e : 0x32));
    }
    return 0;
}

static int bitmap_dma_replay(void) {
    for (unsigned mode = 8; mode <= 13; ++mode) {
        if (mode == 12) continue; /* A one-scanline instruction has no replay. */
        video_setup(mode);
        machine.ram[0x300] = 0x40;
        unsigned fetch = video_line(0);
        CHECK(fetch > 12);
        machine.ram[0x300] = 0xff;
        CHECK(video_line(1) == 9);
        CHECK(!memcmp(machine.video.frame[0], machine.video.frame[1], A52_WIDTH));
    }
    return 0;
}

static int hires_collisions(void) {
    const unsigned modes[] = {2, 3, 15};
    for (unsigned i = 0; i < sizeof modes / sizeof *modes; ++i) {
        video_setup(modes[i]);
        a52_gtia_write(&machine.gtia, 0, 48);
        a52_gtia_write(&machine.gtia, 4, 48);
        a52_gtia_write(&machine.gtia, 0x0d, 0x80);
        a52_gtia_write(&machine.gtia, 0x11, 2);
        a52_gtia_write(&machine.gtia, 0x12, 0x6a);
        a52_gtia_write(&machine.gtia, 0x1b, 4);
        video_line(0);
        CHECK(machine.video.frame[0][32] == 0x32);
        CHECK(a52_gtia_read(&machine.gtia, 4, 15) == 0);
        CHECK(a52_gtia_read(&machine.gtia, 0, 15) == 0);
        machine.ram[modes[i] == 15 ? 0x300 : 0x400] = 0x40;
        machine.video.list = 0x200;
        video_line(0);
        CHECK(a52_gtia_read(&machine.gtia, 4, 15) == 4);
        CHECK(a52_gtia_read(&machine.gtia, 0, 15) == 4);
    }
    return 0;
}

static int special_text_modes(void) {
    for (unsigned mode = 2; mode <= 3; ++mode) {
        video_setup(mode);
        machine.gtia.reg[0x1a] = 0x20;
        machine.gtia.reg[0x1b] = 0x40;
        machine.ram[0x400] = 0xab;
        video_line(0);
        for (unsigned x = 0; x < 8; ++x)
            CHECK(machine.video.frame[0][32 + x] == (x < 4 ? 0x2a : 0x2b));
    }
    return 0;
}

static int vertical_scroll_edges(void) {
    video_setup(0x2f);
    machine.video.reg[5] = 13;
    machine.ram[0x203] = 0x00; /* A blank instruction terminates the scroll region. */
    machine.ram[0x204] = 0x41;
    machine.ram[0x205] = 0;
    machine.ram[0x206] = 2;
    machine.ram[0x300] = 0x80;
    for (unsigned row = 0; row < 4; ++row) {
        video_line(row);
        CHECK(machine.video.frame[row][32] == 0x3e);
    }
    for (unsigned row = 4; row < 18; ++row) {
        video_line(row);
        CHECK(machine.video.frame[row][32] == 0);
        CHECK(machine.video.list == 0x204);
    }
    video_line(18);
    CHECK(machine.video.list == 0x200);
    return 0;
}

static int dma_halts_writes(void) {
    CHECK(a52_init(&machine, rom, 8192, bios, sizeof bios) == 0);
    machine.cpu.bus_pending = 0;
    machine.cycle = 20;
    memset(machine.steal, 0, sizeof machine.steal);
    machine.steal[20] = machine.steal[21] = machine.steal[22] = 1; /* three of ANTIC's cycles */
    machine.wsync = 1;
    cpu_write(&machine.cpu, 0x10, 0x42);
    CHECK(machine.cycle == 24);
    CHECK(machine.wsync == 1 && machine.ram[0x10] == 0x42);
    return 0;
}

static uint8_t mode2(void *bus, uint16_t address) { (void)bus, (void)address; return 0x02; }

/* The cycles ANTIC takes, as the Altirra Hardware Reference Manual's 4.14 has them. */
static int dma_cycles(void) {
    A52Antic a;
    uint8_t steal[A52_CYCLES];
    unsigned count = 0;
    memset(&a, 0, sizeof a);
    a52_antic_dma(&a, 0, mode2, NULL, steal); /* vertical blank: refresh only, 25 to 57 */
    for (unsigned c = 0; c < A52_CYCLES; ++c) count += steal[c];
    CHECK(count == 9 && steal[25] && steal[57] && !steal[24] && !steal[61]);
    /* A normal-width mode 2 line's first scan line: the instruction at 1, names
     * from 18 to 96 and data from 21 to 99, every 2 cycles; one refresh deferred
     * to the first free cycle, 98, and the rest dropped. */
    a.reg[0] = 0x22, a.remaining = 0, a.waiting = 0;
    a52_antic_dma(&a, 40, mode2, NULL, steal);
    count = 0;
    for (unsigned c = 0; c < A52_CYCLES; ++c) count += steal[c];
    CHECK(steal[1] && steal[18] && steal[21] && steal[96] && steal[99] && steal[98] && !steal[100] && !steal[19]);
    CHECK(count == 1 + 40 + 40 + 1);
    /* Its next scan lines: data only, the refreshes in between. */
    a.instruction = 0x02, a.remaining = 7;
    a52_antic_dma(&a, 41, mode2, NULL, steal);
    count = 0;
    for (unsigned c = 0; c < A52_CYCLES; ++c) count += steal[c];
    CHECK(count == 40 + 9 && !steal[1] && !steal[18] && steal[21]);
    /* Wide: playfield stops at 105; the deferred refresh is pushed to 106. */
    a.reg[0] = 0x23, a.remaining = 0;
    a52_antic_dma(&a, 40, mode2, NULL, steal);
    CHECK(steal[105] && steal[106]);
    for (unsigned c = 107; c < A52_CYCLES; ++c) CHECK(!steal[c]);

    /* A wide, scrolled mode E line still advances by 48 bytes and its
     * virtual stop clears the matching clock phase (Galaxian). */
    video_setup(0x1e);
    machine.video.reg[0] = 0x23;
    machine.video.reg[4] = 14;
    video_line(0);
    CHECK(machine.video.screen == 0x330 && machine.video.dma_stop > A52_CYCLES);
    a52_antic_end_line(&machine.video, A52_FIRST_LINE);
    CHECK(machine.video.dma_carry == 0);
    return 0;
}

static int recompiler_fetch_guards(void) {
    memset(&machine, 0, sizeof machine);
    CHECK(a52_cart_init(&machine.cart, rom, sizeof rom) == 0);

    machine.cycle = 1;
    CHECK(a52_block_ready(&machine, 0x4000));
    for (unsigned cycle = 2; cycle < 8; ++cycle) {
        machine.cycle = cycle;
        CHECK(!a52_block_ready(&machine, 0x4000));
        CHECK(a52_block_ready(&machine, 0x8000));
    }
    machine.cycle = 8;
    CHECK(a52_block_ready(&machine, 0x4000));
    machine.wsync = 1;
    CHECK(!a52_block_ready(&machine, 0x4000));

    CHECK(a52_code_byte(&machine.cart, 0, 0x4ff5) >= 0);
    CHECK(a52_code_byte(&machine.cart, 0, 0x4ffa) >= 0);
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(a52_code_byte(&machine.cart, i, (uint16_t)(0x4ff6 + i)) < 0);
        CHECK(a52_code_byte(&machine.cart, i, (uint16_t)(0x5ff6 + i)) < 0);
    }
    return 0;
}

/* GTIA's special modes belong to the high-resolution modes only. */
static int special_modes(void) {
    for (unsigned mode = 4; mode < 15; ++mode) {
        static uint8_t plain[A52_WIDTH];
        for (unsigned prior = 0; prior < 4; ++prior) {
            video_setup(mode);
            memset(machine.ram + 0x300, 0x5b, 64);
            memset(machine.ram + 0x400, 0x1b, 1024);
            machine.gtia.reg[0x1b] = (uint8_t)(prior << 6);
            video_line(0);
            if (!prior) memcpy(plain, machine.video.frame[0], sizeof plain);
            else CHECK(!memcmp(plain, machine.video.frame[0], sizeof plain));
        }
    }
    return 0;
}

/* A colour written in the middle of a line shows from its colour clock on
 * (Altirra Hardware Reference Manual, Table 18: a write on cycle c from 2c-1). */
static int midline_colour(void) {
    CHECK(a52_init(&machine, rom, 8192, bios, sizeof bios) == 0);
    machine.gtia.reg[0x1a] = 0x10;
    (void)a52_antic_line(&machine.video, &machine.gtia, A52_FIRST_LINE, video_read, machine.ram, 15, &machine.cpu.nmi);
    memset(machine.steal, 0, sizeof machine.steal);
    machine.cpu.bus_pending = 0, machine.wsync = 0, machine.line = A52_FIRST_LINE, machine.cycle = 65;
    cpu_write(&machine.cpu, 0xc01a, 0x44); /* lands on cycle 66: colour clock 131, pixel (131 - 32) * 2 */
    a52_antic_draw(&machine.video, &machine.gtia, video_read, machine.ram, A52_WIDTH);
    CHECK(machine.video.frame[0][197] == 0x10 && machine.video.frame[0][198] == 0x44);
    CHECK(machine.video.frame[0][0] == 0x10 && machine.video.frame[0][A52_WIDTH - 1] == 0x44);
    return 0;
}

/* A character line's font bytes come from cycle 21 on (normal width): a CHBASE
 * written after the line starts (cycle 8) but before them is the line's. */
static int late_chbase(void) {
    video_setup(2);
    machine.ram[0x300] = 1;                         /* character 1 */
    machine.ram[0x400 + 8] = 0x00;                  /* its row 0 in the font at $0400 */
    machine.ram[0x800 + 8] = 0xff;                  /* and at $0800 */
    (void)a52_antic_line(&machine.video, &machine.gtia, A52_FIRST_LINE, video_read, machine.ram, 15, &machine.cpu.nmi);
    a52_antic_fetch(&machine.video, video_read, machine.ram, 11); /* cycle 11: none fetched yet */
    machine.video.reg[9] = 8;
    a52_antic_draw(&machine.video, &machine.gtia, video_read, machine.ram, A52_WIDTH);
    CHECK(machine.video.frame[0][32] == 0x3e);      /* lit: the new font's */
    return 0;
}

/* Rows 8 and 9 of a glyph in modes 2 and 3 show nothing, but for mode 3's descenders. */
static int blank_rows(void) {
    for (unsigned mode = 2; mode <= 3; ++mode) {
        for (unsigned row = 0; row < 10; ++row) {
            video_setup(mode | 0x20);
            memset(machine.ram + 0x400, 0xff, 8);
            machine.ram[0x300] = 0; /* not a descender */
            machine.video.reg[5] = (uint8_t)row; /* VSCROL: the first row shown */
            video_line(0);
            CHECK((machine.video.frame[0][40] == 0x3e) == (row < 8));
        }
    }
    return 0;
}

/* A JMP after a scrolled region lasts VSCROL + 1 lines and reads its address on each. */
static int scrolled_jump(void) {
    video_setup(0x20 | 14); /* one scrolled line of mode E at VSCROL 0 */
    machine.ram[0x203] = 1; /* JMP $0300 */
    machine.ram[0x204] = 0, machine.ram[0x205] = 3;
    machine.ram[0x300] = 0, machine.ram[0x301] = 4; /* where its second line reads: $0400 */
    machine.ram[0x400] = 0x41, machine.ram[0x401] = 0x23, machine.ram[0x402] = 1;
    video_line(0);
    machine.video.reg[5] = 1;
    video_line(1);
    CHECK(machine.video.list == 0x300);
    CHECK(video_line(2) == 11); /* refresh and two address bytes */
    CHECK(machine.video.list == 0x400);
    video_line(3);
    CHECK(machine.video.list == 0x123);
    return 0;
}

static int input(void) {
    static uint8_t cart[32768];
    memset(cart, 0x02, sizeof cart); /* the CPU jams: only the machine runs */
    memset(bios, 0x02, sizeof bios);
    CHECK(a52_init(&machine, cart, sizeof cart, bios, sizeof bios) == 0);
    CHECK(cpu_read(&machine.cpu, 0xe800) == 228); /* CONSOL bit 2 off: the sticks have no power */
    cpu_write(&machine.cpu, 0xc01f, 4);
    CHECK(cpu_read(&machine.cpu, 0xe800) == A52_POT_CENTER && cpu_read(&machine.cpu, 0xe807) == A52_POT_CENTER);
    machine.ram[0x10] = 0x5a; /* nothing drives the bus: the last value on it */
    CHECK(cpu_read(&machine.cpu, 0x10) == 0x5a && cpu_read(&machine.cpu, 0xd000) == 0x5a && cpu_read(&machine.cpu, 0xf000) == 0x5a);
    CHECK(cpu_read(&machine.cpu, 0xd400) == 0xff); /* ANTIC drives $FF (Acid5200 antic_default) */
    CHECK(cpu_read(&machine.cpu, 0xc015) == 0x0f); /* GTIA's unused reads (gtia_default) */
    CHECK(cpu_read(&machine.cpu, 0xe808) == 0 && cpu_read(&machine.cpu, 0xe80f) == 0xff);
    CHECK(cpu_read(&machine.cpu, 0xc010) == 1);
    /* VCOUNT takes the next line's value from cycle 111, $83 for that one cycle of the last line. */
    memset(machine.steal, 0, sizeof machine.steal);
    machine.wsync = 0, machine.line = 11, machine.cycle = 110; /* the read takes cycle 110 */
    CHECK(cpu_read(&machine.cpu, 0xd40b) == 5);
    machine.line = 11, machine.cycle = 111;
    CHECK(cpu_read(&machine.cpu, 0xd40b) == 6);
    machine.line = A52_LINES - 1, machine.cycle = 111;
    CHECK(cpu_read(&machine.cpu, 0xd40b) == 0x83);
    machine.line = A52_LINES - 1, machine.cycle = 112;
    CHECK(cpu_read(&machine.cpu, 0xd40b) == 0);
    /* POTGO starts the scan: a POT counts up a line until its stick, ALLPOT has the bits still counting. */
    {
        A52Pad pot_pads[4] = {{3, 200, 0, 0, 0}, {3, 3, 0, 0, 0}, {3, 3, 0, 0, 0}, {3, 3, 0, 0, 0}};
        a52_input(&machine, pot_pads);
        machine.line = 20, machine.cycle = 0;
        cpu_write(&machine.cpu, 0xe80f, 3); /* the scan's clock runs */
        cpu_write(&machine.cpu, 0xe80b, 0);
        for (int lines = 0; lines < 5; ++lines) {
            unsigned before = machine.line;
            while (machine.line == before) (void)cpu_read(&machine.cpu, 0x10);
        }
        CHECK(cpu_read(&machine.cpu, 0xe800) == 3 && cpu_read(&machine.cpu, 0xe801) == 5);
        CHECK(cpu_read(&machine.cpu, 0xe808) == 0x02); /* only POT1 (200) still counting */
        for (int lines = 0; lines < 230; ++lines) {
            unsigned before = machine.line;
            while (machine.line == before) (void)cpu_read(&machine.cpu, 0x10);
        }
        CHECK(cpu_read(&machine.cpu, 0xe801) == 200 && cpu_read(&machine.cpu, 0xe808) == 0);
        const A52Pad rest = {A52_POT_CENTER, A52_POT_CENTER, 0, 0, 0};
        const A52Pad rest_pads[4] = {rest, rest, rest, rest};
        a52_input(&machine, rest_pads);
        machine.line = 0, machine.cycle = 0; /* a whole frame for the checks below */
    }
    A52Pad pads[4] = {{A52_POT_MIN, A52_POT_MAX, 1, 0, 0x39}, {A52_POT_CENTER, A52_POT_CENTER, 0, 1, 0},
                      {A52_POT_CENTER, A52_POT_CENTER, 0, 0, 0}, {A52_POT_CENTER, A52_POT_CENTER, 0, 0, 0}};
    a52_input(&machine, pads);
    CHECK(cpu_read(&machine.cpu, 0xe800) == A52_POT_MIN && cpu_read(&machine.cpu, 0xe801) == A52_POT_MAX);
    CHECK(cpu_read(&machine.cpu, 0xc010) == 0 && cpu_read(&machine.cpu, 0xc011) == 1);
    /* The keypad, as the Altirra Hardware Reference Manual has POKEY's scan. With
     * debounce on (SKCTL 3) a 5200 key's four codes look like four keys: never
     * reported. */
    cpu_write(&machine.cpu, 0xe80f, 3);
    cpu_write(&machine.cpu, 0xe80e, POKEY_IRQ_KEY | POKEY_IRQ_BREAK);
    cpu_write(&machine.cpu, 0xc01f, 4); /* the first controller's keypad */
    a52_frame(&machine);
    CHECK(machine.sample_count > 700);
    CHECK(cpu_read(&machine.cpu, 0xe80f) == 0xff && (cpu_read(&machine.cpu, 0xe80e) & 0x40));
    /* Debounce off (SKCTL 2): Start ($18-$1B, $38-$3B) reads $19 and $39 by
     * turns, and interrupts again while held; down for two lines of 32. */
    cpu_write(&machine.cpu, 0xe80f, 2);
    int seen19 = 0, seen39 = 0, other = 0, irqs = 0, down = 0, up = 0;
    for (unsigned line = 0; line < 3 * A52_LINES; ++line) {
        cpu_write(&machine.cpu, 0xe80e, 0);
        cpu_write(&machine.cpu, 0xe80e, POKEY_IRQ_KEY);
        unsigned before = machine.line;
        while (machine.line == before) (void)cpu_read(&machine.cpu, 0x10);
        const uint8_t code = cpu_read(&machine.cpu, 0xe809);
        if (seen19 || seen39) other |= code != 0x19 && code != 0x39; /* before the first: power-on's */
        seen19 |= code == 0x19, seen39 |= code == 0x39;
        irqs += !(cpu_read(&machine.cpu, 0xe80e) & 0x40);
        cpu_read(&machine.cpu, 0xe80f) & 4 ? ++up : ++down;
    }
    CHECK(seen19 && seen39 && !other);
    CHECK(irqs >= 3 * A52_LINES / 32 - 2 && irqs <= 3 * A52_LINES / 32 + 2);
    CHECK(down >= 3 * A52_LINES / 16 - 4 && down <= 3 * A52_LINES / 16 + 4 && up > down);
    /* A key reported at a line's end interrupts from the next cycle on. */
    cpu_write(&machine.cpu, 0xe80e, 0);
    cpu_write(&machine.cpu, 0xe80e, POKEY_IRQ_KEY);
    machine.scan = 0x19, machine.key_state = 1;
    machine.line = 64, machine.cycle = 113, machine.wsync = 0;
    memset(machine.steal, 0, sizeof machine.steal);
    (void)cpu_read(&machine.cpu, 0x10);
    CHECK(!machine.cpu.irq && machine.cpu.bus_budget == 0);
    (void)cpu_read(&machine.cpu, 0x10);
    CHECK(machine.cpu.irq && machine.cpu.bus_budget > 0);
    cpu_write(&machine.cpu, 0xe80e, 0);
    cpu_write(&machine.cpu, 0xe80e, POKEY_IRQ_KEY | POKEY_IRQ_BREAK);
    cpu_write(&machine.cpu, 0xc01f, 5); /* the second one's: its lower fire button */
    a52_frame(&machine);
    CHECK(cpu_read(&machine.cpu, 0xe80f) == 0xf7 && (cpu_read(&machine.cpu, 0xe80e) & 0xc0) == 0x40);
    return 0;
}

int main(void) {
    CHECK(input() == 0);
    CHECK(special_modes() == 0);
    CHECK(blank_rows() == 0);
    CHECK(scrolled_jump() == 0);
    memset(bios, 0, sizeof bios);
    int regressions = player_missile_vdelay() || mode3_descenders();
    regressions |= bitmap_dma_replay();
    regressions |= hires_collisions();
    regressions |= special_text_modes();
    regressions |= vertical_scroll_edges();
    regressions |= dma_halts_writes();
    regressions |= recompiler_fetch_guards();
    regressions |= dma_cycles();
    regressions |= midline_colour();
    regressions |= late_chbase();
    if (regressions) return 1;
    CHECK(a52_init(&machine, rom, 8192, NULL, 0) != 0);
    CHECK(a52_init(&machine, rom, 8193, bios, sizeof bios) != 0);
    /* Reset enters the BIOS, which jumps to the mirrored 8 KB cartridge. */
    bios[0] = 0x4c; bios[1] = 0x00; bios[2] = 0xa0;
    bios[0x7fc] = 0x00; bios[0x7fd] = 0xf8;
    static const uint8_t program[] = {0xa9, 0x2a, 0x85, 0x10, 0x4c, 0x04, 0xa0};
    memcpy(rom, program, sizeof program);
    static const uint8_t interrupt[] = {0xe6, 0x11, 0x40}; /* INC $11; RTI */
    memcpy(bios + 0x10, interrupt, sizeof interrupt);
    bios[0x7fa] = 0x10; bios[0x7fb] = 0xf8;
    CHECK(a52_init(&machine, rom, 8192, bios, sizeof bios) == 0);
    CHECK(machine.cpu.pc == 0xf800);
    CHECK(cpu_read(&machine.cpu, 0x8000) == 0xa9);
    cpu_write(&machine.cpu, 0xc0fa, 0x25);
    cpu_write(&machine.cpu, 0xc016, 0x48);
    cpu_write(&machine.cpu, 0xd4f0, 0x22);
    cpu_write(&machine.cpu, 0xd402, 0x00);
    cpu_write(&machine.cpu, 0xd403, 0x02);
    machine.ram[0x200] = 0x4e;
    machine.ram[0x201] = 0x00;
    machine.ram[0x202] = 0x03;
    machine.ram[0x203] = 0x41;
    machine.ram[0x204] = 0x00;
    machine.ram[0x205] = 0x02;
    machine.ram[0x300] = 0x40;
    cpu_write(&machine.cpu, 0xd40e, 0x40);  /* Enable VBLANK NMI. */
    a52_frame(&machine);
    CHECK(machine.ram[0x10] == 0x2a);
    CHECK(machine.ram[0x11] == 1);
    CHECK(machine.video.frame[0][31] == 0x24);
    CHECK(machine.video.frame[0][32] == 0x48);
    CHECK(machine.video.frame[0][33] == 0x48);
    CHECK(machine.video.frame[0][34] == 0x24);
    CHECK(machine.video.frame[1][32] == 0x24);
    CHECK((cpu_read(&machine.cpu, 0xd40f) & 0x40) != 0);
    cpu_write(&machine.cpu, 0xd40f, 0);
    CHECK((cpu_read(&machine.cpu, 0xd40f) & 0xc0) == 0);
    cpu_write(&machine.cpu, 0xc000, 48);    /* Player 0 over the first PF0 pixel. */
    cpu_write(&machine.cpu, 0xc00d, 0x80);
    cpu_write(&machine.cpu, 0xc012, 0xaa);
    cpu_write(&machine.cpu, 0xc01b, 1);
    a52_frame(&machine);
    CHECK(machine.video.frame[0][32] == 0xaa);
    CHECK(cpu_read(&machine.cpu, 0xc004) == 1);
    cpu_write(&machine.cpu, 0xc01e, 0);
    CHECK(cpu_read(&machine.cpu, 0xc004) == 0);
    unsigned line = machine.line;
    machine.cpu.bus_pending = 0;
    machine.cycle = 20;
    cpu_write(&machine.cpu, 0xd40a, 0);
    (void)cpu_read(&machine.cpu, 0);
    CHECK(machine.line == line && machine.cycle == 22); /* first read starts before RDY */
    (void)cpu_read(&machine.cpu, 0);
    CHECK(machine.line == line && machine.cycle == 106);
    machine.cycle = 104;
    cpu_write(&machine.cpu, 0xd40a, 0);
    (void)cpu_read(&machine.cpu, 0);
    (void)cpu_read(&machine.cpu, 0);
    CHECK(machine.line == line + 1 && machine.cycle == 106);
    cpu_write(&machine.cpu, 0xe8ff, 3);
    CHECK(machine.pokey.skctl == 3);

    /* PRIOR=0 combines player 0 and PF0; disabling DMA keeps the graphics latch. */
    A52Gtia gtia = {0};
    a52_gtia_write(&gtia, 0x12, 0x24);
    a52_gtia_write(&gtia, 0, 40);
    const uint8_t graphics[] = {0x80, 0, 0, 0, 0};
    a52_gtia_latch(&gtia, graphics, 1, 0, 15);
    a52_gtia_latch(&gtia, graphics, 0, 1, 15);
    uint8_t objects[192];
    a52_gtia_objects(&gtia, 0, 192, objects);
    CHECK(!objects[7] && objects[8] == 1 && !objects[9]);
    CHECK(a52_gtia_pixel(&gtia, objects[8], 1, 0x42, 0) == 0x66);
    a52_gtia_write(&gtia, 0x1b, 4);
    CHECK(a52_gtia_pixel(&gtia, objects[8], 1, 0x42, 0) == 0x42);

    /* A regular display-list jump uses one blank scanline before its target. */
    CHECK(a52_init(&machine, rom, 8192, bios, sizeof bios) == 0);
    cpu_write(&machine.cpu, 0xd400, 0x22);
    cpu_write(&machine.cpu, 0xd403, 2);
    cpu_write(&machine.cpu, 0xc016, 0x48);
    machine.ram[0x200] = 0x01;
    machine.ram[0x201] = 0x03;
    machine.ram[0x202] = 0x02;
    machine.ram[0x203] = 0x4e;
    machine.ram[0x205] = 0x03;
    machine.ram[0x300] = 0x40;
    a52_frame(&machine);
    CHECK(machine.video.frame[0][32] == 0);
    CHECK(machine.video.frame[1][32] == 0x48);

    /* A raw 40K file is Bounty Bob's alternate layout: the fixed 8K first, then each half's four banks. */
    rom[0x4000] = 0x42;
    rom[0x9000] = 0x57;
    rom[0x0000] = 0x58;
    CHECK(a52_init(&machine, rom, sizeof rom, bios, sizeof bios) == 0);
    (void)cpu_read(&machine.cpu, 0x4ff8);
    cpu_write(&machine.cpu, 0x5ff9, 0);
    CHECK(cpu_read(&machine.cpu, 0x4000) == 0x42);
    CHECK(cpu_read(&machine.cpu, 0x5000) == 0x57);
    CHECK(cpu_read(&machine.cpu, 0xa000) == 0x58);
    memcpy(super, "CART", 4);
    super[7] = 71;
    super[11] = 0x6a;
    super[16] = 0x12;
    super[16 + 32768] = 0x58;
    CHECK(a52_init(&machine, super, sizeof super, bios, sizeof bios) == 0);
    CHECK(cpu_read(&machine.cpu, 0x4000) == 0x12);
    cpu_write(&machine.cpu, 0xbfd4, 0);
    CHECK(cpu_read(&machine.cpu, 0x4000) == 0x58);
    (void)cpu_read(&machine.cpu, 0xbfd0);
    CHECK(cpu_read(&machine.cpu, 0x4000) == 0x12);
    (void)cpu_read(&machine.cpu, 0xbfe0);
    CHECK(cpu_read(&machine.cpu, 0x4000) == 0x58);
    /* 16 KB starting below $8000: two chips, each mirrored */
    static uint8_t chips[16384];
    chips[0] = 0x11;
    chips[0x2000] = 0x22;
    chips[0x3fff] = 0x60;
    CHECK(a52_init(&machine, chips, sizeof chips, bios, sizeof bios) == 0);
    CHECK(cpu_read(&machine.cpu, 0x6000) == 0x11 && cpu_read(&machine.cpu, 0x8000) == 0x22);
    chips[0x3fff] = 0x80;
    CHECK(a52_init(&machine, chips, sizeof chips, bios, sizeof bios) == 0);
    CHECK(cpu_read(&machine.cpu, 0x6000) == 0xff && cpu_read(&machine.cpu, 0x8000) == 0x11);
    ++super[11];
    CHECK(a52_init(&machine, super, sizeof super, bios, sizeof bios) != 0);
    return 0;
}
