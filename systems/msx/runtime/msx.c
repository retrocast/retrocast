/* The MSX1 (msx.h): slots, the PPI and keyboard, the PSG and the
 * joysticks, the cartridge's mapper and Konami's SCC, and a frame's timeline. */
#include <string.h>

#include "input_log.h"
#include "msx.h"
#include "recomp_rt.h"
#include "state_file.h"
#include "zip.h"  /* zip_crc32 */

/* ---- the cartridge ---- */

/* openMSX's guess (RomFactory): count the LD (nnnn),A of the ROM by the
 * mapper whose bank register is at nnnn; the most wins (n[MSX_PLAIN] stays 0). Up to 64 KB with
 * no such stores, a plain ROM. */
unsigned msx_mapper(const uint8_t *rom, size_t size) {
    if (size <= 0x8000) return MSX_PLAIN;
    unsigned special = msx_special_mapper(rom, size);
    if (special != MSX_PLAIN) return special;
    switch (zip_crc32(rom, size)) {  /* where the guess is wrong: the mapper openMSX's database gives */
    case 0x637F0494: case 0x8CF0E6C0: case 0x1B10CF79: return MSX_ASCII8;  /* Batman, Bomber King, Eiwa Jiten (J) */
    case 0x67BF8337: case 0xA0481321: case 0x4D884352: case 0xAB6CD62C: return MSX_ASCII16;  /* Black Onyx II, King Knight x3 (J) */
    default: break;
    }
    unsigned n[5] = {0};
    for (size_t i = 0; i + 2 < size; i++) {
        if (rom[i] != 0x32) continue;
        switch (rom[i + 1] | rom[i + 2] << 8) {
        case 0x5000: case 0x9000: case 0xB000: n[MSX_KONAMI_SCC]++; break;
        case 0x4000: case 0x8000: case 0xA000: n[MSX_KONAMI]++; break;
        case 0x6800: case 0x7800: n[MSX_ASCII8]++; break;
        case 0x6000: n[MSX_KONAMI]++, n[MSX_ASCII8]++, n[MSX_ASCII16]++; break;
        case 0x7000: n[MSX_KONAMI_SCC]++, n[MSX_ASCII8]++, n[MSX_ASCII16]++; break;
        case 0x77FF: n[MSX_ASCII16]++; break;
        default: break;
        }
    }
    if (n[MSX_ASCII8]) n[MSX_ASCII8]--;
    /* a tie goes to the later of openMSX's list: Konami SCC, Konami, ASCII 8, ASCII 16 */
    static const uint8_t order[] = {MSX_KONAMI_SCC, MSX_KONAMI, MSX_ASCII8, MSX_ASCII16};
    unsigned best = MSX_PLAIN;
    for (unsigned i = 0; i < 4; i++)
        if (n[order[i]] && n[order[i]] >= n[best]) best = order[i];
    if (best == MSX_PLAIN && size > 0x10000) best = MSX_ASCII8;  /* shortcut: a large ROM with no bank stores found; openMSX asks its database */
    return best;
}

/* Where a plain cartridge sits: from its "AB" header's start address. */
static uint32_t plain_base(const uint8_t *rom, size_t size) {
    if (size > 0xC000) return 0;
    if (size > 0x8000) return rom[0x4000] == 'A' && rom[0x4001] == 'B' && !(rom[0] == 'A' && rom[1] == 'B') ? 0 : 0x4000;
    if (size < 4) return 0x4000;  /* too short for a header's INIT address */
    unsigned init = (unsigned)(rom[2] | rom[3] << 8), basic = size > 9 ? (unsigned)(rom[8] | rom[9] << 8) : 0;
    if (size <= 0x4000 && rom[0] == 'A' && rom[1] == 'B' && ((init & 0xC000) == 0x8000 || (!init && (basic & 0xC000) == 0x8000)))
        return 0x8000;
    return 0x4000;
}

static long bank_offset(const Msx *m, unsigned bank, unsigned size_shift, uint16_t a) {
    size_t banks = (m->size + ((size_t)1 << size_shift) - 1) >> size_shift, at;
    at = ((size_t)bank % banks << size_shift) | (a & ((1u << size_shift) - 1));
    return at < m->size ? (long)at : -1;
}

