#include "a78_palette.h"
#include "machine.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failed: %s\n", #x); return 1; } } while (0)

static uint8_t empty_dma(void *ctx, uint16_t address) {
    (void)ctx;
    (void)address;
    return 0;
}

static uint8_t zone_dma(void *ctx, uint16_t address) {
    (void)ctx;
    /* Two single-line zones. The second requests a display-list interrupt. */
    return address == 3 ? 0x80 : 0;
}

static int recompiler_pokey_overlay(void) {
    static A78Machine m;
    CHECK(a78_block_ready(&m, 0x4000));
    m.pokey_config.base[0] = 0x4000;
    CHECK(!a78_block_ready(&m, 0x4000));
    CHECK(!a78_block_ready(&m, 0x7fff));
    CHECK(a78_block_ready(&m, 0x8000));
    /* Under the BIOS the cartridge is not seen, nor is a block ready whose instruction's last byte is under it. */
    m.bios_size = 0x1000;
    CHECK(a78_block_ready(&m, 0xeffc) && !a78_block_ready(&m, 0xeffd) && !a78_block_ready(&m, 0xf000));
    m.control = 4;
    CHECK(a78_block_ready(&m, 0xf000));
    /* RAM at $4000 is not recompiled. */
    m.pokey_config.base[0] = 0;
    m.cart.ram_mask = A78_RAM_16K;
    CHECK(!a78_block_ready(&m, 0x4000) && a78_block_ready(&m, 0x8000));
    return 0;
}

static int palette(void) {
    /* A7800's NTSC "Hot" and PAL "Cool" tables, first and last entries of hue 0, 1 and 15. */
    CHECK(a78_palette_color(0x0f, 0) == 0xefefef && a78_palette_color(0x0f, 1) == 0xefefef);
    CHECK(a78_palette_color(0x10, 0) == 0x271500 && a78_palette_color(0x10, 1) == 0x0f2200);
    CHECK(a78_palette_color(0x11, 0) != a78_palette_color(0x10, 0)); /* MARIA has 16 luminances */
    CHECK(a78_palette_color(0xff, 0) == 0xffe89b && a78_palette_color(0xff, 1) == 0xf4fe93);
    return 0;
}

static int input(void) {
    static A78Machine m;
    static uint8_t rom[32768];
    CHECK(a78_init(&m, rom, sizeof rom, A78_LINEAR, NULL, 0, 0) == 0);
    cpu_write(&m.cpu, 0x00, 2); /* MARIA's registers stay */
    CHECK(cpu_read(&m.cpu, 0x280) == 0xff);
    CHECK((cpu_read(&m.cpu, 0x282) & 0xcb) == 0x0b); /* difficulty B, nothing pressed */
    CHECK(cpu_read(&m.cpu, 0x0c) & 0x80);
    a78_input(&m, A78_RIGHT | A78_UP | A78_BUTTON1, A78_LEFT, A78_PAUSE | A78_RIGHT_A);
    CHECK(cpu_read(&m.cpu, 0x280) == (0xff & ~0x80 & ~0x10 & ~0x04));
    CHECK((cpu_read(&m.cpu, 0x282) & 0xcb) == 0x83);
    CHECK(!(cpu_read(&m.cpu, 0x08) & 0x80) && (cpu_read(&m.cpu, 0x09) & 0x80)); /* button 1 */
    CHECK(!(cpu_read(&m.cpu, 0x0c) & 0x80) && (cpu_read(&m.cpu, 0x0d) & 0x80));
    cpu_write(&m.cpu, 0x283, 0x14); /* two-button mode for both */
    cpu_write(&m.cpu, 0x282, 0);
    CHECK(cpu_read(&m.cpu, 0x0c) & 0x80);
    a78_input(&m, A78_BUTTON2, A78_BUTTON2, 0);
    CHECK((cpu_read(&m.cpu, 0x08) & 0x80) && !(cpu_read(&m.cpu, 0x09) & 0x80));
    CHECK((cpu_read(&m.cpu, 0x0a) & 0x80) && !(cpu_read(&m.cpu, 0x0b) & 0x80));
    cpu_write(&m.cpu, 0x282, 0x14);
    CHECK(!(cpu_read(&m.cpu, 0x0d) & 0x80));
    return 0;
}

