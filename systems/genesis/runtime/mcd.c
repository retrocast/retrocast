/* The Mega CD (mcd.h), adapted from ares:
 *
 * Copyright (c) 2004-2025 ares team, Near et al
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE. */
#include "mcd.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TICK = 384, DRIVE_TICKS = 434, DMA_CLOCKS = 6 };  /* clocks: a PCM sample, and the drive's 75 periods a second in them */
enum { STOPPED, PLAYING, SEEKING, PAUSED = 4, CHECKSUM_ERROR = 6, COMMAND_ERROR, READING_TOC = 9, TRACKING, NO_DISC, LEAD_OUT };
enum { IRQ_GPU = 1, IRQ_CONSOLE, IRQ_TIMER, IRQ_DRIVE, IRQ_CDC, IRQ_SUBCODE };
enum { CDC_DECODER = 0x20, CDC_TRANSFER = 0x40, CDC_COMMAND = 0x80 };  /* cdc.irq, cdc.irq_mask */
enum { TO_CONSOLE = 2, TO_SUB, TO_PCM, TO_PRAM, TO_WRAM = 7 };         /* cdc.destination */
enum { CDC_WRITE = 0x04, CDC_DECODE = 0x80 };                          /* cdc.ctrl0 */

/* ---- interrupts: level 1-6, the highest first; one that is off when it happens is lost ---- */
static void irq_level(Mcd *m) {
    int level = 6;
    while (level && !(m->irq >> level & 1)) level--;
    m->cpu.ipl = (uint8_t)level;
}
static void irq_raise(Mcd *m, int level) {
    m->irq |= (uint8_t)(m->irq_mask & 1 << level);
    irq_level(m);
}
static void irq_lower(Mcd *m, int level) {
    m->irq &= (uint8_t)~(1 << level);
    irq_level(m);
}

/* ---- the PCM chip ---- */
static void pcm_sample(Mcd *m) {
    int left = 0, right = 0;
    for (int i = 0; m->pcm.enable && i < 8; i++) {
        McdVoice *v = &m->pcm.v[i];
        if (!v->enable) continue;
        int data = m->pcm.ram[v->address >> 11 & 0xFFFF];
        if (data == 0xFF) {  /* the end: back to the loop */
            v->address = (uint32_t)v->loop << 11;
            if ((data = m->pcm.ram[v->loop]) == 0xFF) continue;
        } else {
            v->address = (v->address + v->step) & 0x7FFFFFF;
        }
        data = data & 0x80 ? data & 0x7F : -data;
        left += data * v->envelope * (v->pan & 15) >> 5;
        right += data * v->envelope * (v->pan >> 4) >> 5;
    }
    int out[2] = {left, right};
    for (int i = 0; i < 2; i++) {
        int s = out[i] > 32767 ? 32767 : out[i] < -32768 ? -32768 : out[i];
        m->pcm.out[i] = (int16_t)(s & ~63);  /* a 10-bit DAC */
    }
}
static uint8_t pcm_read(const Mcd *m, uint32_t a) {
    if (a >= 0x1000) return m->pcm.ram[m->pcm.bank << 12 | (a & 0xFFF)];
    if (a >= 0x10 && a < 0x20) return (uint8_t)(m->pcm.v[a >> 1 & 7].address >> (a & 1 ? 19 : 11));
    return 0xFF;
}
static void pcm_write(Mcd *m, uint32_t a, uint8_t d) {
    if (a >= 0x1000) { m->pcm.ram[m->pcm.bank << 12 | (a & 0xFFF)] = d; return; }
    McdVoice *v = &m->pcm.v[m->pcm.voice];
    switch (a) {
    case 0: v->envelope = d; break;
    case 1: v->pan = d; break;
    case 2: v->step = (uint16_t)((v->step & 0xFF00) | d); break;
    case 3: v->step = (uint16_t)((v->step & 0xFF) | d << 8); break;
    case 4: v->loop = (uint16_t)((v->loop & 0xFF00) | d); break;
    case 5: v->loop = (uint16_t)((v->loop & 0xFF) | d << 8); break;
    case 6:
        v->start = d;
        if (!v->enable) v->address = (uint32_t)d << 19;
        break;
    case 7:
        if (d & 0x40) m->pcm.voice = d & 7;
        else m->pcm.bank = d & 15;
        m->pcm.enable = d >> 7;
        break;
    case 8:
        for (int i = 0; i < 8; i++) {
            McdVoice *w = &m->pcm.v[i];
            w->enable = !(d >> i & 1);
            if (!w->enable) w->address = (uint32_t)w->start << 19;
        }
        break;
    default: break;
    }
}

/* ---- word RAM ---- */
static void merge(uint16_t *to, uint16_t v, unsigned strobe) {
    uint16_t mask = (uint16_t)((strobe & 2 ? 0xFF00 : 0) | (strobe & 1 ? 0xFF : 0));
    *to = (uint16_t)((*to & ~mask) | (v & mask));
}
/* A pixel under the three ways to write one: 0 always, 1 only over a transparent one, 2 only an opaque one. */
static unsigned pixel(unsigned priority, unsigned old, unsigned new) {
    return priority == 0 ? new : priority == 1 ? (old ? old : new) : priority == 2 ? (new ? new : old) : old;
}

