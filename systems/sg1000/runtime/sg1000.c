/* The SG-1000 machine (sg1000.h): the Z80's memory and I/O, the pads, and a
 * frame's timeline. */
#include <string.h>

#include "input_log.h"
#include "sg1000.h"
#include "zip.h"  /* zip_crc32: cartridges with RAM */

/* ---- the cartridge ---- */
unsigned sg_cart_ram(const uint8_t *rom, size_t size) {
    switch (zip_crc32(rom, size)) {  /* Genesis Plus GX's cartridge table */
    case 0x7F7F009D: case 0x77DB4704: case 0xC5A67B95:  /* Circus Charlie (KR), Q*Bert, Othello Multivision BIOS */
        return SG_RAM_2K;
    case 0x69FC1494: case 0xFFC4EE3F: case 0x2E366CCF: case 0xAAAC12CF: case 0xD2EDD329:
        return SG_RAM_8K;  /* Bomberman Special, Magical Kid Wiz, The Castle (MSX), Rally-X, Road Fighter (TW) */
    case 0x16F240D3: case 0xCE5648C3: case 0x223397A1: case 0x281D2888: case 0x306D5F78: case 0x29E047CC:
    case 0x5CBD1163: case 0x40414556: case 0x2E7166D5: case 0xC550B4F0: case 0xFC87463C: case 0xDF7CBFA5:
    case 0xE0816BB7: case 0x7C55057C:
        return SG_RAM_8K_2000;  /* Taiwanese MSX conversions: King's Valley, Knightmare, Zanac, ... */
    case 0x092F29D6: return SG_RAM_8K_8000;  /* The Castle (J) */
    case 0xAF4F14BC: case 0x1D1A0CA3: return SG_RAM_2K_8000;  /* Othello (J, TW) */
    default: return SG_RAM_NONE;
    }
}

/* The cartridge's RAM at a, or NULL. */
static uint8_t *cart_ram(Sg *s, uint16_t a) {
    switch (s->cart_kind) {
    case SG_RAM_8K_2000: return a >= 0x2000 && a < 0x4000 ? &s->cart_ram[a & 0x1FFF] : NULL;
    case SG_RAM_8K_8000: return a >= 0x8000 && a < 0xC000 ? &s->cart_ram[a & 0x1FFF] : NULL;
    case SG_RAM_2K_8000: return a >= 0x8000 && a < 0xC000 ? &s->cart_ram[a & 0x07FF] : NULL;
    default: return NULL;
    }
}

/* ROM below 32 KB repeats through $0000-$7FFF; $8000-$BFFF holds what is
 * past 32 KB (repeated), or nothing. */
static uint8_t read_mem(Sg *s, uint16_t a) {
    if (a >= 0xC000) return s->ram[a & s->ram_mask];
    uint8_t *ram = cart_ram(s, a);
    if (ram) return *ram;
    if (a < 0x8000) return s->rom[a % (s->size < 0x8000 ? s->size : 0x8000)];
    return s->size > 0x8000 ? s->rom[0x8000 + (a - 0x8000) % (s->size - 0x8000)] : 0xFF;  /* shortcut: open bus as $FF */
}

static void write_mem(Sg *s, uint16_t a, uint8_t v) {
    if (a >= 0xC000) s->ram[a & s->ram_mask] = v;
    else {
        uint8_t *ram = cart_ram(s, a);
        if (ram) *ram = v;
    }
}

uint8_t z80_fetch(Z80 *z, uint16_t pc) { return read_mem(z->bus, pc); }
uint8_t z80_read(Z80 *z, uint16_t a) { return read_mem(z->bus, a); }
void z80_write(Z80 *z, uint16_t a, uint8_t v) { write_mem(z->bus, a, v); }
void z80_idle(Z80 *z, uint16_t a, unsigned n) { (void)z, (void)a, (void)n; }
uint8_t z80_irq_ack(Z80 *z) { (void)z; return 0xFF; }  /* games use IM 1: RST $38 */

/* ---- I/O: decoded by A7, A6 and A0, as the Master System ---- */
/* $DC: pad 1 up, down, left, right, button 1, button 2, pad 2 up, down;
 * $DD: pad 2 left, right, 1, 2, then 1s (0 = pressed). */