/* The ROM offset the cartridge's slot gives at a, or -1 (nothing: $FF). */
static long cart_offset(const Msx *m, uint16_t a) {
    if (m->mapper == MSX_PLAIN) {
        size_t off = (uint16_t)(a - m->base);
        if (m->base == 0x8000) return off < 0x4000 && off < m->size ? (long)off : -1;  /* page 2 only (openMSX's Page2) */
        if (m->size <= 0x8000) {  /* repeated through the slot, as openMSX's mirrored plain ROMs */
            size_t span = 0x2000;
            while (span < m->size) span <<= 1;
            off %= span;
        }
        return off < m->size ? (long)off : -1;
    }
    if (m->mapper == MSX_CROSSBLAIM) {
        unsigned bank = m->bank[2] & 3;
        if (a >= 0x4000 && a < 0x8000) return bank_offset(m, 0, 14, a);
        if (bank < 2) return bank_offset(m, 1, 14, a);
        return a >= 0x8000 && a < 0xC000 ? bank_offset(m, bank, 14, a) : -1;
    }
    if (a < 0x4000 || a >= 0xC000) return -1;  /* shortcut: nothing outside $4000-$BFFF; some boards repeat their banks there */
    if (m->mapper == MSX_ASCII16 || m->mapper == MSX_RTYPE) return bank_offset(m, m->bank[(a - 0x4000) >> 13 & 2], 14, a);
    unsigned bank = m->bank[(a - 0x4000) >> 13];
    if (m->mapper == MSX_GAMEMASTER2) {
        if (bank & 0x10) return -1;  /* SRAM code runs through the interpreter */
        bank &= 15;
    }
    return bank_offset(m, bank, 13, a);
}

static int scc_at(const Msx *m, uint16_t a) {
    return m->mapper == MSX_KONAMI_SCC && m->scc_on && a >= 0x9800 && a < 0xA000;
}

static uint8_t cart_read(Msx *m, uint16_t a) {
    if (m->mapper == MSX_GAMEMASTER2 && a >= 0x6000 && a < 0xC000) {
        unsigned bank = m->bank[(a - 0x4000) >> 13];
        if (bank & 0x10) return m->sram[((bank & 0x20) << 7) | (a & 0x0FFF)];
    }
    if (scc_at(m, a)) {
        unsigned off = a & 0xFF;
        if (off < 0x80) return (uint8_t)m->scc.wave[off >> 5][off & 31];
        if (off >= 0xA0 && off < 0xC0) return (uint8_t)m->scc.wave[3][off & 31];
        return 0xFF;
    }
    long off = cart_offset(m, a);
    return off < 0 ? 0xFF : m->rom[off];
}

static void scc_write(Scc *c, unsigned off, uint8_t v) {
    if (off < 0x80) { c->wave[off >> 5][off & 31] = (int8_t)v; return; }
    if (off >= 0xA0) return;  /* shortcut: the deformation register ($98E0) is not modelled */
    unsigned r = off & 15;
    if (r < 10) c->period[r >> 1] = (uint16_t)(r & 1 ? (c->period[r >> 1] & 0xFF) | (v & 15) << 8 : (c->period[r >> 1] & 0xF00) | v);
    else if (r < 15) c->vol[r - 10] = v & 15;
    else c->enable = v & 31;
}

