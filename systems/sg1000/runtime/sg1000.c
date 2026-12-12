/* The SG-1000 machine (sg1000.h): the Z80's memory and I/O, the pads, and a
 * frame's timeline. */
#include <string.h>

#include "input_log.h"
#include "recomp_rt.h"
#include "sg1000.h"
#include "state_file.h"
#include "zip.h"  /* zip_crc32: cartridges with RAM, the game a state belongs to */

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
    case 0xFEE15196: case 0x1053F610: return SG_RAM_CV_E000;  /* Lord of the Dungeon (Gearcoleco's table) */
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
/* ColecoVision: the BIOS, nothing at $2000-$5FFF (the expansion port), RAM, the cartridge. */
static uint8_t cv_read(const Sg *s, uint16_t a) {
    if (a < 0x2000) return s->bios[a];
    if (a < 0x6000) return 0xFF;
    if (a < 0x8000) return s->ram[a & 0x03FF];
    if (s->cart_kind == SG_RAM_CV_E000 && a >= 0xE800 && a < 0xF000) return s->cart_ram[a & 0x07FF];
    return (size_t)(a - 0x8000) < s->size ? s->rom[a - 0x8000] : 0xFF;
}

static uint8_t read_mem(Sg *s, uint16_t a) {
    if (s->machine == SG_MACHINE_COLECO) return cv_read(s, a);
    if (a >= 0xC000) return s->ram[a & s->ram_mask];
    uint8_t *ram = cart_ram(s, a);
    if (ram) return *ram;
    if (a < 0x8000) return s->rom[a % (s->size < 0x8000 ? s->size : 0x8000)];
    return s->size > 0x8000 ? s->rom[0x8000 + (a - 0x8000) % (s->size - 0x8000)] : 0xFF;  /* shortcut: open bus as $FF */
}

static void write_mem(Sg *s, uint16_t a, uint8_t v) {
    if (s->machine == SG_MACHINE_COLECO) {
        if (a >= 0x6000 && a < 0x8000) s->ram[a & 0x03FF] = v;
        else if (s->cart_kind == SG_RAM_CV_E000 && a >= 0xE000 && a < 0xE800) s->cart_ram[a & 0x07FF] = v;
    } else if (a >= 0xC000) s->ram[a & s->ram_mask] = v;
    else {
        uint8_t *ram = cart_ram(s, a);
        if (ram) *ram = v;
    }
}

uint8_t z80_fetch(Z80 *z, uint16_t pc) {
    Sg *s = z->bus;
    if (s->machine != SG_MACHINE_SG1000) z->tstates++;  /* the ColecoVision's wait state on every M1 */
    return read_mem(s, pc);
}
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

/* A ColecoVision controller (MAME's coleco_paddle_read): the keypad half
 * reads the key's 4-bit code (two keys AND together, as on the console) and
 * the right button in bit 6; the joystick half up, right, down, left in bits
 * 0-3 and the left button in bit 6. 0 = pressed; bit 7 is the spinner's, 0. */
static uint8_t cv_pad(const Sg *s, unsigned n) {
    uint16_t p = s->pad[n];
    if (s->keypad) {
        static const struct { uint16_t bit; uint8_t code; } keys[] = {
            {PAD_START, 0x0D}, {PAD_SELECT, 0x07}, {PAD_X, 0x0C}, {PAD_Y, 0x02}, {PAD_L, 0x09}, {PAD_R, 0x06}};  /* 1 2 3 4 * # */
        uint8_t code = 0x0F;
        for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++)
            if (p & keys[i].bit) code &= keys[i].code;
        if (n == 0 && s->keypad_held) code &= s->keypad_held;
        return (uint8_t)((p & PAD_A ? 0 : 0x40) | 0x30 | code);
    }
    return (uint8_t)(0x7F & ~((p & PAD_UP ? 1 : 0) | (p & PAD_RIGHT ? 2 : 0) | (p & PAD_DOWN ? 4 : 0) |
                              (p & PAD_LEFT ? 8 : 0) | (p & PAD_B ? 0x40 : 0)));
}

static uint8_t cv_in(Sg *s, uint16_t port) {
    switch (port & 0xE0) {
    case 0xA0: return port & 1 ? tms9918_read_status(&s->vdp) : tms9918_read_data(&s->vdp);
    case 0xE0: return cv_pad(s, port >> 1 & 1);
    default: return 0xFF;
    }
}

static void cv_out(Sg *s, Z80 *z, uint16_t port, uint8_t v) {
    switch (port & 0xE0) {
    case 0x80: s->keypad = 1; break;
    case 0xC0: s->keypad = 0; break;
    case 0xA0: if (port & 1) tms9918_write_ctrl(&s->vdp, v); else tms9918_write_data(&s->vdp, v); break;
    case 0xE0: sn76489_run(&s->psg, z->tstates); sn76489_write(&s->psg, v); break;  /* shortcut: no READY wait after a write */
    default: break;
    }
}