static unsigned pad_bits(uint16_t p) {
    return (p & PAD_UP ? 1 : 0) | (p & PAD_DOWN ? 2 : 0) | (p & PAD_LEFT ? 4 : 0) |
           (p & PAD_RIGHT ? 8 : 0) | (p & PAD_B ? 16 : 0) | (p & PAD_A ? 32 : 0);
}

uint8_t z80_in(Z80 *z, uint16_t port) {
    Sg *s = z->bus;
    switch (port & 0xC1) {
    case 0x80: return tms9918_read_data(&s->vdp);
    case 0x81: return tms9918_read_status(&s->vdp);
    case 0xC0: return (uint8_t)~(pad_bits(s->pad[0]) | (pad_bits(s->pad[1]) & 3) << 6);
    case 0xC1: return (uint8_t)~(pad_bits(s->pad[1]) >> 2);
    default: return 0xFF;  /* shortcut: nothing at $40-$7F; the SC-3000's keyboard is not there */
    }
}

void z80_out(Z80 *z, uint16_t port, uint8_t v) {
    Sg *s = z->bus;
    switch (port & 0xC1) {
    /* shortcut: Sega's PSG (16-bit noise register, taps 0 and 3); the SG-1000's TI chip has 15 bits, a noise of another tone */
    case 0x40: case 0x41: sn76489_run(&s->psg, z->tstates); sn76489_write(&s->psg, v); break;
    case 0x80: tms9918_write_data(&s->vdp, v); break;
    case 0x81: tms9918_write_ctrl(&s->vdp, v); break;
    default: break;
    }
}

/* ---- the machine ---- */
unsigned sg_lines(const Sg *s) { return s->pal ? SG_LINES_PAL : SG_LINES_NTSC; }

void sg_reset(Sg *s) {
    memset(&s->cpu, 0, sizeof s->cpu);
    s->cpu.bus = s;
    z80_reset(&s->cpu);
    memset(s->ram, 0, sizeof s->ram);
    memset(s->cart_ram, 0, sizeof s->cart_ram);
    tms9918_reset(&s->vdp);
    sn76489_reset(&s->psg);
    s->pause = 0;
    s->line = 0;
    s->line_start = 0;
    s->frames = 0;
    s->samples_made = 0;
    s->n_samples = 0;
}

int sg_init(Sg *s, const uint8_t *rom, size_t size, int pal) {
    if (!rom || !size || size > 0xC000) return 1;  /* shortcut: no bank switching; no SG-1000 cartridge is over 48 KB */
    memset(s, 0, sizeof *s);
    s->rom = rom;
    s->size = size;
    s->pal = pal;
    s->cart_kind = (uint8_t)sg_cart_ram(rom, size);
    s->ram_mask = s->cart_kind == SG_RAM_8K ? 0x1FFF : s->cart_kind == SG_RAM_2K ? 0x07FF : 0x03FF;
    sg_reset(s);
    return 0;
}

static uint64_t sample_time(const Sg *s, uint64_t n) {
    return n * (uint64_t)(s->pal ? SG_CLOCK_PAL : SG_CLOCK_NTSC) / SG_SAMPLE_RATE;
}

void sg_frame(Sg *s, uint16_t pad0, uint16_t pad1) {
    s->pad[0] = pad0, s->pad[1] = pad1;
    int pause = ((pad0 | pad1) & PAD_START) != 0;
    if (pause && !s->pause) z80_nmi(&s->cpu);  /* Pause is the Z80's NMI, on the press */
    s->pause = (uint8_t)pause;
    s->n_samples = 0;
    for (unsigned line = 0, lines = sg_lines(s); line < lines; line++) {
        s->line = line;
        tms9918_line(&s->vdp, line);
        uint64_t end = s->line_start + SG_LINE_TSTATES;
        while (s->cpu.tstates < end)
            if (!tms9918_irq(&s->vdp) || !z80_interrupt(&s->cpu)) z80_step(&s->cpu);
        for (uint64_t t; (t = sample_time(s, s->samples_made + 1)) <= end; s->samples_made++) {
            sn76489_run(&s->psg, t);
            float right;
            if (s->n_samples < sizeof s->samples / sizeof s->samples[0]) s->samples[s->n_samples++] = sn76489_take(&s->psg, &right);
        }
        s->line_start = end;
    }
    s->frames++;
}