static void cart_write(Msx *m, uint16_t a, uint8_t v) {
    switch (m->mapper) {
    case MSX_KONAMI:
        if (a >= 0x6000 && a < 0xC000) m->bank[(a - 0x4000) >> 13] = v;
        break;
    case MSX_KONAMI_SCC:
        if (m->scc_on && a >= 0x9800 && a < 0xA000) scc_write(&m->scc, a & 0xFF, v);
        else if (a >= 0x5000 && a < 0xC000 && (a & 0x1800) == 0x1000) {  /* $5000, $7000, $9000, $B000 */
            m->bank[(a - 0x4000) >> 13] = v;
            if (a >= 0x9000 && a < 0x9800) m->scc_on = (v & 0x3F) == 0x3F;
        }
        break;
    case MSX_ASCII8:
        if (a >= 0x6000 && a < 0x8000) m->bank[(a >> 11) & 3] = v;
        break;
    case MSX_ASCII16:
        if (a >= 0x6000 && a < 0x6800) m->bank[0] = v;
        else if (a >= 0x7000 && a < 0x7800) m->bank[2] = v;
        break;
    case MSX_RTYPE:
        /* Two ROM chips. The smaller chip ignores address bit 3. */
        if (a >= 0x4000 && a < 0x8000) m->bank[2] = v & (v & 0x10 ? 0x17 : 0x1F);
        break;
    case MSX_CROSSBLAIM:
        m->bank[2] = v & 3;
        break;
    case MSX_GAMEMASTER2:
        if (a >= 0x6000 && a < 0xB000 && !(a & 0x1000)) {
            m->bank[(a - 0x4000) >> 13] = v & 0x3F;
            if (v & 0x10) m->sram_write_page = (v >> 5) & 1;
        } else if (a >= 0xB000 && a < 0xC000 && (m->bank[3] & 0x10)) {
            /* The last window enables writes, using the last selected SRAM page. */
            m->sram[(m->sram_write_page << 12) | (a & 0x0FFF)] = v;
        }
        break;
    default: break;
    }
}

/* ---- memory: four slots, page by page ---- */
static unsigned slot_of(const Msx *m, uint16_t a) { return m->slots >> (a >> 14 << 1) & 3; }

static uint8_t msx_read(Msx *m, uint16_t a) {
    switch (slot_of(m, a)) {
    case 0: return a < m->bios_size ? m->bios[a] : 0xFF;
    case 1: return cart_read(m, a);
    case 3: return m->ram[a];
    default: return 0xFF;
    }
}

static void msx_write(Msx *m, uint16_t a, uint8_t v) {
    switch (slot_of(m, a)) {
    case 1: cart_write(m, a, v); break;
    case 3: m->ram[a] = v; break;
    default: break;
    }
}

/* ---- I/O ---- */

/* The keyboard row the PPI's port C picks, 0 = pressed. Pad 1 presses
 * rows 4 (M), 6 (F1), 7 (F5, Esc, Return) and 8 (Space, the cursor keys). */
static uint8_t key_row(const Msx *m, unsigned row) {
    uint16_t p = m->pad[0];
    uint8_t down = 0;
    switch (row) {
    case 4: down = p & PAD_A ? 0x04 : 0; break;
    case 6: down = p & PAD_START ? 0x20 : 0; break;
    case 7: down = (uint8_t)((p & PAD_SELECT ? 0x02 : 0) | (p & PAD_Y ? 0x04 : 0) | (p & PAD_X ? 0x80 : 0)); break;
    case 8: down = (uint8_t)((p & PAD_B ? 0x01 : 0) | (p & PAD_LEFT ? 0x10 : 0) | (p & PAD_UP ? 0x20 : 0) |
                             (p & PAD_DOWN ? 0x40 : 0) | (p & PAD_RIGHT ? 0x80 : 0)); break;
    default: break;
    }
    return (uint8_t)~(down | (row < sizeof m->typed ? m->typed[row] : 0));
}

/* The PSG's port A: the joystick port B's bit 6 picks: up, down, left,
 * right, trigger A, trigger B (0 = pressed); bit 6 the keyboard's layout
 * (1: not Japanese), bit 7 the cassette (none: 1). */
static uint8_t joystick(const Msx *m) {
    uint16_t p = m->pad[m->psg.reg[15] >> 6 & 1];
    return (uint8_t)~((p & PAD_UP ? 1 : 0) | (p & PAD_DOWN ? 2 : 0) | (p & PAD_LEFT ? 4 : 0) | (p & PAD_RIGHT ? 8 : 0) |
                      (p & PAD_B ? 0x10 : 0) | (p & PAD_A ? 0x20 : 0));
}

static uint8_t msx_in(Msx *m, uint16_t port) {
    switch (port & 0xFF) {
    case 0x98: return tms9918_read_data(&m->vdp);
    case 0x99: return tms9918_read_status(&m->vdp);
    case 0xA2: return m->psg.addr == 14 ? joystick(m) : ay8910_read(&m->psg);
    case 0xA8: return m->slots;
    case 0xA9: return key_row(m, m->ppi_c & 15);
    case 0xAA: return m->ppi_c;
    default: return 0xFF;
    }
}

