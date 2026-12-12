/* The Master System machine: the Z80's memory and I/O, the pads, and a
 * frame's timeline. No BIOS: the cartridge starts at $0000, as games do on a
 * console whose BIOS found them (the mapper's power-on banks 0, 1, 2). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input_log.h"
#include "recomp_rt.h"
#include "sms.h"
#include "state_file.h"
#include "zip.h"  /* zip_crc32: the game a state belongs to */

/* ---- memory ---- */
static int cart_ram_on(const Sms *s, uint16_t a) { return a >= 0x8000 && a < 0xC000 && s->cart.mapper <= SMS_MAPPER_CODEMASTERS && (s->cart.page[0] & 0x08); }
static uint8_t *cart_ram(Sms *s, uint16_t a) {
    return &s->cart.ram[(s->cart.page[0] & 0x04 ? 0x4000 : 0) + (a & 0x3FFF)];
}

static uint8_t read_mem(Sms *s, uint16_t a) {
    if (a >= 0xC000) return s->ram[a & 0x1FFF];
    if (cart_ram_on(s, a)) return *cart_ram(s, a);
    uint32_t off = sms_cart_addr(&s->cart, a);
    return off < s->cart.size ? s->cart.data[off] : 0xFF;
}

static void write_mem(Sms *s, uint16_t a, uint8_t v) {
    if (a >= 0xC000) {
        s->ram[a & 0x1FFF] = v;  /* the mapper registers are written through to RAM too */
        if (a >= 0xFFFC && s->cart.mapper == SMS_MAPPER_SEGA) s->cart.page[a & 3] = v;
    } else if (cart_ram_on(s, a)) {
        *cart_ram(s, a) = v;
        s->cart.ram_used = 1;
    } else if (sms_mapped_8k(&s->cart) && a < 4) {
        s->cart.page[a] = v;
    } else if (s->cart.mapper == SMS_MAPPER_KOREAN && a == 0xA000) {
        s->cart.page[3] = v;
    } else if (s->cart.mapper == SMS_MAPPER_CODEMASTERS && (a & 0x3FFF) == 0) {
        s->cart.page[1 + (a >> 14)] = v;
    }
}

uint8_t z80_fetch(Z80 *z, uint16_t pc) { return read_mem(z->bus, pc); }
uint8_t z80_read(Z80 *z, uint16_t a) { return read_mem(z->bus, a); }
void z80_write(Z80 *z, uint16_t a, uint8_t v) { write_mem(z->bus, a, v); }
void z80_idle(Z80 *z, uint16_t a, unsigned n) { (void)z, (void)a, (void)n; }
uint8_t z80_irq_ack(Z80 *z) { (void)z; return 0xFF; }  /* games use IM 1: RST $38 */

/* ---- I/O: decoded by A7, A6 and A0 (SMS Power, Port map) ---- */
/* $DC: pad 1 up, down, left, right, button 1, button 2, pad 2 up, down;
 * $DD: pad 2 left, right, 1, 2, Reset, -, then the TH lines (0 = pressed). */
static unsigned pad_bits(uint16_t p) {
    return (p & PAD_UP ? 1 : 0) | (p & PAD_DOWN ? 2 : 0) | (p & PAD_LEFT ? 4 : 0) |
           (p & PAD_RIGHT ? 8 : 0) | (p & PAD_B ? 16 : 0) | (p & PAD_A ? 32 : 0);
}

static uint8_t port_dd(const Sms *s) {
    unsigned p2 = pad_bits(s->pad[1]);
    uint8_t v = (uint8_t)~(p2 >> 2) & 0x0F;
    v |= 0x30;  /* Reset not pressed; bit 5 reads 1 */
    /* TH: an output set by $3F reads back its level (export consoles), an input reads 1 */
    v |= s->io_ctrl & 0x02 ? 0x40 : s->io_ctrl & 0x20 ? 0x40 : 0;
    v |= s->io_ctrl & 0x08 ? 0x80 : s->io_ctrl & 0x80 ? 0x80 : 0;
    return v;
}