/* ---- rotation and scaling: a line of the image buffer at a time ---- */
static void gpu_line(Mcd *m) {
    const uint16_t *w = m->wram;
    unsigned stamp_shift = 4 + m->gpu.big_stamp, map_shift = (4u << m->gpu.big_map) - m->gpu.big_stamp;
    unsigned index_mask = m->gpu.big_stamp ? 0x7FC : 0x7FF, in_stamp = m->gpu.big_stamp ? 31 : 15;
    uint32_t map_mask = m->gpu.big_map ? 0x7FFFFF : 0x07FFFF, row = (m->gpu.vcells + 1u) << 6, to = m->gpu.image;
    uint32_t v = m->gpu.vector;
    uint32_t x = (uint32_t)w[v & 0x1FFFF] << 8, y = (uint32_t)w[(v + 1) & 0x1FFFF] << 8;  /* 13.3 to 13.11 */
    uint32_t dx = (uint32_t)(int16_t)w[(v + 2) & 0x1FFFF], dy = (uint32_t)(int16_t)w[(v + 3) & 0x1FFFF];
    m->gpu.vector = (v + 4) & 0x1FFFF;
    for (unsigned n = m->gpu.hdots; n; n--) {
        if (m->gpu.repeat) x &= map_mask, y &= map_mask;
        unsigned out = 0;
        if (!((x | y) & ~map_mask)) {
            uint32_t px = x >> 11, py = y >> 11;
            uint16_t stamp = w[(m->gpu.map + ((py >> stamp_shift) << map_shift) + (px >> stamp_shift)) & 0x1FFFF];
            if (stamp & index_mask) {
                if (stamp & 0x8000) px = ~px;
                if (stamp & 0x4000) px = ~px, py = ~py;
                if (stamp & 0x2000) { uint32_t t = px; px = ~py, py = t; }
                px &= in_stamp, py &= in_stamp;
                uint32_t at = ((uint32_t)(stamp & index_mask) << 8 | (px & ~7u) << stamp_shift | py << 3 | (px & 7)) & 0x7FFFF;
                out = w[at >> 2] >> (12 - (at & 3) * 4) & 15;
            }
        }
        uint16_t *cell = &m->wram[to >> 2 & 0x1FFFF];
        unsigned shift = 12 - (to & 3) * 4;
        *cell = (uint16_t)((*cell & ~(15u << shift)) | pixel(m->priority, *cell >> shift & 15, out) << shift);
        to = (to + 1) & 0x7FFFF;
        if (!(to & 7)) to = (to + row - 8) & 0x7FFFF;
        x = (x + dx) & 0xFFFFFF, y = (y + dy) & 0xFFFFFF;
    }
    m->gpu.image = (m->gpu.image + 8) & 0x7FFFF;
    m->gpu_at += 5u * m->gpu.hdots;
    if (!--m->gpu.vdots) {
        m->gpu.active = 0;
        irq_raise(m, IRQ_GPU);
    }
}
static void gpu_start(Mcd *m) {
    if (m->mode_1m) return;
    static const uint32_t ALIGN[2][2] = {{0x1FF00, 0x1FFC0}, {0x10000, 0x1C000}};  /* words, by map and stamp size */
    m->gpu.active = 1;
    m->gpu_at = m->cpu.cycles + 5u * m->gpu.hdots;
    m->gpu.image = ((m->gpu.image_base << 1) + m->gpu.offset) & 0x7FFFF;
    m->gpu.vector = m->gpu.vector_base >> 1;
    m->gpu.map = m->gpu.map_base >> 1 & ALIGN[m->gpu.big_map][m->gpu.big_stamp];
}

/* ---- the CD controller ---- */
static void cdc_poll(Mcd *m) {
    if (m->cdc.irq & m->cdc.irq_mask) irq_raise(m, IRQ_CDC);
    else irq_lower(m, IRQ_CDC);
}
static void cdc_stop(Mcd *m) { m->cdc.active = m->cdc.busy = m->cdc.ready = 0; }
static void cdc_count(Mcd *m) {  /* a word is gone: the counter is in bytes, minus one */
    int done = m->cdc.length < 2;
    m->cdc.length = (m->cdc.length - 2) & 0xFFF;
    if (!done) return;
    cdc_stop(m);
    m->cdc.completed = 1;
    m->cdc.irq |= CDC_TRANSFER;
    cdc_poll(m);
}
static uint16_t cdc_word(Mcd *m) {
    const uint8_t *p = m->cdc.ram + (m->cdc.source & 0x3FFE);
    m->cdc.source += 2;
    return (uint16_t)(p[0] << 8 | p[1]);
}
static uint16_t cdc_host(Mcd *m, int side) {  /* one of the 68000s takes a word */
    if (!m->cdc.ready || m->cdc.destination != side) return 0xFFFF;
    uint16_t v = cdc_word(m);
    cdc_count(m);
    return v;
}
static void cdc_dma(Mcd *m) {
    m->dma_at += DMA_CLOCKS;
    uint32_t a = m->cdc.address;
    if (m->cdc.destination == TO_WRAM && !m->mode_1m && !m->to_sub) return;  /* waits for word RAM */
    if (m->cdc.destination != TO_PCM && m->cdc.destination != TO_PRAM && m->cdc.destination != TO_WRAM) return;
    uint16_t v = cdc_word(m);
    if (m->cdc.destination == TO_PCM) {
        pcm_write(m, 0x1000 | (a >> 1 & 0xFFE), (uint8_t)(v >> 8));
        pcm_write(m, 0x1001 | (a >> 1 & 0xFFE), (uint8_t)v);
        a += 2;
    } else if (m->cdc.destination == TO_PRAM) {
        if ((a & 0x7FFFF) >= (uint32_t)m->protect << 9) m->pram[a >> 1 & 0x3FFFF] = v;
    } else if (m->mode_1m) {
        m->wram[(a & 0x1FFFE) | !m->select] = v;
    } else {
        m->wram[a >> 1 & 0x1FFFF] = v;
    }
    m->cdc.address = (a + 2) & 0x7FFFF;
    cdc_count(m);
}
static uint8_t bcd(int v) { return (uint8_t)(v / 10 << 4 | v % 10); }
/* A sector goes by under the laser: into the ring buffer, its sync bytes last.
 * shortcut: the error correction bytes are zero, as the images give the data alone; no game known reads them */