static void msx_out(Msx *m, uint16_t port, uint8_t v) {
    switch (port & 0xFF) {
    case 0x98: tms9918_write_data(&m->vdp, v); break;
    case 0x99: tms9918_write_ctrl(&m->vdp, v); break;
    case 0xA0: ay8910_address(&m->psg, v); break;
    case 0xA1: ay8910_run(&m->psg, m->cpu.tstates); ay8910_write(&m->psg, v); break;
    case 0xA8: m->slots = v; break;
    case 0xAA: m->ppi_c = v; break;  /* shortcut: the key click (bit 7) and the cassette are not heard */
    case 0xAB:  /* the PPI's control: with bit 7 clear, set or clear one bit of port C */
        if (!(v & 0x80)) m->ppi_c = (uint8_t)(v & 1 ? m->ppi_c | 1 << (v >> 1 & 7) : m->ppi_c & ~(1 << (v >> 1 & 7)));
        break;
    default: break;
    }
}

/* ---- sound: the PSG and the SCC ---- */
#define SCC_STEP 16

static void msx_audio(Msx *m, uint64_t t) {
    ay8910_run(&m->psg, t);
    if (m->mapper != MSX_KONAMI_SCC) return;
    Scc *c = &m->scc;
    for (; c->next <= t; c->next += SCC_STEP) {
        float sum = 0;
        for (int i = 0; i < 5; i++) {
            for (c->count[i] -= SCC_STEP; c->count[i] <= 0; c->count[i] += c->period[i] + 1) c->pos[i] = (c->pos[i] + 1) & 31;
            if (c->enable >> i & 1) sum += c->wave[i < 4 ? i : 3][c->pos[i]] * c->vol[i] * (1.0f / (128 * 15));
        }
        c->acc += sum * 0.2f;
        c->steps++;
    }
}

static float msx_take(Msx *m) {
    Scc *c = &m->scc;
    float scc = c->steps ? c->acc / (float)c->steps : 0;
    c->acc = 0, c->steps = 0;
    return ay8910_take(&m->psg) + scc;
}

void msx_reset(Msx *m) {
    memset(&m->cpu, 0, sizeof m->cpu);
    m->cpu.bus = m;
    z80_reset(&m->cpu);
    tms9918_reset(&m->vdp);
    m->line = 0;
    m->line_start = 0;
    m->frames = 0;
    m->samples_made = 0;
    m->n_samples = 0;
    memset(m->ram, 0, sizeof m->ram);
    m->slots = 0;
    m->ppi_c = 0;
    m->scc_on = 0;
    m->sram_write_page = 0;
    memset(&m->scc, 0, sizeof m->scc);
    m->scc.next = SCC_STEP;
    for (int i = 0; i < 5; i++) m->scc.count[i] = 1;
    for (int i = 0; i < 4; i++)  /* Konami's boards start on banks 0-3, ASCII's on 0 */
        m->bank[i] = (uint8_t)(m->mapper == MSX_KONAMI || m->mapper == MSX_KONAMI_SCC ||
                              m->mapper == MSX_GAMEMASTER2 ? i : 0);
    if (m->mapper == MSX_RTYPE) m->bank[0] = 0x17;
    ay8910_reset(&m->psg);
}

/* ---- the Z80's bus ---- */
uint8_t z80_fetch(Z80 *z, uint16_t pc) {
    z->tstates++;  /* the wait state on every M1 */
    return msx_read(z->bus, pc);
}
uint8_t z80_read(Z80 *z, uint16_t a) { return msx_read(z->bus, a); }
void z80_write(Z80 *z, uint16_t a, uint8_t v) { msx_write(z->bus, a, v); }
void z80_idle(Z80 *z, uint16_t a, unsigned n) { (void)z, (void)a, (void)n; }
uint8_t z80_irq_ack(Z80 *z) { (void)z; return 0xFF; }  /* IM 1: RST $38 */
uint8_t z80_in(Z80 *z, uint16_t port) { return msx_in(z->bus, port); }
void z80_out(Z80 *z, uint16_t port, uint8_t v) { msx_out(z->bus, port, v); }

/* ---- recompiled code ---- */
uint32_t msx_rom_hash(const uint8_t *rom, size_t size) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; i++) h = (h ^ rom[i]) * 16777619u;
    return h;
}