/* Game Gear ports $00-$06 (SMS Power, I/O Port Map - Game Gear): $00 is
 * Start (bit 7, 0 = pressed), export (bit 6) and NTSC (bit 5 = 0); $01-$05
 * the link port, read as nothing connected. */
static uint8_t gg_port(const Sms *s, unsigned port) {
    static const uint8_t link[6] = {0, 0x7F, 0xFF, 0x00, 0xFF, 0x00};
    if (port) return link[port];
    long h = sms_header(s->cart.data, s->cart.size);
    int japan = h >= 0 && s->cart.data[h + 15] >> 4 == 5;
    return (uint8_t)(((s->pad[0] | s->pad[1]) & PAD_START ? 0 : 0x80) | (japan ? 0 : 0x40));
}

uint8_t z80_in(Z80 *z, uint16_t port) {
    Sms *s = z->bus;
    if (s->vdp.gg && (port & 0xFF) < 6) return gg_port(s, port & 0xFF);
    switch (port & 0xC1) {
    case 0x40: return sms_vdp_vcount(s);
    case 0x41: return sms_vdp_hcount(s);
    case 0x80: return sms_vdp_read_data(&s->vdp);
    case 0x81: return sms_vdp_read_status(&s->vdp);
    case 0xC0: return (uint8_t)~(pad_bits(s->pad[0]) | (pad_bits(s->pad[1]) & 3) << 6);
    case 0xC1: return port_dd(s);
    default: return 0xFF;
    }
}

void z80_out(Z80 *z, uint16_t port, uint8_t v) {
    Sms *s = z->bus;
    if (s->vdp.gg && (port & 0xFF) == 6) {  /* the PSG's stereo register (SMS Power, Game Gear: port $06) */
        sn76489_run(&s->psg, z->tstates);
        s->psg.stereo = v;
        return;
    }
    if (s->vdp.gg && (port & 0xFF) < 6) return;  /* shortcut: the link port is ignored */
    switch (port & 0xC1) {
    case 0x00: s->mem_ctrl = v; break;
    case 0x01: s->io_ctrl = v; break;
    case 0x40: case 0x41: sn76489_run(&s->psg, z->tstates); sn76489_write(&s->psg, v); break;
    case 0x80: sms_vdp_write_data(&s->vdp, v); s->writes++; break;
    case 0x81: sms_vdp_write_ctrl(&s->vdp, v); s->writes++; break;
    default: break;
    }
}

/* ---- recompiled code ---- */
uint32_t sms_rom_hash(const uint8_t *rom, size_t size) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; i++) h = (h ^ rom[i]) * 16777619u;
    return h;
}

unsigned sms_page_at(const SmsCart *c, uint16_t a) {
    return a < 0x0400 && c->mapper == SMS_MAPPER_SEGA ? 0 : c->page[1 + (a >> 14)];
}

void sms_step(Sms *s) {
    uint64_t before = s->cpu.tstates;
    SmsRecompFn f = NULL;
    if (s->recomp_on && !s->cpu.halted && s->cpu.pc < SMS_CODE_SPAN)
        f = sms_recomp_program->lookup(s->cpu.pc, sms_page_at(&s->cart, s->cpu.pc));
    if (f) {
        f(&s->cpu);
        s->cycles_native += s->cpu.tstates - before;
    } else {
        if (s->misses && !sms_mapped_8k(&s->cart) && s->cpu.pc < SMS_CODE_SPAN) {
            unsigned page = sms_page_at(&s->cart, s->cpu.pc);
            if (page < (s->cart.size + SMS_ROM_BANK - 1) / SMS_ROM_BANK) s->misses[sms_code_index(page, s->cpu.pc)] = 1;
        }
        z80_step(&s->cpu);
        s->cycles_interp += s->cpu.tstates - before;
    }
}

size_t sms_miss_slots(const Sms *s) {
    return sms_code_index((unsigned)((s->cart.size + SMS_ROM_BANK - 1) / SMS_ROM_BANK), 0);
}

