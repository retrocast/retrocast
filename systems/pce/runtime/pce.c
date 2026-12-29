/* The PC Engine machine (pce.h). Memory map, timer, interrupt controller
 * and I/O port as in Charles MacDonald's pcetech.txt and Mesen2's PCE
 * core (from memory); the HuCard mappings as MAME's pce_cart. */
#include "pce.h"

#include "recomp_rt.h"
#include "zip.h"  /* zip_crc32 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TIMER_CLOCKS = 3072 };  /* the timer counts at the fast CPU clock / 1024 */

static int video_irq(const Pce *m) {
    return vdc_irq(&m->video) || (m->sgx.enabled && vdc_irq(&m->sgx.video));
}

static void update_irq(Pce *m) {
    uint8_t lines = (uint8_t)((m->cd.disc && pce_cd_irq(&m->cd) ? HUC_IRQ2 : 0) | (video_irq(m) ? HUC_IRQ1 : 0) | (m->timer_irq ? HUC_TIMER : 0));
    m->cpu.irq = lines & ~m->irq_mask & 7;
}

static unsigned latch_at(const Pce *m) {
    unsigned a = pce_video_latch_at(&m->video);
    if (!m->sgx.enabled) return a;
    unsigned b = pce_video_latch_at(&m->sgx.video);
    if (m->sgx.latched & 1) return b;
    if (m->sgx.latched & 2) return a;
    return a < b ? a : b;
}

static void sound(Pce *m, unsigned clocks) {
    m->psg_rest += clocks;
    m->audio_count += pce_psg_run(&m->psg, m->psg_rest / 6, m->audio + m->audio_count * 2, PCE_AUDIO_MAX - m->audio_count);
    m->psg_rest %= 6;
}

static void tick(Pce *m, unsigned clocks) {
    m->clock += clocks;
    if (m->cd.disc) {  /* up to each sample's end, where the unit's sound joins it */
        for (unsigned left = clocks; left;) {
            unsigned n = (PSG_CLOCKS_PER_SAMPLE - m->psg.clocks) * 6 - m->psg_rest;
            if (n > left) n = left;
            const unsigned before = m->audio_count;
            pce_cd_run(&m->cd, n);
            sound(m, n);
            if (m->audio_count > before) pce_cd_mix(&m->cd, m->audio + before * 2);
            left -= n;
        }
    } else {
        sound(m, clocks);
    }
    if (m->timer_on) {
        m->timer_clock += clocks;
        while (m->timer_clock >= TIMER_CLOCKS) {
            m->timer_clock -= TIMER_CLOCKS;
            if (m->timer_count) {
                m->timer_count--;
            } else {
                m->timer_count = m->timer_reload;
                m->timer_irq = 1;
            }
        }
    }
    for (;;) {
        uint64_t start = m->line_end - PCE_LINE_CLOCKS;
        if (m->point == 0 && m->clock >= start + latch_at(m)) {
            if (m->clock >= start + pce_video_latch_at(&m->video) && !(m->sgx.latched & 1)) {
                pce_video_latch(&m->video);
                if (m->sgx.enabled) m->sgx.latched |= 1;
            }
            if (m->sgx.enabled && m->clock >= start + pce_video_latch_at(&m->sgx.video) && !(m->sgx.latched & 2)) {
                pce_video_latch(&m->sgx.video);
                m->sgx.latched |= 2;
            }
            if (!m->sgx.enabled || m->sgx.latched == 3) m->point = 1;
        } else if (m->point == 1 && m->clock >= start + DISPLAY_AT) {
            if (m->sgx.enabled)
                pce_video_mix_line(&m->video, &m->sgx.video, m->sgx.vpc, m->line);
            else pce_video_display_point(&m->video, m->line);
            m->point = 2;
        } else if (m->point == 2 && m->clock >= start + RASTER_AT) {
            pce_video_raster_point(&m->video);
            if (m->sgx.enabled) pce_video_raster_point(&m->sgx.video);
            m->point = 3;
        } else if (m->point == 3 && m->clock >= m->line_end) {
            pce_video_line(&m->video, m->line);
            if (m->sgx.enabled) pce_video_line(&m->sgx.video, m->line);
            m->line_end += PCE_LINE_CLOCKS;
            m->point = 0;
            m->sgx.latched = 0;
            if (++m->line == PCE_LINES) m->line = 0, m->frame_done = 1;
        } else {
            break;
        }
    }
    update_irq(m);
}