int main(void) {
    CHECK(palette() == 0);
    CHECK(input() == 0);
    CHECK(recompiler_pokey_overlay() == 0);
    static uint8_t rom[32768];
    static A78Machine m;
    /* Paint the background and stop on a loop. */
    const uint8_t program[] = {0xa9, 0x3a, 0x85, 0x20, 0x4c, 4, 0x80};
    for (unsigned i = 0; i < sizeof program; i++) rom[i] = program[i];
    rom[0x7ffc] = 0;
    rom[0x7ffd] = 0x80;
    CHECK(a78_init(&m, rom, sizeof rom, A78_LINEAR, NULL, 0, 0) == 0);
    a78_frame(&m);
    CHECK(m.frames == 1);
    CHECK(m.maria.pixels[0] == 0x3a);
    CHECK(m.maria.pixels[A78_WIDTH * A78_NTSC_LINES - 1] == 0x3a);

    /* A one-byte direct object in a one-line zone. MARIA displays it
       on the scanline after the fetch, with transparent pixels left clear. */
    m.maria.regs[1] = 0x52;
    m.maria.regs[12] = 0x18;
    m.maria.regs[28] = 0x40;
    m.ram[1] = 0x18;
    m.ram[2] = 0x10;
    m.ram[0x10] = 0x20;
    m.ram[0x11] = 31;
    m.ram[0x12] = 0x18;
    m.ram[0x13] = 5;
    m.ram[0x20] = 0x40;
    a78_frame(&m);
    CHECK(m.maria.pixels[10] == 0x3a);
    CHECK(m.maria.pixels[A78_WIDTH + 9] == 0x3a);
    CHECK(m.maria.pixels[A78_WIDTH + 10] == 0x52);
    CHECK(m.maria.pixels[A78_WIDTH + 11] == 0x52);
    CHECK(m.maria.pixels[A78_WIDTH + 12] == 0x3a);

    /* 320B takes one color bit from each of the two packed bit pairs. */
    m.maria.regs[1] = 0x52;
    m.maria.regs[2] = 0x63;
    m.maria.regs[28] = 0x42;
    m.maria.buffer[0] = 0x09;
    int nmi = 0;
    a78_maria_line(&m.maria, empty_dma, NULL, 2, &nmi);
    CHECK(m.maria.pixels[2 * A78_WIDTH] == 0x52);
    CHECK(m.maria.pixels[2 * A78_WIDTH + 1] == 0x63);

    A78Maria zones = {0};
    zones.regs[28] = 0x40;
    nmi = 0;
    a78_maria_line(&zones, zone_dma, NULL, 0, &nmi);
    CHECK(nmi == 0);
    a78_maria_line(&zones, zone_dma, NULL, 1, &nmi);
    CHECK(nmi == 1);
    nmi = 0;
    a78_maria_line(&zones, zone_dma, NULL, 2, &nmi);
    CHECK(nmi == 0);

    cpu_write(&m.cpu, 0x0040, 0x53);
    m.cpu.open_bus = 0;
    CHECK(cpu_read(&m.cpu, 0x2040) == 0x53);
    cpu_write(&m.cpu, 0x0480, 0x71);
    m.cpu.open_bus = 0;
    CHECK(cpu_read(&m.cpu, 0x0580) == 0x71);
    cpu_write(&m.cpu, 0x03a1, 0xff);
    CHECK(cpu_read(&m.cpu, 0x0281) == 0xff);
    cpu_write(&m.cpu, 0x0320, 0x44);
    CHECK(m.maria.regs[0] == 0x44);

    /* The BIOS switches to the cartridge and locks the mapping using a TIA mirror. */
    static uint8_t bios[4096];
    bios[0xffd] = 0xf0;
    CHECK(a78_init(&m, rom, sizeof rom, A78_LINEAR, bios, sizeof bios, 0) == 0);
    CHECK(m.cpu.pc == 0xf000);
    cpu_write(&m.cpu, 0x0301, 5);
    CHECK(cpu_read(&m.cpu, 0xfffd) == 0x80);
    cpu_write(&m.cpu, 0x0000, 0);
    CHECK(cpu_read(&m.cpu, 0xfffd) == 0x80);

    /* A display-list interrupt on scanline 257 still reaches the CPU,
       even though scanline 257 is outside the exported framebuffer. */
    rom[0x10] = 0xe6; /* INC $40 */
    rom[0x11] = 0x40;
    rom[0x12] = 0x40; /* RTI */
    rom[0x7ffa] = 0x10;
    rom[0x7ffb] = 0x80;
    CHECK(a78_init(&m, rom, sizeof rom, A78_LINEAR, NULL, 0, 0) == 0);
    m.maria.regs[12] = 0x18;
    m.maria.regs[28] = 0x40;
    for (unsigned zone = 0; zone <= 16; ++zone) {
        m.ram[zone * 3] = zone < 15 ? 15 : zone == 16 ? 0x80 : 0;
        m.ram[zone * 3 + 1] = 0x19;
    }
    a78_frame(&m);
    CHECK(cpu_read(&m.cpu, 0x0040) == 1);
    /* The two POKEYs decode independently and only wired IRQs reach SALLY. */
    A78PokeyConfig pokey = {{0x0450, 0x0440}, 2};
    CHECK(a78_init_with_pokey(&m, rom, sizeof rom, A78_LINEAR, NULL, 0, 0, pokey, 0) == 0);
    cpu_write(&m.cpu, 0x045f, 3);
    cpu_write(&m.cpu, 0x045e, 1);
    cpu_write(&m.cpu, 0x0459, 0);
    a78_frame(&m);
    CHECK((cpu_read(&m.cpu, 0x045e) & 1) == 0);
    CHECK(cpu_read(&m.cpu, 0x044e) == 0xff); /* SKCTL in reset: no serial-complete bit (pokey.c) */
    CHECK(!m.cpu.irq);

    cpu_write(&m.cpu, 0x044f, 3);
    cpu_write(&m.cpu, 0x044e, 1);
    cpu_write(&m.cpu, 0x0449, 0);
    cpu_write(&m.cpu, 0x0441, 0x1f);
    a78_frame(&m);
    CHECK(m.cpu.irq);
    CHECK(m.tia.sample_count > 0 && m.tia.samples[0] > 0);
    cpu_write(&m.cpu, 0x044e, 0);
    CHECK(!m.cpu.irq);
    return 0;
}