static void cdc_sector(Mcd *m, int32_t lba) {
    if (!(m->cdc.ctrl0 & CDC_DECODE)) return;
    int32_t at = lba + 2 * DISC_RATE;
    if (at < 0) at = 0;
    m->cdc.header[0] = bcd(at / (60 * DISC_RATE) % 100), m->cdc.header[1] = bcd(at / DISC_RATE % 60);
    m->cdc.header[2] = bcd(at % DISC_RATE), m->cdc.header[3] = 1;
    m->cdc.valid = 1;
    m->cdc.irq |= CDC_DECODER;
    cdc_poll(m);
    if (!(m->cdc.ctrl0 & CDC_WRITE)) return;
    m->cdc.pointer += 2352, m->cdc.target += 2352;
    uint8_t raw[2352] = {0};
    memcpy(raw, m->cdc.header, 4);
    disc_read_data(m->disc, lba, raw + 4);
    memset(raw + 2341, 0xFF, 10);
    for (unsigned i = 0; i < sizeof raw; i++) m->cdc.ram[((m->cdc.pointer & 0x3FFE) + i) & 0x3FFF] = raw[i];
}
static uint8_t cdc_read(Mcd *m) {
    uint8_t v = 0;
    int r = m->cdc.reg;
    switch (r) {
    case 0x0: return 0xFF;  /* no commands from the host: nothing sends any */
    case 0x1:
        v = (uint8_t)((m->cdc.sout_active ? 0 : 1) | (m->cdc.active ? 0 : 2) | (m->cdc.sout_busy ? 0 : 4) | (m->cdc.busy ? 0 : 8) | 0x10 |
                      (~m->cdc.irq & 0xE0));
        break;
    case 0x2: v = (uint8_t)m->cdc.length; break;
    case 0x3: v = (uint8_t)(m->cdc.length >> 8); break;
    case 0x4: case 0x5: case 0x6: case 0x7: v = m->cdc.ctrl1 & 1 ? 0 : m->cdc.header[r - 4]; break;  /* or the subheader */
    case 0x8: v = (uint8_t)m->cdc.pointer; break;
    case 0x9: v = (uint8_t)(m->cdc.pointer >> 8); break;
    case 0xA: v = (uint8_t)m->cdc.target; break;
    case 0xB: v = (uint8_t)(m->cdc.target >> 8); break;
    case 0xC: v = m->cdc.ctrl0 & CDC_DECODE; break;  /* the CRC is right */
    case 0xE: v = (uint8_t)((m->cdc.ctrl1 & 8) | (m->cdc.ctrl0 & 0x10 ? m->cdc.ctrl1 & 4 : 0)); break;
    case 0xF:
        v = (uint8_t)(!m->cdc.valid << 7);
        m->cdc.valid = 0;
        m->cdc.irq &= (uint8_t)~CDC_DECODER;
        cdc_poll(m);
        break;
    default: break;
    }
    m->cdc.reg = (r + 1) & 15;
    return v;
}
static void set_byte(uint16_t *to, int high, uint8_t v) {
    *to = high ? (uint16_t)((*to & 0xFF) | v << 8) : (uint16_t)((*to & 0xFF00) | v);
}
static void cdc_write(Mcd *m, uint8_t v) {
    int r = m->cdc.reg;
    switch (r) {
    case 0x0:
        if (!m->cdc.sout_wait || !m->cdc.busy) m->cdc.sout_active = m->cdc.sout_busy = 1;  /* a status for a host that never reads it */
        return;
    case 0x1:
        m->cdc.enable = v >> 1 & 1;
        m->cdc.sout_wait = !(v & 4);
        m->cdc.irq_mask = v & 0xE0;
        cdc_poll(m);
        if (!m->cdc.enable) cdc_stop(m);
        break;
    case 0x2: set_byte(&m->cdc.length, 0, v); break;
    case 0x3: set_byte(&m->cdc.length, 1, v & 15); break;
    case 0x4: case 0x5: set_byte(&m->cdc.source, r & 1, v); break;
    case 0x6:
        if (!m->cdc.enable) break;
        m->cdc.active = m->cdc.busy = 1;
        m->cdc.ready = m->cdc.destination == TO_CONSOLE || m->cdc.destination == TO_SUB;
        m->cdc.completed = 0;
        m->dma_at = m->cpu.cycles + DMA_CLOCKS;
        m->cdc.irq &= (uint8_t)~CDC_TRANSFER;
        cdc_poll(m);
        break;
    case 0x7:
        m->cdc.irq &= (uint8_t)~CDC_TRANSFER;
        cdc_poll(m);
        break;
    case 0x8: case 0x9: set_byte(&m->cdc.target, r & 1, v); break;
    case 0xA: m->cdc.ctrl0 = v; break;
    case 0xB: m->cdc.ctrl1 = v; break;
    case 0xC: case 0xD: set_byte(&m->cdc.pointer, r & 1, v); break;
    case 0xF:
        cdc_stop(m);
        m->cdc.sout_active = m->cdc.sout_busy = m->cdc.enable = 0;
        m->cdc.sout_wait = 1;
        m->cdc.irq = m->cdc.irq_mask = m->cdc.ctrl0 = m->cdc.ctrl1 = 0;
        memset(m->cdc.header, 0, sizeof m->cdc.header);
        cdc_poll(m);
        break;
    default: break;
    }
    m->cdc.reg = (r + 1) & 15;
}