uint8_t z80_in(Z80 *z, uint16_t port) {
    Sg *s = z->bus;
    if (s->machine == SG_MACHINE_COLECO) return cv_in(s, port);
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
    if (s->machine == SG_MACHINE_COLECO) { cv_out(s, z, port, v); return; }
    switch (port & 0xC1) {
    /* shortcut: Sega's PSG (16-bit noise register, taps 0 and 3); the SG-1000's TI chip has 15 bits, a noise of another tone */
    case 0x40: case 0x41: sn76489_run(&s->psg, z->tstates); sn76489_write(&s->psg, v); break;
    case 0x80: tms9918_write_data(&s->vdp, v); break;
    case 0x81: tms9918_write_ctrl(&s->vdp, v); break;
    default: break;
    }
}

/* ---- recompiled code ---- */
uint32_t sg_rom_hash(const uint8_t *rom, size_t size) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; i++) h = (h ^ rom[i]) * 16777619u;
    return h;
}

int sg_code_at(const Sg *s, uint16_t a) {
    if (s->machine == SG_MACHINE_COLECO)
        return a >= 0x8000 && (size_t)(a - 0x8000) < s->size && !(s->cart_kind == SG_RAM_CV_E000 && a >= 0xE800 && a < 0xF000);
    if (a >= 0xC000 || cart_ram((Sg *)s, a)) return 0;  /* cart_ram only computes the address */
    return a < 0x8000 || s->size > 0x8000;
}

static void step(Sg *s) {
    uint64_t before = s->cpu.tstates;
    SgRecompFn f = s->recomp_on && !s->cpu.halted && sg_code_at(s, s->cpu.pc) ? sg_recomp_program->lookup(s->cpu.pc) : NULL;
    if (f) {
        f(&s->cpu);
        s->cycles_native += s->cpu.tstates - before;
    } else {
        if (s->misses && !s->cpu.halted && sg_code_at(s, s->cpu.pc)) s->misses[s->cpu.pc] = 1;
        z80_step(&s->cpu);
        s->cycles_interp += s->cpu.tstates - before;
    }
}

void sg_misses_write(const Sg *s, FILE *f) {
    for (unsigned i = 0; i < 0x10000; i++)
        if (s->misses[i]) fprintf(f, "MISS $%04X\n", i);
}

int sg_misses_save(Sg *s, const char *path) {
    FILE *f = fopen(path, "r");
    char line[128];
    unsigned pc;
    int fresh = 0;
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x", &pc) == 1 && pc < 0x10000) s->misses[pc] = 2;
    if (f) fclose(f);
    for (unsigned i = 0; i < 0x10000; i++) fresh |= s->misses[i] == 1;
    if (!fresh) return 0;
    if (!(f = fopen(path, "w"))) return -1;
    sg_misses_write(s, f);
    return fclose(f) ? -1 : 0;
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
    s->keypad = 0;
    s->nmi_line = 0;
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
    s->recomp_on = sg_recomp_program && sg_recomp_program->machine == s->machine && sg_recomp_program->rom_hash == sg_rom_hash(rom, size);
    sg_reset(s);
    return 0;
}

int sg_is_coleco(const uint8_t *rom, size_t size, const char *path) {
    size_t n = path ? strlen(path) : 0;
    if (n >= 4 && path[n - 4] == '.' && (path[n - 3] | 32) == 'c' && (path[n - 2] | 32) == 'o' && (path[n - 1] | 32) == 'l') return 1;
    return size >= 2 && ((rom[0] == 0xAA && rom[1] == 0x55) || (rom[0] == 0x55 && rom[1] == 0xAA));
}

int sg_init_coleco(Sg *s, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal) {
    /* shortcut: no MegaCart (bank switching past 32 KB); no cartridge of the No-Intro set is over 32 KB */
    if (!rom || !size || size > 0x8000 || !bios || bios_size != 0x2000) return 1;
    memset(s, 0, sizeof *s);
    s->machine = SG_MACHINE_COLECO;
    s->rom = rom;
    s->size = size;
    s->bios = bios;
    s->pal = pal;
    s->cart_kind = sg_cart_ram(rom, size) == SG_RAM_CV_E000 ? SG_RAM_CV_E000 : SG_RAM_NONE;
    s->ram_mask = 0x03FF;
    s->recomp_on = sg_recomp_program && sg_recomp_program->machine == s->machine && sg_recomp_program->rom_hash == sg_rom_hash(rom, size);
    sg_reset(s);
    return 0;
}

static uint64_t sample_time(const Sg *s, uint64_t n) {
    return n * (uint64_t)(s->pal ? SG_CLOCK_PAL : SG_CLOCK_NTSC) / SG_SAMPLE_RATE;
}