void sms_misses_write(const Sms *s, FILE *f) {
    for (size_t i = 0, n = sms_miss_slots(s); i < n; i++)
        if (s->misses[i]) fprintf(f, "MISS $%04X page %u\n", (unsigned)(i % SMS_CODE_SPAN), (unsigned)(i / SMS_CODE_SPAN));
}

size_t sms_misses_merge(Sms *s, const char *path) {
    size_t n = sms_miss_slots(s), fresh = 0;
    uint8_t *known = calloc(n, 1);
    if (!known) return 1;
    FILE *f = fopen(path, "r");
    char line[64];
    unsigned pc, page;
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x page %u", &pc, &page) == 2 && pc < SMS_CODE_SPAN && sms_code_index(page, (uint16_t)pc) < n)
            known[sms_code_index(page, (uint16_t)pc)] = 1;
    if (f) fclose(f);
    for (size_t i = 0; i < n; i++) fresh += s->misses[i] && !known[i], s->misses[i] |= known[i];
    free(known);
    return fresh;
}

/* ---- the machine ---- */
unsigned sms_lines(const Sms *s) { return s->pal ? SMS_LINES_PAL : SMS_LINES_NTSC; }

void sms_reset(Sms *s) {
    memset(&s->cpu, 0, sizeof s->cpu);
    s->cpu.bus = s;
    z80_reset(&s->cpu);
    s->cpu.sp = 0xDFF0;  /* where the BIOS leaves it */
    memset(s->ram, 0, sizeof s->ram);
    uint8_t gg = s->vdp.gg;
    memset(&s->vdp, 0, sizeof s->vdp);
    s->vdp.gg = gg;
    /* the registers as the BIOS leaves them (Genesis Plus GX): some games never set them all */
    static const uint8_t bios_reg[16] = {0x36, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0, 0, 0, 0xFF};
    memcpy(s->vdp.reg, bios_reg, sizeof bios_reg); s->vdp.line_counter = 0xFF;
    s->cart.page[0] = 0, s->cart.page[1] = 0;
    s->cart.page[2] = sms_mapped_8k(&s->cart) ? 0 : 1;
    s->cart.page[3] = s->cart.mapper == SMS_MAPPER_SEGA || s->cart.mapper == SMS_MAPPER_KOREAN ? 2 : 0;
    s->mem_ctrl = 0xAB, s->io_ctrl = 0xFF;
    s->pause = 0;
    s->line = 0;
    s->line_start = 0;
    s->frames = 0;
    s->cycles_native = s->cycles_interp = 0;
    s->samples_made = 0;
    s->n_samples = 0;
    sn76489_reset(&s->psg);
}

int sms_init(Sms *s, const uint8_t *rom, size_t size, int pal, int gg) {
    if (!rom || !size) return 1;
    memset(s, 0, sizeof *s);
    s->cart.data = rom;
    s->cart.size = size;
    s->cart.mapper = (uint8_t)sms_mapper(rom, size);
    s->pal = pal && !gg;  /* every Game Gear is 60 Hz */
    s->vdp.gg = (uint8_t)(gg != 0);
    /* shortcut: MSX slots are 8 KB, use the interpreter until code generation supports that layout. */
    s->recomp_on = !sms_mapped_8k(&s->cart) && sms_recomp_program && sms_recomp_program->rom_hash == sms_rom_hash(rom, size);
    sms_reset(s);
    return 0;
}

static uint64_t sample_time(const Sms *s, uint64_t n) {
    return n * (uint64_t)(s->pal ? SMS_CLOCK_PAL : SMS_CLOCK_NTSC) / SMS_SAMPLE_RATE;
}