/* ---- the drive: a small processor that takes a command and gives a reply 75 times a second ---- */
static const DiscTrack *track_of(const Mcd *m, int number) {
    int n;
    const DiscTrack *t = disc_tracks(m->disc, &n);
    for (int i = 0; i < n; i++)
        if (t[i].number == number) return &t[i];
    return NULL;
}
/* The track at a sector; the lead-in's last sectors, where a seek to the first one lands, count as the first track's. */
static const DiscTrack *track_at(const Mcd *m, int32_t sector) {
    int n;
    return sector < 0 ? disc_tracks(m->disc, &n) : disc_track_at(m->disc, sector);
}
static int track_is_data(const Mcd *m) {
    const DiscTrack *t = m->disc ? track_of(m, m->cdd.track) : NULL;
    return t && t->data;
}
static void drive_track(Mcd *m) {
    const DiscTrack *t = track_at(m, m->cdd.sector);
    if (t) m->cdd.track = (uint8_t)t->number;
}
static void drive_advance(Mcd *m) {
    m->cdd.at = 0, m->cdd.loaded = 0;
    if (track_at(m, m->cdd.sector + 1)) {
        m->cdd.sector++;
        drive_track(m);
    } else {
        m->cdd.state = LEAD_OUT;
        m->cdd.track = 0xAA;
    }
}
static void drive_period(Mcd *m) {
    if (!m->cdd.clock_on) return;
    if (m->cdd.reply_due) {
        m->cdd.reply_due = 0;
        irq_raise(m, IRQ_DRIVE);
    }
    switch (m->cdd.state) {
    case STOPPED:
        m->cdd.state = m->disc ? READING_TOC : NO_DISC;
        m->cdd.sector = 0, m->cdd.at = 0, m->cdd.track = 0, m->cdd.loaded = 0;
        break;
    case READING_TOC:
        m->cdd.state = PAUSED;
        drive_track(m);
        break;
    case PLAYING:
        m->cdd.subcode = (m->cdd.subcode + 49) & 63;
        irq_raise(m, IRQ_SUBCODE);  /* shortcut: the subcode reads as zeroes; CD+G discs would need it */
        if (!track_is_data(m)) break;
        cdc_sector(m, m->cdd.sector);
        drive_advance(m);
        break;
    case TRACKING: case SEEKING:
        if (m->cdd.latency && --m->cdd.latency) break;
        m->cdd.state = m->cdd.after_seek;
        drive_track(m);
        break;
    default: break;
    }
}
static void drive_sample(Mcd *m) {
    int s[2] = {0, 0};
    if (m->cdd.state == PLAYING && m->disc && !track_is_data(m)) {
        if (!m->cdd.loaded) disc_read_audio(m->disc, m->cdd.sector, m->cdd.audio), m->cdd.loaded = 1;
        const uint8_t *p = m->cdd.audio + m->cdd.at;
        for (int i = 0; i < 2; i++) s[i] = (int16_t)(p[2 * i] | p[2 * i + 1] << 8) * m->cdd.attenuated / 0x4000;
        if ((m->cdd.at += 4) >= DISC_AUDIO_SECTOR) drive_advance(m);
    }
    memmove(m->cdd.sample, m->cdd.sample + 1, 3 * sizeof m->cdd.sample[0]);
    for (int i = 0; i < 2; i++) m->cdd.sample[3][i] = (int16_t)(s[i] > 32767 ? 32767 : s[i] < -32768 ? -32768 : s[i]);
    if (m->cdd.attenuated < m->cdd.attenuator) m->cdd.attenuated++;
    else if (m->cdd.attenuated > m->cdd.attenuator) m->cdd.attenuated--;
}
/* Where a sector is from the disc's middle, 0.7 to 1.7: a seek takes a time by the distance. */
static double radius(int32_t sector) {
    const double all = 7500.0 + 330000.0 + 6750.0, in = 0.024 * 0.024, out = 0.058 * 0.058;
    return sqrt((sector + 7650) / all * (out - in) + in) / (0.058 - 0.024);
}
static void reply(Mcd *m, int kind, int a, int b, int c, int last) {
    uint8_t *s = m->cdd.status;
    s[1] = (uint8_t)kind;
    s[2] = (uint8_t)(a / 10), s[3] = (uint8_t)(a % 10);
    s[4] = (uint8_t)(b / 10), s[5] = (uint8_t)(b % 10);
    s[6] = (uint8_t)(c / 10), s[7] = (uint8_t)(c % 10);
    s[8] = (uint8_t)last;
}
static void reply_time(Mcd *m, int kind, int32_t frames, int last) {
    if (frames < 0) frames = 0;
    reply(m, kind, frames / (60 * DISC_RATE) % 100, frames / DISC_RATE % 60, frames % DISC_RATE, last);
}
static void drive_seek(Mcd *m, int state) {
    const uint8_t *c = m->cdd.command;
    int32_t to = ((c[2] * 10 + c[3]) * 60 + c[4] * 10 + c[5]) * DISC_RATE + c[6] * 10 + c[7] - 2 * DISC_RATE - 3;
    m->cdd.count = 0;
    m->cdd.state = SEEKING, m->cdd.after_seek = (uint8_t)state;
    m->cdd.latency = (uint16_t)(11 + 112.5 * fabs(radius(m->cdd.sector) - radius(to)));
    m->cdd.sector = to, m->cdd.at = 0, m->cdd.loaded = 0;
    reply(m, 15, 0, 0, 0, 0);
}
static uint8_t checksum(const uint8_t *p) {
    unsigned sum = 0;
    for (int i = 0; i < 9; i++) sum += p[i];
    return ~sum & 15;
}
static void drive_report(Mcd *m) {
    const uint8_t *c = m->cdd.command;
    const DiscTrack *t = m->disc ? track_of(m, m->cdd.track) : NULL;
    int n = 0, data = track_is_data(m) ? 4 : 0;
    const DiscTrack *all = m->disc ? disc_tracks(m->disc, &n) : NULL;
    switch (c[3]) {
    case 0: reply_time(m, 0, m->cdd.sector + 2 * DISC_RATE, data); break;
    case 1: reply_time(m, 1, t ? abs(m->cdd.sector - t->start) : 0, data); break;
    case 2:
        reply(m, 2, m->cdd.track, 0, 0, 0);
        if (m->cdd.track == 0xAA) m->cdd.status[2] = m->cdd.status[3] = 10;
        break;
    case 3: reply_time(m, 3, m->disc ? disc_end(m->disc) + 2 * DISC_RATE : 0, 0); break;
    case 4: reply(m, 4, n ? all[0].number : 0, n ? all[n - 1].number : 0, 0, 0); break;
    case 5: {
        const DiscTrack *of = m->disc && c[4] < 10 && c[5] < 10 ? track_of(m, c[4] * 10 + c[5]) : NULL;
        reply_time(m, 5, of ? of->start + 2 * DISC_RATE : 0, c[5]);
        if (of && of->data) m->cdd.status[6] |= 8;
        break;
    }
    case 6: reply(m, 6, 0, 0, 0, 0); break;
    default: break;
    }
}
static void drive_command(Mcd *m) {
    const uint8_t *c = m->cdd.command;
    uint8_t *state = m->cdd.state == SEEKING ? &m->cdd.after_seek : &m->cdd.state;
    if (checksum(c) != c[9]) {
        m->cdd.state = CHECKSUM_ERROR;
    } else if (c[0] && c[0] != 2 && !m->disc) {
        m->cdd.state = NO_DISC;
    } else switch (c[0]) {
        case 0:
            if (!m->cdd.latency && m->cdd.status[1] == 15) reply(m, 2, m->cdd.track, 0, 0, 0);
            break;
        case 1:
            m->cdd.state = STOPPED;
            reply(m, 0, 0, 0, 0, 0);
            break;
        case 2: drive_report(m); break;
        case 3: drive_seek(m, PLAYING); break;
        case 4: drive_seek(m, PAUSED); break;
        case 6: *state = PAUSED; break;
        case 7: *state = PLAYING; break;
        case 10:  /* some BIOSes move the laser by tracks before they seek: the seek alone does it */
            m->cdd.count = 0;
            m->cdd.state = TRACKING, m->cdd.after_seek = PAUSED, m->cdd.latency = 0;
            reply(m, 15, 0, 0, 0, 0);
            break;
        default: m->cdd.state = COMMAND_ERROR;
    }
    m->cdd.status[0] = m->cdd.state;
    m->cdd.status[9] = checksum(m->cdd.status);
    m->cdd.reply_due = 1;
}
static void drive_reset(Mcd *m) {
    memset(&m->cdd, 0, sizeof m->cdd);
    m->cdd.attenuator = m->cdd.attenuated = 0x4000;
    m->cdd.state = m->disc ? READING_TOC : NO_DISC;
    m->cdd.status[9] = checksum(m->cdd.status);
    irq_lower(m, IRQ_DRIVE);
}

