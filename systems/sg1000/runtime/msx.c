/* The MSX1 (sg1000.h, msx.h): slots, the PPI and keyboard, the PSG and the
 * joysticks, the cartridge's mapper and Konami's SCC. */
#include <string.h>

#include "input_log.h"
#include "msx.h"
#include "zip.h"  /* zip_crc32 */

/* ---- the cartridge ---- */

/* openMSX's guess (RomFactory): count the LD (nnnn),A of the ROM by the
 * mapper whose bank register is at nnnn; the most wins (n[MSX_PLAIN] stays 0). Up to 64 KB with
 * no such stores, a plain ROM. */
unsigned sg_msx_mapper(const uint8_t *rom, size_t size) {
    if (size <= 0x8000) return MSX_PLAIN;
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
uint32_t msx_plain_base(const uint8_t *rom, size_t size) {
    if (size > 0xC000) return 0;
    if (size > 0x8000) return rom[0x4000] == 'A' && rom[0x4001] == 'B' && !(rom[0] == 'A' && rom[1] == 'B') ? 0 : 0x4000;
    unsigned init = (unsigned)(rom[2] | rom[3] << 8), basic = size > 9 ? (unsigned)(rom[8] | rom[9] << 8) : 0;
    if (size <= 0x4000 && rom[0] == 'A' && rom[1] == 'B' && ((init & 0xC000) == 0x8000 || (!init && (basic & 0xC000) == 0x8000)))
        return 0x8000;
    return 0x4000;
}

static uint8_t bank_byte(const Sg *s, unsigned bank, unsigned size_shift, uint16_t a) {
    size_t banks = (s->size + ((size_t)1 << size_shift) - 1) >> size_shift, at;
    at = ((size_t)bank % banks << size_shift) | (a & ((1u << size_shift) - 1));
    return at < s->size ? s->rom[at] : 0xFF;
}

static uint8_t cart_read(Sg *s, uint16_t a) {
    const Msx *m = &s->msx;
    if (m->mapper == MSX_PLAIN) {
        size_t off = (uint16_t)(a - m->base);
        if (m->base == 0x8000) return off < 0x4000 && off < s->size ? s->rom[off] : 0xFF;  /* page 2 only (openMSX's Page2) */
        if (s->size <= 0x8000) {  /* repeated through the slot, as openMSX's mirrored plain ROMs */
            size_t span = 0x2000;
            while (span < s->size) span <<= 1;
            off %= span;
        }
        return off < s->size ? s->rom[off] : 0xFF;
    }
    if (a < 0x4000 || a >= 0xC000) return 0xFF;  /* shortcut: nothing outside $4000-$BFFF; some boards repeat their banks there */
    if (m->mapper == MSX_KONAMI_SCC && m->scc_on && a >= 0x9800 && a < 0xA000) {
        unsigned off = a & 0xFF;
        if (off < 0x80) return (uint8_t)m->scc.wave[off >> 5][off & 31];
        if (off >= 0xA0 && off < 0xC0) return (uint8_t)m->scc.wave[3][off & 31];
        return 0xFF;
    }
    if (m->mapper == MSX_ASCII16) return bank_byte(s, m->bank[(a - 0x4000) >> 13 & 2], 14, a);
    return bank_byte(s, m->bank[(a - 0x4000) >> 13], 13, a);
}

static void scc_write(Scc *c, unsigned off, uint8_t v) {
    if (off < 0x80) { c->wave[off >> 5][off & 31] = (int8_t)v; return; }
    if (off >= 0xA0) return;  /* shortcut: the deformation register ($98E0) is not modelled */
    unsigned r = off & 15;
    if (r < 10) c->period[r >> 1] = (uint16_t)(r & 1 ? (c->period[r >> 1] & 0xFF) | (v & 15) << 8 : (c->period[r >> 1] & 0xF00) | v);
    else if (r < 15) c->vol[r - 10] = v & 15;
    else c->enable = v & 31;
}

static void cart_write(Sg *s, uint16_t a, uint8_t v) {
    Msx *m = &s->msx;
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
    default: break;
    }
}

/* ---- memory: four slots, page by page ---- */
static unsigned slot_of(const Sg *s, uint16_t a) { return s->msx.slots >> (a >> 14 << 1) & 3; }