void sg_frame(Sg *s, uint16_t pad0, uint16_t pad1) {
    s->pad[0] = pad0, s->pad[1] = pad1;
    int pause = ((pad0 | pad1) & PAD_START) != 0;
    if (pause && !s->pause && s->machine == SG_MACHINE_SG1000) z80_nmi(&s->cpu);  /* Pause is the Z80's NMI, on the press */
    s->pause = (uint8_t)pause;
    s->n_samples = 0;
    for (unsigned line = 0, lines = sg_lines(s); line < lines; line++) {
        s->line = line;
        tms9918_line(&s->vdp, line);
        uint64_t end = s->line_start + SG_LINE_TSTATES;
        if (s->machine == SG_MACHINE_COLECO)
            while (s->cpu.tstates < end) {
                int irq = tms9918_irq(&s->vdp);
                if (irq && !s->nmi_line) z80_nmi(&s->cpu);  /* the VDP's line drives the NMI: taken on its rise */
                s->nmi_line = (uint8_t)irq;
                step(s);
            }
        else
            while (s->cpu.tstates < end)
                if (!tms9918_irq(&s->vdp) || !z80_interrupt(&s->cpu)) step(s);
        for (uint64_t t; (t = sample_time(s, s->samples_made + 1)) <= end; s->samples_made++) {
            float right;
            sn76489_run(&s->psg, t);
            float v = sn76489_take(&s->psg, &right);
            if (s->n_samples < sizeof s->samples / sizeof s->samples[0]) s->samples[s->n_samples++] = v;
        }
        s->line_start = end;
    }
    s->frames++;
}

/* ---- save states ---- */
#define STATE_VERSION 1  /* raised when what a state holds changes */

static uint32_t game(const Sg *s) { return zip_crc32(s->rom, s->size) ^ s->machine; }

int sg_save(const Sg *s, const char *path) {
    Sg copy = *s;
    copy.rom = NULL, copy.bios = NULL, copy.cpu.bus = NULL, copy.misses = NULL;
    return state_file_save(path, "SG", STATE_VERSION, game(s), &(StatePart){&copy, sizeof copy}, 1) != 0;
}

/* Why the loaded state l cannot run on s's game, or NULL. A state is the
 * machine's struct as saved, so a crafted file can hold any value: what the
 * game fixes is taken from s, registers are cut to their bits, and the clocks
 * the machine catches up one step at a time are checked (tests/fuzz:
 * fuzz_state_sg1000). */
static const char *state_bad(const Sg *s, Sg *l) {
    l->machine = s->machine, l->cart_kind = s->cart_kind, l->ram_mask = s->ram_mask, l->pal = s->pal;
    l->keypad &= 1, l->nmi_line &= 1, l->pause &= 1;
    tms9918_fix(&l->vdp);
    Sn76489 *p = &l->psg;
    for (int i = 0; i < 4; i++) p->vol[i] &= 15, p->out[i] &= 1;
    for (int i = 0; i < 3; i++) p->period[i] &= 0x3FF;
    p->noise &= 7, p->latch &= 7;
    if (l->n_samples > sizeof l->samples / sizeof l->samples[0]) return "the sound buffer out of range";
    if (l->line >= sg_lines(l)) return "the line out of range";
    /* between frames: the CPU at the frame's end, the sound within a frame of it */
    uint64_t start = l->line_start, frame = (uint64_t)SG_LINE_TSTATES * SG_LINES_PAL;
    if (start >= 1ull << 56 || l->samples_made >= UINT64_MAX / SG_CLOCK_NTSC - 1 || p->next >= 1ull << 56)  /* centuries: no sum below overflows */
        return "the clocks out of range";
    if (l->cpu.tstates < start || l->cpu.tstates > start + SG_LINE_TSTATES || p->next + frame < start ||
        p->next > start + frame || sample_time(l, l->samples_made) > start || sample_time(l, l->samples_made + 1) + frame < start)
        return "the clocks out of step";
    return NULL;
}

int sg_load(Sg *s, const char *path, char *err, size_t errlen) {
    static Sg loaded;
    if (state_file_load(path, "SG", STATE_VERSION, game(s), &(StatePart){&loaded, sizeof loaded}, 1, err, errlen)) return 1;
    const char *bad = state_bad(s, &loaded);
    if (bad) { snprintf(err, errlen, "damaged: %s", bad); return 1; }
    const uint8_t *rom = s->rom, *bios = s->bios;
    size_t size = s->size;
    uint8_t *misses = s->misses;
    int recomp_on = s->recomp_on;
    *s = loaded;
    s->rom = rom, s->size = size, s->bios = bios;
    s->misses = misses;
    s->recomp_on = recomp_on;
    s->cpu.bus = s;
    return 0;
}