/* ---- the timeline ---- */
/* The sound at one of the console's samples: CD audio through a cubic curve (it is two samples late), the PCM chip's as it stands. */
static void sound_sample(Mcd *m) {
    uint16_t next = (m->sound_w + 1) & (MCD_SOUND_MAX - 1);
    if (next == m->sound_r) return;
    float t = 1.0f - (float)(m->cd_at - m->sound_at) * (44100.0f / MCD_CLOCK);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (int i = 0; i < 2; i++) {
        float a = m->cdd.sample[0][i], b = m->cdd.sample[1][i], c = m->cdd.sample[2][i], d = m->cdd.sample[3][i];
        float cd = b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
        /* the balance of Genesis Plus GX, with sound.c's 0.6 for the Genesis' own */
        m->sound[m->sound_w][i] = cd * (0.74f / 32768) + (float)m->pcm.out[i] * (0.75f / 32768);
    }
    m->sound_w = next;
}
static void schedule(Mcd *m) {
    uint64_t t = m->tick_at;
    if (m->cd_at < t) t = m->cd_at;
    if (m->sound_at < t) t = m->sound_at;
    if (m->cdc.active && m->dma_at < t) t = m->dma_at;
    if (m->gpu.active && m->gpu_at < t) t = m->gpu_at;
    m->next = t;
}
static void devices(Mcd *m) {
    while (m->next <= m->cpu.cycles) {
        uint64_t now = m->next;
        if (m->cdc.active && m->dma_at <= now) cdc_dma(m);
        if (m->gpu.active && m->gpu_at <= now) gpu_line(m);
        if (m->tick_at <= now) {
            m->tick_at += TICK;
            m->stopwatch = (m->stopwatch + 1) & 0xFFF;
            if (++m->cdd.count >= DRIVE_TICKS) m->cdd.count = 0, drive_period(m);
            if (m->timer && !m->timer_count--) m->timer_count = m->timer, irq_raise(m, IRQ_TIMER);
            pcm_sample(m);
        }
        if (m->sound_at <= now) {
            sound_sample(m);
            uint64_t step = 1008ull * MCD_CLOCK + m->sound_rest;  /* 1,008 clocks of the console: sound.h's SND_SAMPLE_CLOCKS */
            m->sound_at += step / m->master_hz, m->sound_rest = (uint32_t)(step % m->master_hz);
        }
        if (m->cd_at <= now) {
            drive_sample(m);
            uint32_t step = MCD_CLOCK + m->cd_rest;
            m->cd_at += step / 44100, m->cd_rest = step % 44100;
        }
        schedule(m);
    }
}
void mcd_run(Mcd *m, uint64_t master) {
    if (master <= m->master) return;
    uint64_t sum = (master - m->master) * MCD_CLOCK + m->rest;
    m->master = master;
    m->target += sum / m->master_hz, m->rest = (uint32_t)(sum % m->master_hz);
    M68k *c = &m->cpu;
    while (c->cycles < m->target) {
        if (m->halt || m->retry || m->held || c->halted || (c->stopped && !c->ipl)) {  /* nothing until a device's next turn */
            uint64_t to = m->next < m->target ? m->next : m->target;
            if (to > c->cycles) c->cycles = to;
        } else if (m->reset) {
            m->reset = 0;
            m68k_reset(c);
        } else if (m->mode_1m || m->to_sub) {
            m68k_step(c);
        } else {
            M68k before = *c;
            const uint8_t irq = m->irq;
            m68k_step(c);
            if (m->retry) before.cycles = c->cycles, *c = before, m->held = 0, m->irq |= irq, irq_level(m);
        }
        if (m->next <= c->cycles) devices(m);
    }
}