int msx_code_bank(const Msx *m, uint16_t pc) {
    if (slot_of(m, pc) != 1 || scc_at(m, pc)) return -1;
    long off = cart_offset(m, pc);
    return off < 0 ? -1 : (int)(off >> 13);
}

size_t msx_miss_slots(const Msx *m) { return ((m->size + 0x1FFF) >> 13) * (size_t)0x10000; }

void msx_misses_write(const Msx *m, FILE *f) {
    for (size_t i = 0, n = msx_miss_slots(m); i < n; i++)
        if (m->misses[i]) fprintf(f, "MISS $%04X bank %u\n", (unsigned)(i & 0xFFFF), (unsigned)(i >> 16));
}

int msx_misses_save(Msx *m, const char *path) {
    size_t n = msx_miss_slots(m);
    FILE *f = fopen(path, "r");
    char line[128];
    unsigned pc, bank;
    int fresh = 0;
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x bank %u", &pc, &bank) == 2 && pc < 0x10000 && ((size_t)bank << 16) < n)
            m->misses[(size_t)bank << 16 | pc] = 2;
    if (f) fclose(f);
    for (size_t i = 0; i < n; i++) fresh |= m->misses[i] == 1;
    if (!fresh) return 0;
    if (!(f = fopen(path, "w"))) return -1;
    msx_misses_write(m, f);
    return fclose(f) ? -1 : 0;
}

static void step(Msx *m) {
    uint64_t before = m->cpu.tstates;
    int bank = (m->recomp_on || m->misses) && !m->cpu.halted ? msx_code_bank(m, m->cpu.pc) : -1;
    MsxRecompFn f = m->recomp_on && bank >= 0 ? msx_recomp_program->lookup(m->cpu.pc, (unsigned)bank) : NULL;
    if (f) {
        f(&m->cpu);
        m->cycles_native += m->cpu.tstates - before;
    } else {
        if (m->misses && bank >= 0) m->misses[(size_t)bank << 16 | m->cpu.pc] = 1;
        z80_step(&m->cpu);
        m->cycles_interp += m->cpu.tstates - before;
    }
}

/* ---- the machine ---- */
unsigned msx_lines(const Msx *m) { return m->pal ? MSX_LINES_PAL : MSX_LINES_NTSC; }

int msx_is_cart(const char *path) {
    const char *dot = path ? strrchr(path, '.') : NULL;
    if (!dot || strlen(dot) != 4) return 0;
    char e[4] = {(char)(dot[1] | 32), (char)(dot[2] | 32), (char)(dot[3] | 32), 0};
    return !strcmp(e, "rom") || !strcmp(e, "mx1") || !strcmp(e, "mx2");
}

int msx_init(Msx *m, const uint8_t *rom, size_t size, const uint8_t *bios, size_t bios_size, int pal) {
    if (!rom || !size || size > 0x400000 || !bios || (bios_size != 0x8000 && bios_size != 0xC000)) return 1;
    memset(m, 0, sizeof *m);
    m->rom = rom;
    m->size = size;
    m->bios = bios;
    m->bios_size = bios_size;
    m->pal = pal;
    m->mapper = (uint8_t)msx_mapper(rom, size);
    if (m->mapper == MSX_GAMEMASTER2) memset(m->sram, 0xFF, sizeof m->sram);
    m->base = plain_base(rom, size);
    m->recomp_on = msx_recomp_program && msx_recomp_program->rom_hash == msx_rom_hash(rom, size);
    msx_reset(m);
    return 0;
}

static uint64_t sample_time(const Msx *m, uint64_t n) {
    return n * (uint64_t)(m->pal ? MSX_CLOCK_PAL : MSX_CLOCK_NTSC) / MSX_SAMPLE_RATE;
}

void msx_frame(Msx *m, uint16_t pad0, uint16_t pad1) {
    m->pad[0] = pad0, m->pad[1] = pad1;
    m->n_samples = 0;
    for (unsigned line = 0, lines = msx_lines(m); line < lines; line++) {
        m->line = line;
        tms9918_line(&m->vdp, line);
        uint64_t end = m->line_start + MSX_LINE_TSTATES;
        while (m->cpu.tstates < end)
            if (!tms9918_irq(&m->vdp) || !z80_interrupt(&m->cpu)) step(m);
        for (uint64_t t; (t = sample_time(m, m->samples_made + 1)) <= end; m->samples_made++) {
            msx_audio(m, t);
            float v = msx_take(m);
            if (m->n_samples < sizeof m->samples / sizeof m->samples[0]) m->samples[m->n_samples++] = v;
        }
        m->line_start = end;
    }
    m->frames++;
}