/* The machine lags behind the CPU: only huc6280_clock and the I/O page run
 * it, before anything that can change what the CPU sees. `budget` is what
 * cpu.wait started from, so the clocks not run yet are budget - wait. */
static void sync(Pce *m) {
    int32_t behind = m->budget - m->cpu.wait;
    m->budget = m->cpu.wait = 0;
    if (behind) tick(m, (unsigned)behind);
}

/* Sets cpu.wait to the next point of the line or the timer's end. */
static void schedule(Pce *m) {
    uint64_t start = m->line_end - PCE_LINE_CLOCKS;
    uint64_t at = m->point == 0 ? start + latch_at(m) : m->point == 1 ? start + DISPLAY_AT
                : m->point == 2 ? start + RASTER_AT : m->line_end;
    int32_t n = (int32_t)(at - m->clock);
    if (m->timer_on) {
        int32_t timer = TIMER_CLOCKS * (m->timer_count + 1) - (int32_t)m->timer_clock;
        if (timer < n) n = timer;
    }
    m->budget = m->cpu.wait = n;
}

void huc6280_clock(Huc6280 *c) {
    Pce *m = c->bus;
    sync(m);
    schedule(m);
}

static unsigned cycle(const Pce *m) { return (unsigned)m->cpu.step[m->cpu.fast]; }

static void map_rom(Pce *m) {
    for (unsigned b = 0; b < 128; b++) {
        size_t off;
        if (m->sf2)
            off = b < 0x40 ? b * 0x2000u : (size_t)m->sf2 * 0x80000u + (b - 0x40) * 0x2000u;  /* sf2: 1-4 */
        else if (m->rom_size == 0x60000)  /* 384 KB: 256 KB at $00-$3F, 128 KB at $40-$7F */
            off = b < 0x40 ? (b & 0x1F) * 0x2000u : 0x40000u + (b & 0x0F) * 0x2000u;
        else
            off = (b * 0x2000u) % m->rom_size;
        m->cpu.read_map[b] = m->rom + off % m->rom_size;
    }
    if (m->populous)
        for (unsigned b = 0; b < 4; b++) m->cpu.read_map[0x40 + b] = m->cpu.write_map[0x40 + b] = m->cart_ram + b * 0x2000;
    if (m->cd.disc)  /* a Super System Card's RAM, whatever the card: an older one never looks for it */
        for (unsigned b = 0; b < 24; b++) m->cpu.read_map[0x68 + b] = m->cpu.write_map[0x68 + b] = m->cd.super_ram + b * 0x2000;
}

void pce_map(Pce *m) {
    m->cpu.bus = m;
    map_rom(m);
    for (unsigned b = 0; b < 8; b++) m->cpu.read_map[0x80 + b] = m->cpu.write_map[0x80 + b] = m->cd_ram + b * 0x2000;
    for (unsigned b = 0xF8; b <= 0xFB; b++) m->cpu.read_map[b] = m->cpu.write_map[b] = m->sgx.enabled && b != 0xF8 ? m->sgx.ram[b - 0xF9] : m->ram;
}