/* ---- the 68000's space ---- */
static uint16_t io_read(Mcd *m, uint32_t a, unsigned strobe) {
    devices(m);
    a &= 0x1FE;
    if (a >= 0x100) return 0;  /* the subcode buffer */
    if (a >= 0x10 && a < 0x20) return m->command[(a & 15) >> 1];
    if (a >= 0x20 && a < 0x30) return m->status[(a & 15) >> 1];
    if (a >= 0x38 && a < 0x42) return (uint16_t)(m->cdd.status[a - 0x38] << 8 | m->cdd.status[a - 0x37]);
    if (a >= 0x42 && a < 0x4C) return (uint16_t)(m->cdd.command[a - 0x42] << 8 | m->cdd.command[a - 0x41]);
    if (a >= 0x50 && a < 0x58) {  /* four pixels of a one-bit font */
        unsigned v = 0, bits = m->gpu.font >> (12 - (a - 0x50) * 2);
        for (int i = 3; i >= 0; i--) v = v << 4 | (bits >> i & 1 ? m->gpu.color >> 4 : m->gpu.color & 15);
        return (uint16_t)v;
    }
    switch (a) {
    case 0x00: return (uint16_t)(m->led << 8 | 1);
    case 0x02:
        return (uint16_t)(m->protect << 8 | m->priority << 3 | m->mode_1m << 2 |
                          (m->mode_1m ? m->swap << 1 | m->select : m->to_sub << 1 | !m->to_sub));
    case 0x04: return (uint16_t)(m->cdc.completed << 15 | m->cdc.ready << 14 | m->cdc.destination << 8 | m->cdc.reg);
    case 0x06: return strobe & 1 ? cdc_read(m) : 0;
    case 0x08: return cdc_host(m, TO_SUB);
    case 0x0A: return (uint16_t)(m->cdc.address >> 3);
    case 0x0C: return m->stopwatch;
    case 0x0E: return (uint16_t)(m->cfm << 8 | m->cfs);
    case 0x30: return m->timer;
    case 0x32: return m->irq_mask;
    case 0x36: return (uint16_t)(track_is_data(m) << 8 | m->cdd.clock_on << 2);
    case 0x4C: return m->gpu.color;
    case 0x4E: return m->gpu.font;
    case 0x58: return (uint16_t)(m->gpu.active << 15 | m->gpu.big_map << 2 | m->gpu.big_stamp << 1 | m->gpu.repeat);
    case 0x5A: return (uint16_t)(m->gpu.map_base >> 2 & 0xFFE0);
    case 0x5C: return m->gpu.vcells;
    case 0x5E: return (uint16_t)(m->gpu.image_base >> 2 & 0xFFF8);
    case 0x60: return m->gpu.offset;
    case 0x62: return m->gpu.hdots;
    case 0x64: return m->gpu.vdots;
    case 0x66: return (uint16_t)(m->gpu.vector_base >> 2 & 0xFFFE);
    case 0x68: return (uint16_t)(m->cdd.subcode << 1);
    default: return 0;
    }
}
static void io_write(Mcd *m, uint32_t a, uint16_t v, unsigned strobe) {
    devices(m);
    a &= 0x1FE;
    if (a >= 0x20 && a < 0x30) { merge(&m->status[(a & 15) >> 1], v, strobe); return; }
    if (a >= 0x42 && a < 0x4C) {
        if (strobe & 2) m->cdd.command[a - 0x42] = v >> 8 & 15;
        if (strobe & 1) m->cdd.command[a - 0x41] = v & 15;
        if (a == 0x4A && (strobe & 1)) drive_command(m);
        return;
    }
    switch (a) {
    case 0x00:
        if (strobe & 2) m->led = v >> 8 & 3;
        if ((strobe & 1) && !(v & 1)) drive_reset(m);
        break;
    case 0x02:  /* a register of one byte: a byte written to either half is on both halves of the bus */
        if (m->select != (v & 1)) m->swap = 0;
        m->select = v & 1, m->mode_1m = v >> 2 & 1, m->priority = v >> 3 & 3;
        if (m->select) m->to_sub = 0;
        break;
    case 0x04:
        if (strobe & 1) m->cdc.reg = v & 15;
        if (strobe & 2) m->cdc.destination = v >> 8 & 7;
        break;
    case 0x06: if (strobe & 1) cdc_write(m, (uint8_t)v); break;
    case 0x0A: m->cdc.address = (uint32_t)v << 3; break;
    case 0x0C: m->stopwatch = 0; break;
    case 0x0E: m->cfs = (uint8_t)v; break;
    case 0x30: m->timer = m->timer_count = (uint8_t)v; break;
    case 0x32: if (strobe & 1) m->irq_mask = v & 0x7E; break;
    case 0x34: m->cdd.attenuator = v & 0x7FC0; break;  /* shortcut: no de-emphasis; hardly a disc asks for it */
    case 0x36:
        if (!(strobe & 1)) break;
        if (!m->cdd.clock_on && (v & 4)) irq_raise(m, IRQ_DRIVE);
        m->cdd.clock_on = v >> 2 & 1, m->cdd.count = 0;
        break;
    case 0x4C: m->gpu.color = (uint8_t)v; break;
    case 0x4E: merge(&m->gpu.font, v, strobe); break;
    case 0x58: if (strobe & 1) m->gpu.repeat = v & 1, m->gpu.big_stamp = v >> 1 & 1, m->gpu.big_map = v >> 2 & 1; break;
    case 0x5A: m->gpu.map_base = (uint32_t)(v & 0xFFE0) << 2; break;
    case 0x5C: m->gpu.vcells = v & 31; break;
    case 0x5E: m->gpu.image_base = (uint32_t)(v & 0xFFF8) << 2; break;
    case 0x60: m->gpu.offset = v & 63; break;
    case 0x62: m->gpu.hdots = v & 0x1FF; break;
    case 0x64: m->gpu.vdots = (uint8_t)v; break;
    case 0x66:
        m->gpu.vector_base = (uint32_t)(v & 0xFFFE) << 2;
        gpu_start(m);
        break;
    default: break;
    }
    schedule(m);
}

uint16_t m68k_read(M68k *c, uint32_t a, unsigned fc, unsigned strobe) {
    (void)fc;
    Mcd *m = c->bus;
    a &= 0xFFFFFE;
    if (a < 0x80000) return m->pram[a >> 1];
    if (a < 0xC0000) {
        if (!m->mode_1m) return m->to_sub ? m->wram[a >> 1 & 0x1FFFF] : (m->retry = 1, 0);
        unsigned two = m->wram[(a >> 1 & 0x1FFFE) | !m->select] >> (a & 2 ? 0 : 8);  /* a pixel a byte */
        return (uint16_t)((two & 0xF0) << 4 | (two & 15));
    }
    if (a < 0xE0000) return m->mode_1m ? m->wram[(a & 0x1FFFE) | !m->select] : c->irc;
    if (a >= 0xFF8000) return io_read(m, a, strobe);
    uint8_t v = 0xFF;
    if (a >= 0xFF0000) v = pcm_read(m, a >> 1 & 0x1FFF);
    else if (a >= 0xFE0000) v = m->bram[a >> 1 & 0x1FFF];
    return v;
}
void m68k_write(M68k *c, uint32_t a, uint16_t v, unsigned fc, unsigned strobe) {
    (void)fc;
    Mcd *m = c->bus;
    a &= 0xFFFFFE;
    if (a < 0x80000) {
        if (a >= (uint32_t)m->protect << 9) merge(&m->pram[a >> 1], v, strobe);
    } else if (a < 0xC0000) {
        if (m->mode_1m) {
            uint16_t *w = &m->wram[(a >> 1 & 0x1FFFE) | !m->select];
            unsigned shift = a & 2 ? 0 : 8, old = *w >> shift & 0xFF;
            unsigned hi = strobe & 2 ? pixel(m->priority, old >> 4, v >> 8 & 15) : old >> 4;
            unsigned lo = strobe & 1 ? pixel(m->priority, old & 15, v & 15) : old & 15;
            *w = (uint16_t)((*w & ~(0xFFu << shift)) | (hi << 4 | lo) << shift);
        } else if (m->to_sub) {
            merge(&m->wram[a >> 1 & 0x1FFFF], v, strobe);
        } else if (m->held < sizeof m->hold / sizeof m->hold[0]) {  /* no answer: the 68000 waits (mcd_run) */
            m->hold[m->held].addr = a, m->hold[m->held].data = v, m->hold[m->held++].strobe = (uint8_t)strobe;
        }
    } else if (a < 0xE0000) {
        if (m->mode_1m) merge(&m->wram[(a & 0x1FFFE) | !m->select], v, strobe);
    } else if (a >= 0xFF8000) {
        io_write(m, a, v, strobe);
    } else if (!(strobe & 1)) {
        return;  /* the byte-wide chips are on the odd addresses */
    } else if (a >= 0xFF0000) {
        pcm_write(m, a >> 1 & 0x1FFF, (uint8_t)v);
    } else if (a >= 0xFE0000) {
        m->bram[a >> 1 & 0x1FFF] = (uint8_t)v;
    }
}
void m68k_idle(M68k *c, unsigned clocks) { (void)c, (void)clocks; }
void m68k_aborted(M68k *c, uint32_t a, unsigned fc, unsigned strobe, int write) { (void)c, (void)a, (void)fc, (void)strobe, (void)write; }
int m68k_iack(M68k *c, int level) { irq_lower(c->bus, level); return -1; }
void m68k_reset_out(M68k *c) { (void)c; }