/* ---- save states ---- */
enum { STATE_VERSION = 1, GAMEMASTER2_STATE_VERSION = 2 };

static size_t state_size(const Msx *m) {
    /* Preserve the original state layout for cartridges without SRAM. */
    return m->mapper == MSX_GAMEMASTER2 ? sizeof *m : offsetof(Msx, sram);
}

static unsigned state_version(const Msx *m) {
    return m->mapper == MSX_GAMEMASTER2 ? GAMEMASTER2_STATE_VERSION : STATE_VERSION;
}

static uint32_t game(const Msx *m) { return zip_crc32(m->rom, m->size); }

int msx_save(const Msx *m, const char *path) {
    static Msx copy;
    copy = *m;
    copy.rom = NULL, copy.bios = NULL, copy.cpu.bus = NULL, copy.misses = NULL;
    return state_file_save(path, "MSX", state_version(m), game(m), &(StatePart){&copy, state_size(m)}, 1) != 0;
}

/* Why the loaded state l cannot run on m's game, or NULL, as the SG-1000's
 * (tests/fuzz: fuzz_state_msx). */
static const char *state_bad(const Msx *m, Msx *l) {
    if ((m->mapper == MSX_RTYPE || m->mapper == MSX_CROSSBLAIM || m->mapper == MSX_GAMEMASTER2) && l->mapper != m->mapper)
        return "saved with a different cartridge mapper";
    l->mapper = m->mapper, l->base = m->base, l->bios_size = m->bios_size, l->pal = m->pal;
    if (m->mapper == MSX_GAMEMASTER2) {
        l->bank[0] = 0;
        l->sram_write_page &= 1;
    }
    l->scc_on &= 1;
    tms9918_fix(&l->vdp);
    ay8910_fix(&l->psg);
    Scc *c = &l->scc;
    for (int i = 0; i < 5; i++) {
        c->period[i] &= 0xFFF, c->vol[i] &= 15, c->pos[i] &= 31;
        if (c->count[i] < -SCC_STEP || c->count[i] > 0x1000) return "the SCC out of range";  /* each step's loop is short */
    }
    c->enable &= 31;
    if (l->n_samples > sizeof l->samples / sizeof l->samples[0]) return "the sound buffer out of range";
    if (l->line >= msx_lines(l)) return "the line out of range";
    /* the SCC's clock runs only on its board */
    uint64_t start = l->line_start, frame = (uint64_t)MSX_LINE_TSTATES * MSX_LINES_PAL;
    if (start >= 1ull << 56 || l->samples_made >= UINT64_MAX / MSX_CLOCK_NTSC - 1 || l->psg.next >= 1ull << 56 || c->next >= 1ull << 56)
        return "the clocks out of range";
    if (l->cpu.tstates < start || l->cpu.tstates > start + MSX_LINE_TSTATES || l->psg.next + frame < start ||
        l->psg.next > start + frame || (l->mapper == MSX_KONAMI_SCC && (c->next + frame < start || c->next > start + frame)) ||
        sample_time(l, l->samples_made) > start || sample_time(l, l->samples_made + 1) + frame < start)
        return "the clocks out of step";
    return NULL;
}

int msx_load(Msx *m, const char *path, char *err, size_t errlen) {
    static Msx loaded;
    if (state_file_load(path, "MSX", state_version(m), game(m), &(StatePart){&loaded, state_size(m)}, 1, err, errlen)) return 1;
    const char *bad = state_bad(m, &loaded);
    if (bad) { snprintf(err, errlen, "damaged: %s", bad); return 1; }
    const uint8_t *rom = m->rom, *bios = m->bios;
    size_t size = m->size;
    uint8_t *misses = m->misses;
    int recomp_on = m->recomp_on;
    memcpy(m, &loaded, state_size(m));
    m->rom = rom, m->size = size, m->bios = bios;
    m->misses = misses;
    m->recomp_on = recomp_on;
    m->cpu.bus = m;
    return 0;
}