static uint8_t reverse(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

int pce_load(Pce *m, const uint8_t *data, size_t size) {
    return pce_load_card(m, data, size, NULL);
}

int pce_load_card(Pce *m, const uint8_t *data, size_t size, const char *name) {
    memset(m, 0, sizeof *m);
    if (size % 0x2000 == 512) data += 512, size -= 512;  /* a copier's header */
    if (!size || size % 0x2000) return -1;
    m->rom = malloc(size);
    if (!m->rom) return -1;
    memcpy(m->rom, data, size);
    m->rom_size = size;
    /* The reset vector's high byte must point into $E000-$FFFF (bank 0 at MPR7). */
    if (m->rom[0x1FFF] < 0xE0 && reverse(m->rom[0x1FFF]) >= 0xE0)
        for (size_t i = 0; i < size; i++) m->rom[i] = reverse(m->rom[i]);
    m->sf2 = size > 0x100000 ? 1 : 0;
    m->crc = zip_crc32(m->rom, size);
    const char *ext = name ? strrchr(name, '.') : NULL;
    m->sgx.enabled = (ext && (ext[1] == 's' || ext[1] == 'S') &&
        (ext[2] == 'g' || ext[2] == 'G') && (ext[3] == 'x' || ext[3] == 'X') && !ext[4]) ||
        m->crc == 0x8c4588e2 || m->crc == 0x4c2126b0 || m->crc == 0x3b13af61 ||
        m->crc == 0xb486a8ed || m->crc == 0x1f041166;
    m->recomp_on = pce_recomp_program && pce_recomp_program->crc == m->crc;
    m->populous = m->crc == 0x083C956A || m->crc == 0x0A9ADE99;  /* MAME's software list */
    static const uint8_t formatted[8] = {'H', 'U', 'B', 'M', 0x00, 0x88, 0x10, 0x80};  /* as the CD System Card formats it (MAME) */
    memcpy(m->bram, formatted, sizeof formatted);
    pce_map(m);
    m->cpu.step[0] = 12, m->cpu.step[1] = 3;
    pce_reset(m);
    return 0;
}

/* The disc's length and tracks and its first program sectors: enough to tell two games apart. */
static uint32_t disc_crc(Disc *d) {
    int n;
    const DiscTrack *t = disc_tracks(d, &n);
    uint8_t data[DISC_DATA_SECTOR];
    uint32_t crc = 0;
    for (int i = 0; i < n; i++) crc = crc * 31 + (uint32_t)t[i].start * 2 + (uint32_t)t[i].data;
    for (int i = 0; i < n; i++)
        for (int k = 0; t[i].data && k < 16; k++)
            if (!disc_read_data(d, t[i].start + k, data)) crc = crc * 31 + zip_crc32(data, sizeof data);
    return crc;
}

int pce_load_cd(Pce *m, const uint8_t *card, size_t size, Disc *disc) {
    if (pce_load_card(m, card, size, NULL)) return disc_close(disc), -1;
    m->cd.disc = disc;
    m->crc ^= disc_crc(disc);
    pce_map(m);
    pce_reset(m);
    return 0;
}

void pce_free(Pce *m) {
    disc_close(m->cd.disc);
    m->cd.disc = NULL;
    free(m->rom);
    m->rom = NULL;
}

void pce_reset(Pce *m) {
    pce_video_reset(&m->video);
    if (m->sgx.enabled) {
        pce_video_reset(&m->sgx.video);
        memset(m->sgx.vpc, 0, sizeof m->sgx.vpc);
        m->sgx.vpc[0] = m->sgx.vpc[1] = 0x11;
        m->sgx.latched = 0;
    }
    pce_psg_reset(&m->psg);
    if (m->cd.disc) pce_cd_reset(&m->cd);
    m->timer_on = m->timer_irq = 0;
    m->irq_mask = 0;
    m->bram_locked = 1;
    m->tap = 6;
    m->six_scan = 0;
    m->line = 0;
    m->point = 0;
    m->line_end = m->clock + PCE_LINE_CLOCKS;
    m->cpu.irq = m->cpu.pending = 0;
    schedule(m);
    huc6280_reset(&m->cpu);
}

static int io_page(uint32_t a) { return a >> 13 == 0xFF; }

uint8_t huc6280_read(Huc6280 *c, uint32_t a) {
    Pce *m = c->bus;
    unsigned bank = a >> 13, off = a & 0x1FFF;
    uint8_t v = 0xFF;
    sync(m);
    if (bank == 0xF7) {
        if (off < 0x800 && !m->bram_locked) v = m->bram[off];
    } else if (io_page(a)) {
        if (off < 0x800 && c->fast) tick(m, 3);  /* VDC and VCE: one wait cycle at high speed */
        if (off < 0x400) {
            unsigned port = off & 31;
            if (m->sgx.enabled && (port & 8)) v = port < 15 ? m->sgx.vpc[port - 8] : 0xFF;
            else v = pce_vdc_read(m->sgx.enabled && (port & 16) ? &m->sgx.video : &m->video, port);
        }
        else if (off < 0x800) v = pce_vce_read(&m->video, off);
        else if (off < 0xC00) v = m->io_buffer;  /* the PSG (P3) */
        else if (off < 0x1000) {
            /* In the last 5 cycles before 0 expires the counter has rolled
             * under to $7F, before the reload lands (Mesen2; Battle Royale
             * waits for it with a reload of 0). */
            unsigned count = m->timer_on && !m->timer_count && m->timer_clock >= TIMER_CLOCKS - 5 * 3 ? 0x7F : m->timer_count;
            v = m->io_buffer = (uint8_t)((m->io_buffer & 0x80) | count);
        }
        else if (off < 0x1400) {
            unsigned nibble = 0;
            if (!m->pad_clr && m->tap != 5) {
                unsigned pad = m->pads[m->tap == 6 ? 0 : m->tap];
                if (m->six && m->six_scan) nibble = m->pad_sel ? 15 : pad >> 8;
                else nibble = m->pad_sel ? pad >> 4 : pad;
            }
            /* bit 7: 1 with no CD-ROM unit, as in Mednafen (the 240p Test Suite reads it; 0 made it report a Duo) */
            v = m->io_buffer = (uint8_t)((m->cd.disc ? 0 : 0x80) | (m->japan ? 0x40 : 0) | 0x30 | (~nibble & 15));
        } else if (off < 0x1800) {
            if ((off & 3) == 2) v = m->io_buffer = (uint8_t)((m->io_buffer & 0xF8) | m->irq_mask);
            else if ((off & 3) == 3)
                v = m->io_buffer = (uint8_t)((m->io_buffer & 0xF8) | (video_irq(m) ? HUC_IRQ1 : 0) | (m->timer_irq ? HUC_TIMER : 0));
            else v = m->io_buffer;
        } else if (m->cd.disc && off >= 0x18C0 && off < 0x18D0) {  /* a Super System Card's name and its 192 KB */
            static const uint8_t name[4] = {0x00, 0xAA, 0x55, 0x03};
            v = off < 0x18C4 ? name[off & 3] : 0xFF;
        } else if (off < 0x1C00) {  /* the CD-ROM interface; without one, only the backup RAM's lock */
            v = m->cd.disc ? pce_cd_read(&m->cd, off & 15) : 0;
            if ((off & 15) == 3) m->bram_locked = 1;
            else if ((off & 15) == 7) v = m->bram_locked ? m->bram_status & 0x7F : m->bram_status | 0x80;
        }
    }
    tick(m, cycle(m));
    schedule(m);
    return v;
}

void huc6280_st(Huc6280 *c, uint32_t a, uint8_t v) {
    Pce *m = c->bus;
    huc6280_write(c, a | (m->sgx.enabled && m->sgx.vpc[6] ? 16u : 0u), v);
}

void huc6280_write(Huc6280 *c, uint32_t a, uint8_t v) {
    Pce *m = c->bus;
    unsigned bank = a >> 13, off = a & 0x1FFF;
    sync(m);
    if (bank < 0x80) {
        if (m->sf2 && off >= 0x1FF0 && off <= 0x1FF3) {
            m->sf2 = (int)(off & 3) + 1;
            map_rom(m);
        }
    } else if (bank == 0xF7) {
        if (off < 0x800 && !m->bram_locked) m->bram[off] = v;
    } else if (io_page(a)) {
        if (off < 0x800 && c->fast) tick(m, 3);
        if (off >= 0x1800 && off < 0x1C00 && (off & 15) == 7) {
            if (v & 0x80) m->bram_locked = 0;
            m->bram_status = v;
        }
        if (m->cd.disc && off >= 0x1800 && off < 0x1C00 && (off & 0xF0) != 0xC0) pce_cd_write(&m->cd, off & 15, v);
        if (off < 0x400) {
            unsigned port = off & 31;
            if (m->sgx.enabled && (port & 8)) {
                if (port < 15) m->sgx.vpc[port - 8] = v & (port == 11 || port == 13 ? 3 : port == 14 ? 1 : 255);
            } else pce_vdc_write(m->sgx.enabled && (port & 16) ? &m->sgx.video : &m->video, port, v);
        }
        else if (off < 0x800) {
            pce_vce_write(&m->video, off, v);
            if (m->sgx.enabled) m->sgx.video.vce_ctrl = m->video.vce_ctrl;
        }
        else {
            if (off < 0xC00) pce_psg_write(&m->psg, off, v);
            m->io_buffer = v;
            if (off >= 0xC00 && off < 0x1000) {
                if (!(off & 1)) {
                    m->timer_reload = v & 0x7F;
                } else if ((v & 1) != m->timer_on) {
                    m->timer_on = v & 1;
                    if (m->timer_on) m->timer_count = m->timer_reload, m->timer_clock = 0;
                }
            } else if (off >= 0x1000 && off < 0x1400) {
                unsigned sel = v & 1, clr = v >> 1 & 1;
                if (sel && clr && !m->pad_clr) m->tap = 0, m->six_scan ^= 1;
                else if (sel && !clr && !m->pad_sel && m->tap < 5) m->tap++;
                m->pad_sel = (uint8_t)sel, m->pad_clr = (uint8_t)clr;
            } else if (off >= 0x1400 && off < 0x1800) {
                if ((off & 3) == 2) {
                    /* The CPU samples IRQs before the mask write takes effect. */
                    tick(m, cycle(m));
                    m->irq_mask = v & 7;
                    m->budget = m->cpu.wait = 1;  /* the next cycle runs the machine: the mask counts from then */
                    return;
                }
                if ((off & 3) == 3) m->timer_irq = 0;
            }
        }
    }
    tick(m, cycle(m));
    schedule(m);
}

/* One recompiled block, instruction or interrupt entry. */
static void step(Pce *m) {
    if (huc6280_interrupt(&m->cpu)) return;
    uint64_t before = m->cpu.cycles;
    uint16_t pc = m->cpu.pc;
    unsigned page = pce_page_at(m, pc);
    PceRecompFn f = m->recomp_on && page != ~0u ? pce_recomp_program->lookup(pc, page) : NULL;
    if (f) {
        f(&m->cpu);
        m->cycles_native += m->cpu.cycles - before;
    } else {
        if (m->misses && page != ~0u) m->misses[pce_code_index(page, pc)] = 1;
        huc6280_step(&m->cpu);
        m->cycles_interp += m->cpu.cycles - before;
    }
}

void pce_frame(Pce *m, uint16_t pad) {
    m->pads[0] = pad;
    m->frame_done = 0;
    while (!m->frame_done) step(m);
    if (m->budget != m->cpu.wait) huc6280_clock(&m->cpu);  /* up to date between frames */
}

int pce_misses_save(Pce *m, const char *path) {
    size_t n = pce_code_index((unsigned)(m->rom_size / 0x2000), 0);
    FILE *f = fopen(path, "r");
    char line[128];
    unsigned pc, page;
    int fresh = 0;
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x page %u", &pc, &page) == 2 && pc < 0x10000 && page < m->rom_size / 0x2000)
            m->misses[pce_code_index(page, (uint16_t)pc)] = 2;
    if (f) fclose(f);
    for (size_t i = 0; i < n; i++) fresh |= m->misses[i] == 1;
    if (!fresh) return 0;
    if (!(f = fopen(path, "w"))) return -1;
    for (size_t i = 0; i < n; i++)
        if (m->misses[i]) fprintf(f, "MISS $%04X page %u\n", (unsigned)(i & 0xFFFF), (unsigned)(i >> 16));
    return fclose(f) ? -1 : 0;
}

unsigned pce_take_audio(Pce *m, int16_t *out, unsigned max) {
    unsigned n = m->audio_count < max ? m->audio_count : max;
    memcpy(out, m->audio, n * 4u);
    memmove(m->audio, m->audio + n * 2, (m->audio_count - n) * 4u);
    m->audio_count -= n;
    return n;
}