/* ---- the console's side ---- */
/* Where in word RAM the console's address is, or -1: not its now. In 1 Mbit mode the upper half shows the bank as
 * columns of cells, 32, 16, 8 and 4 of them high, in the order the VDP's DMA wants a picture. */
static int32_t word_ram(const Mcd *m, uint32_t a) {
    a &= 0x3FFFE;
    if (!m->mode_1m) return m->to_sub ? -1 : (int32_t)(a >> 1);
    if (a >= 0x20000) {
        a &= 0x1FFFE;
        if (a < 0x10000) a = (a & 0xFC00) >> 8 | (a & 0x3FC) << 6 | (a & 0x10002);
        else if (a < 0x18000) a = (a & 0x7E00) >> 7 | (a & 0x1FC) << 6 | (a & 0x18002);
        else if (a < 0x1C000) a = (a & 0x3F00) >> 6 | (a & 0xFC) << 6 | (a & 0x1C002);
        else a = (a & 0x1F80) >> 5 | (a & 0x7C) << 6 | (a & 0x1E002);
    }
    return (int32_t)((a & 0x1FFFE) | m->select);
}
static uint16_t console_io_read(Mcd *m, uint32_t a, uint16_t open) {
    a &= 0x3E;
    if (a >= 0x30) return open;
    if (a >= 0x20) return m->status[(a & 15) >> 1];
    if (a >= 0x10) return m->command[(a & 15) >> 1];
    switch (a) {
    case 0x0:
        return (uint16_t)((m->irq_mask >> IRQ_CONSOLE & 1) << 15 | (m->irq >> IRQ_CONSOLE & 1) << 8 | m->request << 1 | m->run);
    case 0x2:
        return (uint16_t)(m->protect << 8 | m->bank << 6 | m->mode_1m << 2 |
                          (m->mode_1m ? m->swap << 1 | m->select : m->to_sub << 1 | !m->to_sub));
    case 0x4: return (uint16_t)(m->cdc.completed << 15 | m->cdc.ready << 14 | m->cdc.destination << 8);
    case 0x6: return (uint16_t)m->hint_vector;
    case 0x8: return cdc_host(m, TO_CONSOLE);
    case 0xC: return m->stopwatch;
    case 0xE: return (uint16_t)(m->cfm << 8 | m->cfs);
    default: return open;
    }
}
uint16_t mcd_read(Mcd *m, uint64_t master, uint32_t a, uint16_t open, const uint8_t *bios) {
    if (a < 0x200000) {
        a &= 0x3FFFE;
        if (a < 0x20000) {
            if (a == 0x70) return (uint16_t)(m->hint_vector >> 16);
            if (a == 0x72) return (uint16_t)m->hint_vector;
            return (uint16_t)(bios[a] << 8 | bios[a + 1]);
        }
        mcd_run(m, master);
        return m->request ? m->pram[(uint32_t)m->bank << 16 | (a >> 1 & 0xFFFF)] : open;
    }
    mcd_run(m, master);
    if (a >= 0xA00000) return console_io_read(m, a, open);
    int32_t at = word_ram(m, a);
    return at < 0 ? open : m->wram[at];
}
uint16_t mcd_dma_read(Mcd *m, uint64_t master, uint32_t a, uint16_t open, const uint8_t *bios) {
    uint16_t v = mcd_read(m, master, a, open, bios), late = m->dma_latch;
    if (a < 0x200000) return v;
    m->dma_latch = v;
    return late;
}
void mcd_write(Mcd *m, uint64_t master, uint32_t a, uint16_t v, unsigned strobe) {
    mcd_run(m, master);
    if (a < 0x200000) {
        a &= 0x3FFFE;
        if (a >= 0x20000 && m->request) merge(&m->pram[(uint32_t)m->bank << 16 | (a >> 1 & 0xFFFF)], v, strobe);
        return;
    }
    if (a < 0xA00000) {
        int32_t at = word_ram(m, a);
        if (at >= 0) merge(&m->wram[at], v, strobe);
        return;
    }
    a &= 0x3E;
    if (a >= 0x10) {
        if (a < 0x20) merge(&m->command[(a & 15) >> 1], v, strobe);
        return;
    }
    switch (a) {
    case 0x0:
        if (strobe & 1) {
            if (m->run && !(v & 1)) m->reset = 1, m->retry = m->held = 0, m->cpu.stopped = m->cpu.halted = 0;
            m->run = v & 1;
            m->request = m->run ? v >> 1 & 1 : 1;  /* holding it in reset takes its bus too */
            m->halt = m->request;
        }
        if ((strobe & 2) && (v & 0x100)) irq_raise(m, IRQ_CONSOLE);
        break;
    case 0x2:
        if (strobe & 1) {
            if (v & 2) {
                m->to_sub = 1;
                for (int i = 0; i < m->held; i++) merge(&m->wram[m->hold[i].addr >> 1 & 0x1FFFF], m->hold[i].data, m->hold[i].strobe);
                m->retry = m->held = 0;
            } else {
                m->swap = 1;
            }
            m->bank = v >> 6 & 3;
        }
        if (strobe & 2) m->protect = (uint8_t)(v >> 8);
        break;
    case 0x6: {
        uint16_t low = (uint16_t)m->hint_vector;
        merge(&low, v, strobe);
        m->hint_vector = (m->hint_vector & 0xFFFF0000) | low;
        break;
    }
    case 0xE: m->cfm = (uint8_t)(v >> 8); break;
    default: break;
    }
}