uint8_t msx_read(Sg *s, uint16_t a) {
    switch (slot_of(s, a)) {
    case 0: return a < s->msx.bios_size ? s->bios[a] : 0xFF;
    case 1: return cart_read(s, a);
    case 3: return s->msx.ram[a];
    default: return 0xFF;
    }
}

void msx_write(Sg *s, uint16_t a, uint8_t v) {
    switch (slot_of(s, a)) {
    case 1: cart_write(s, a, v); break;
    case 3: s->msx.ram[a] = v; break;
    default: break;
    }
}

/* ---- I/O ---- */

/* The keyboard row the PPI's port C picks, 0 = pressed. Pad 1 presses
 * rows 4 (M), 6 (F1), 7 (F5, Esc, Return) and 8 (Space, the cursor keys). */
static uint8_t key_row(const Sg *s, unsigned row) {
    uint16_t p = s->pad[0];
    uint8_t down = 0;
    switch (row) {
    case 4: down = p & PAD_A ? 0x04 : 0; break;
    case 6: down = p & PAD_START ? 0x20 : 0; break;
    case 7: down = (uint8_t)((p & PAD_SELECT ? 0x02 : 0) | (p & PAD_Y ? 0x04 : 0) | (p & PAD_X ? 0x80 : 0)); break;
    case 8: down = (uint8_t)((p & PAD_B ? 0x01 : 0) | (p & PAD_LEFT ? 0x10 : 0) | (p & PAD_UP ? 0x20 : 0) |
                             (p & PAD_DOWN ? 0x40 : 0) | (p & PAD_RIGHT ? 0x80 : 0)); break;
    default: break;
    }
    return (uint8_t)~down;
}

/* The PSG's port A: the joystick port B's bit 6 picks: up, down, left,
 * right, trigger A, trigger B (0 = pressed); bit 6 the keyboard's layout
 * (1: not Japanese), bit 7 the cassette (none: 1). */
static uint8_t joystick(const Sg *s) {
    uint16_t p = s->pad[s->msx.psg.reg[15] >> 6 & 1];
    return (uint8_t)~((p & PAD_UP ? 1 : 0) | (p & PAD_DOWN ? 2 : 0) | (p & PAD_LEFT ? 4 : 0) | (p & PAD_RIGHT ? 8 : 0) |
                      (p & PAD_B ? 0x10 : 0) | (p & PAD_A ? 0x20 : 0));
}

uint8_t msx_in(Sg *s, uint16_t port) {
    Msx *m = &s->msx;
    switch (port & 0xFF) {
    case 0x98: return tms9918_read_data(&s->vdp);
    case 0x99: return tms9918_read_status(&s->vdp);
    case 0xA2: return m->psg.addr == 14 ? joystick(s) : ay8910_read(&m->psg);
    case 0xA8: return m->slots;
    case 0xA9: return key_row(s, m->ppi_c & 15);
    case 0xAA: return m->ppi_c;
    default: return 0xFF;
    }
}

void msx_out(Sg *s, uint16_t port, uint8_t v) {
    Msx *m = &s->msx;
    switch (port & 0xFF) {
    case 0x98: tms9918_write_data(&s->vdp, v); break;
    case 0x99: tms9918_write_ctrl(&s->vdp, v); break;
    case 0xA0: ay8910_address(&m->psg, v); break;
    case 0xA1: ay8910_run(&m->psg, s->cpu.tstates); ay8910_write(&m->psg, v); break;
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

void msx_audio(Sg *s, uint64_t t) {
    Msx *m = &s->msx;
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

float msx_take(Sg *s) {
    Scc *c = &s->msx.scc;
    float scc = c->steps ? c->acc / (float)c->steps : 0;
    c->acc = 0, c->steps = 0;
    return ay8910_take(&s->msx.psg) + scc;
}

void msx_reset(Sg *s) {
    Msx *m = &s->msx;
    memset(m->ram, 0, sizeof m->ram);
    m->slots = 0;
    m->ppi_c = 0;
    m->scc_on = 0;
    memset(&m->scc, 0, sizeof m->scc);
    m->scc.next = SCC_STEP;
    for (int i = 0; i < 5; i++) m->scc.count[i] = 1;
    for (int i = 0; i < 4; i++)  /* Konami's boards start on banks 0-3, ASCII's on 0 */
        m->bank[i] = (uint8_t)(m->mapper == MSX_KONAMI || m->mapper == MSX_KONAMI_SCC ? i : 0);
    ay8910_reset(&m->psg);
}