void sms_frame(Sms *s, uint16_t pad0, uint16_t pad1) {
    s->pad[0] = pad0, s->pad[1] = pad1;
    int pause = ((pad0 | pad1) & PAD_START) != 0;
    if (pause && !s->pause && !s->vdp.gg) z80_nmi(&s->cpu);  /* Pause is the Z80's NMI, on the press */
    s->pause = (uint8_t)pause;
    s->n_samples = 0;
    unsigned lines = sms_lines(s);
    for (unsigned line = 0; line < lines; line++) {
        s->line = line;
        sms_vdp_line(s, line);
        uint64_t end = s->line_start + SMS_LINE_TSTATES;
        s->line_end = end;
        while (s->cpu.tstates < end)
            /* the flag rises within an instruction: one that reads the status port in it
             * clears the flag before the interrupt is taken (Monster Truck Wars polls it) */
            if (s->vdp.irq_hold || !sms_vdp_irq(&s->vdp) || !z80_interrupt(&s->cpu)) s->vdp.irq_hold = 0, sms_step(s);
        for (uint64_t t; (t = sample_time(s, s->samples_made + 1)) <= end; s->samples_made++) {
            sn76489_run(&s->psg, t);
            if (s->n_samples < sizeof s->samples / sizeof s->samples[0]) {
                s->samples[s->n_samples] = sn76489_take(&s->psg, &s->samples_r[s->n_samples]);
                s->n_samples++;
            }
        }
        s->line_start = end;
    }
    s->frames++;
}

/* ---- save states: the machine without the ROM pointer ---- */
#define STATE_VERSION 2  /* raised when what a state holds changes */

static uint32_t game(const Sms *s) { return zip_crc32(s->cart.data, s->cart.size); }

int sms_save(const Sms *s, const char *path) {
    Sms copy = *s;
    copy.cart.data = NULL;
    copy.cpu.bus = NULL;
    copy.misses = NULL;
    return state_file_save(path, "SMS", STATE_VERSION, game(s), &(StatePart){&copy, sizeof copy}, 1) != 0;
}

/* Why the loaded state l cannot run on s's game, or NULL. A state is the
 * machine's struct as saved, so a crafted file can hold any value: what the
 * game fixes is taken from s, registers are cut to their bits, and the clocks
 * the machine catches up one step at a time are checked (tests/fuzz:
 * fuzz_state_mastersystem, fuzz_state_gamegear). */
static const char *state_bad(const Sms *s, Sms *l) {
    l->cart.mapper = s->cart.mapper, l->pal = s->pal, l->vdp.gg = s->vdp.gg;
    l->vdp.addr &= 0x3FFF;
    Sn76489 *p = &l->psg;
    for (int i = 0; i < 4; i++) p->vol[i] &= 15, p->out[i] &= 1;
    for (int i = 0; i < 3; i++) p->period[i] &= 0x3FF;
    p->noise &= 7, p->latch &= 7;
    if (l->n_samples > sizeof l->samples / sizeof l->samples[0]) return "the sound buffer out of range";
    if (l->line >= sms_lines(l)) return "the line out of range";
    /* between frames: the CPU at the frame's end, the sound within a frame of it */
    uint64_t start = l->line_start, frame = (uint64_t)SMS_LINE_TSTATES * SMS_LINES_PAL;
    if (start >= 1ull << 56 || l->samples_made >= UINT64_MAX / SMS_CLOCK_NTSC - 1 || p->next >= 1ull << 56)  /* centuries: no sum below overflows */
        return "the clocks out of range";
    if (l->cpu.tstates < start || l->cpu.tstates > start + SMS_LINE_TSTATES || p->next + frame < start ||
        p->next > start + frame || sample_time(l, l->samples_made) > start || sample_time(l, l->samples_made + 1) + frame < start)
        return "the clocks out of step";
    return NULL;
}

int sms_load(Sms *s, const char *path, char *err, size_t errlen) {
    static Sms loaded;
    if (state_file_load(path, "SMS", STATE_VERSION, game(s), &(StatePart){&loaded, sizeof loaded}, 1, err, errlen)) return 1;
    const char *bad = state_bad(s, &loaded);
    if (bad) { snprintf(err, errlen, "damaged: %s", bad); return 1; }
    const uint8_t *rom = s->cart.data;
    size_t rom_size = s->cart.size;
    uint8_t *misses = s->misses;
    int recomp_on = s->recomp_on;
    *s = loaded;
    s->cart.data = rom;
    s->cart.size = rom_size;
    s->misses = misses;
    s->recomp_on = recomp_on;
    s->cpu.bus = s;
    return 0;
}