void mcd_mix(Mcd *m, float *l, float *r) {
    uint16_t last = (m->sound_r - 1) & (MCD_SOUND_MAX - 1);
    if (m->sound_r != m->sound_w) last = m->sound_r, m->sound_r = (m->sound_r + 1) & (MCD_SOUND_MAX - 1);
    *l += m->sound[last][0], *r += m->sound[last][1];
}

/* ---- power, the disc, states ---- */
void mcd_reset(Mcd *m) {
    M68k *c = &m->cpu;
    uint64_t cycles = c->cycles;
    memset(c, 0, sizeof *c);
    c->cycles = cycles, c->bus = m;
    m->run = m->mode_1m = m->to_sub = m->select = m->swap = m->priority = m->bank = m->protect = 0;
    m->request = m->halt = m->reset = 1;
    m->cfm = m->cfs = m->led = m->irq_mask = m->irq = m->timer = m->timer_count = m->retry = m->held = 0;
    m->stopwatch = m->dma_latch = 0;
    memset(m->command, 0, sizeof m->command);
    memset(m->status, 0, sizeof m->status);
    memset(&m->gpu, 0, sizeof m->gpu);
    memset(&m->cdc, 0, sizeof m->cdc);
    memset(&m->pcm, 0, sizeof m->pcm);
    for (int i = 0; i < 8; i++) m->pcm.v[i].pan = 0xFF;
    drive_reset(m);
    schedule(m);
}
Mcd *mcd_new(Disc *disc, uint32_t master_hz) {
    Mcd *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    m->disc = disc, m->master_hz = master_hz;
    m->hint_vector = 0xFFFFFFFF;
    m->tick_at = TICK, m->cd_at = MCD_CLOCK / 44100;
    uint64_t step = 1008ull * MCD_CLOCK;
    m->sound_at = step / master_hz, m->sound_rest = (uint32_t)(step % master_hz);
    /* backup RAM as the BIOS formats it: empty, its size in blocks, its name */
    static const char FORMAT[] = "___________\0\0\0\0@\0\x7D\0\x7D\0\x7D\0\x7D\0\0\0\0\0\0\0\0SEGA_CD_ROM\0\1\0\0\0RAM_CARTRIDGE___";
    memset(m->bram, 0xFF, sizeof m->bram);
    memcpy(m->bram + sizeof m->bram - 64, FORMAT, 64);
    mcd_reset(m);
    return m;
}
void mcd_free(Mcd *m) {
    if (!m) return;
    disc_close(m->disc);
    free(m);
}

int mcd_bios_region(const uint8_t *bios, size_t size) {
    if (size != MCD_BIOS_SIZE || memcmp(bios + 0x100, "SEGA", 4) || memcmp(bios + 0x180, "BR ", 3)) return 0;
    int r = bios[0x1F0];
    return r == 'J' || r == 'U' || r == 'E' ? r : 0;
}
int mcd_disc_region(const uint8_t *s, size_t size) {
    if (size < DISC_DATA_SECTOR || (memcmp(s, "SEGADISC", 8) && memcmp(s, "SEGABOOTDISC", 12))) return 0;
    return s[0x20B] == 0x7A ? 'U' : s[0x20B] == 0x64 ? 'E' : 'J';
}

uint32_t mcd_disc_hash(const Mcd *m) {
    uint32_t h = 2166136261u;
    if (!m->disc) return h;
    uint8_t s[DISC_DATA_SECTOR];
    disc_read_data(m->disc, 0, s);
    for (size_t i = 0; i < sizeof s; i++) h = (h ^ s[i]) * 16777619u;
    return (h ^ (uint32_t)disc_end(m->disc)) * 16777619u;
}

/* What indexes or is shifted is cut to its bits here or where it is used; what is caught up with step by step is near. */
const char *mcd_state_bad(Mcd *s, uint64_t master, uint32_t master_hz) {
    s->master_hz = master_hz;
    if (s->rest >= master_hz || s->sound_rest >= master_hz || s->cd_rest >= 44100) return "the Mega CD's clocks out of range";
    const uint64_t c = s->cpu.cycles, near = MCD_CLOCK;
    if (c >= 1ull << 56 || s->target > c + near || s->master > master + near || s->master + near * 5 < master)
        return "the Mega CD's clocks out of step";
    uint64_t *at[] = {&s->tick_at, &s->cd_at, &s->sound_at, &s->dma_at, &s->gpu_at};
    for (int i = 0; i < 5; i++) {
        const int used = i < 3 || (i == 3 ? s->cdc.active : s->gpu.active);
        if (used && (*at[i] > c + near || *at[i] + near < c)) return "the Mega CD's clocks out of step";
    }
    if (s->held > sizeof s->hold / sizeof s->hold[0]) return "the Mega CD's 68000 out of range";
    if (s->cdd.at >= DISC_AUDIO_SECTOR || (s->cdd.at & 3) || s->cdd.sector < -2 * DISC_RATE - 3 || s->cdd.sector > 1 << 20)
        return "the Mega CD's drive out of range";
    s->select &= 1, s->bank &= 3, s->priority &= 3, s->mode_1m &= 1;
    s->gpu.big_stamp &= 1, s->gpu.big_map &= 1, s->gpu.vcells &= 31, s->gpu.hdots &= 0x1FF;
    s->cdc.reg &= 15, s->cdc.destination &= 7;
    s->pcm.bank &= 15, s->pcm.voice &= 7;
    s->sound_r &= MCD_SOUND_MAX - 1, s->sound_w &= MCD_SOUND_MAX - 1;
    s->irq &= 0x7E, s->cpu.ipl = 0;
    irq_level(s);
    schedule(s);
    return NULL;
}
