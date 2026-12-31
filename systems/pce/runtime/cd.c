/* The CD-ROM² unit (cd.h), its SCSI bus, drive and ADPCM after ares:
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
#include "cd.h"

#include <stdlib.h>
#include <string.h>

enum { INACTIVE, SEEKING, READING, PLAYING, PAUSED, STOPPED };  /* mode */
enum { LOOP, INTERRUPT, ONCE };                                 /* play_mode: at the end of the range */
enum { SECTOR_CLOCKS = PCE_CD_CLOCK / DISC_RATE, SAMPLE_CLOCKS = 209, ADPCM_CLOCKS = 288, FADE_CLOCKS = 9217 };
enum { ACK_CLOCKS = 20, RAM_CLOCKS = 20 };                      /* estimates */
enum { IRQ_HALF = 0x04, IRQ_END = 0x08, IRQ_DONE = 0x20, IRQ_READY = 0x40 };
/* $180D: the pointers are taken from the latch when their bit rises, less one unless the bit below is set */
enum { WRITE_WHOLE = 0x01, WRITE_SET = 0x02, READ_WHOLE = 0x04, READ_SET = 0x08, LENGTH_SET = 0x10, PLAY = 0x20, STOP_AT_END = 0x40, RESET = 0x80 };
enum { MASTER_CLOCK = 21477272 };

static void update(PceCd *c);

/* ---- the drive ---- */

/* The sectors' time a seek takes: ares's fit to a TurboDuo, in whole numbers. */
static uint32_t distance(const PceCd *c) {
    const uint32_t far = (uint32_t)abs(c->lba - c->start);
    uint32_t root = 0;
    for (uint32_t bit = 1 << 11; bit; bit >>= 1)
        if ((root | bit) * (root | bit) <= far) root |= bit;
    return 17 + root * 29 / 100;
}

static void seek_then(PceCd *c, int mode) {
    c->mode = SEEKING, c->after_seek = (uint8_t)mode;
    /* CD-DA starts on the next sector tick. The data-read seek delay makes
     * games that start CD-DA on a picture cue miss that cue by up to seconds. */
    c->seek = mode == READING ? distance(c) : 1;
}

/* 1 when the drive has reached where it was sent. */
static int arrived(PceCd *c) {
    if (c->mode != SEEKING) return 1;
    if (c->seek && --c->seek) return 0;
    c->mode = c->after_seek;
    c->lba = c->start;
    return 1;
}

/* A sector's time has passed. */
static void sector(PceCd *c) {
    const int mode = c->mode == SEEKING ? c->after_seek : c->mode;
    if (mode == READING) {
        if (c->reply.reads < c->reply.writes || !arrived(c)) return;  /* the computer has not taken the last one: the drive waits */
        disc_read_data(c->disc, c->lba++, c->reply.data);  /* zeroes from what is no data sector */
        c->reply.reads = 0, c->reply.writes = sizeof c->reply.data;
        c->cd = 0, c->io = 1;
        c->irq |= IRQ_READY;
        if (c->lba >= c->end) c->mode = INACTIVE, c->last_sent = 1;
        update(c);
    } else if (mode == PLAYING) {
        if (!arrived(c)) return;
        if (c->lba >= c->end) {
            if (c->play_mode == LOOP && c->start < c->end) {
                seek_then(c, PLAYING);
            } else {
                c->mode = STOPPED;
                if (c->play_mode == INTERRUPT) c->irq |= IRQ_DONE;
            }
            return;
        }
        disc_read_audio(c->disc, c->lba++, c->sector);  /* a data track is silent */
        c->at = 0;
    } else if (mode == PAUSED) {
        arrived(c);
    }
}

/* ---- the SCSI bus ---- */

static uint8_t bcd(int v) { return (uint8_t)(v / 10 << 4 | v % 10); }
static int binary(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static void answer(PceCd *c, int ok) {
    c->req = c->cd = c->io = 1, c->msg = 0;
    c->bus = ok ? 0 : 1;
    c->message_next = 1, c->message_sent = c->status_sent = 0;
}

static void put(PceCd *c, int v) { c->reply.data[c->reply.writes++] = (uint8_t)v; }
static void put_time(PceCd *c, int32_t sectors) {
    put(c, bcd(sectors / (60 * DISC_RATE) % 100)), put(c, bcd(sectors / DISC_RATE % 60)), put(c, bcd(sectors % DISC_RATE));
}
static void send(PceCd *c) { c->cd = 0, c->io = 1, c->last_sent = 1; }

static const DiscTrack *track(const PceCd *c, int number) {
    int n;
    const DiscTrack *t = disc_tracks(c->disc, &n);
    number -= t->number;
    return number >= 0 && number < n ? t + number : NULL;
}

/* The position an audio command names, or -1. */
static int32_t position(const PceCd *c) {
    const uint8_t *q = c->command.data;
    const DiscTrack *t;
    switch (q[9] >> 6) {
    case 0: return q[3] << 16 | q[4] << 8 | q[5];
    case 1: return (binary(q[2]) * 60 + binary(q[3])) * DISC_RATE + binary(q[4]) - 2 * DISC_RATE;
    case 2: return (t = track(c, binary(q[2]))) ? t->start : -1;
    default: return -1;
    }
}

static void run_command(PceCd *c) {
    const uint8_t *q = c->command.data;
    const int32_t end = disc_end(c->disc);
    int n;
    switch (q[0]) {
    case 0x00:  /* test unit ready */
        answer(c, 1);
        break;
    case 0x08: {  /* read */
        const int32_t from = (q[1] & 0x1F) << 16 | q[2] << 8 | q[3];
        const DiscTrack *t = disc_track_at(c->disc, from);
        if (!t || !t->data) {
            answer(c, 0);
            break;
        }
        c->start = from, c->end = from + (q[4] ? q[4] : 256);
        c->reply.reads = c->reply.writes = 0;
        seek_then(c, READING);
        break;
    }
    case 0xD8: {  /* audio from here, to the end of the disc */
        const int32_t from = position(c);
        if (from < 0 || from >= end) {
            answer(c, 0);
            break;
        }
        c->start = from, c->end = end;
        c->play_mode = ONCE;
        seek_then(c, q[1] & 1 ? PLAYING : PAUSED);
        c->irq |= IRQ_DONE;
        answer(c, 1);
        break;
    }
    case 0xD9: {  /* audio up to here, and what to do then */
        int32_t to = position(c);
        if (to < 0 && q[9] >> 6 == 2) {
            const DiscTrack *tracks = disc_tracks(c->disc, &n);
            const int next = tracks[n - 1].number + 1;
            /* Track-addressed ranges can end immediately after the final track. */
            if (next <= 99 && q[2] == bcd(next)) to = end;
        }
        if (to < 0) {
            answer(c, 0);
            break;
        }
        c->end = to < end ? to : end;
        if (!(q[1] & 3)) {
            c->mode = STOPPED;
        } else {
            c->play_mode = (uint8_t)((q[1] & 3) - 1);
            if (c->mode == SEEKING) c->after_seek = PLAYING;
            else if (c->mode == PAUSED || c->mode == PLAYING) c->mode = PLAYING;
            else seek_then(c, PLAYING);
        }
        answer(c, 1);
        break;
    }
    case 0xDA: {  /* pause */
        const int mode = c->mode == SEEKING ? c->after_seek : c->mode;
        const int audio = mode == PLAYING || mode == PAUSED || mode == STOPPED;
        if (audio && c->mode == SEEKING) c->after_seek = PAUSED;
        else if (audio) c->mode = PAUSED;
        answer(c, audio);
        break;
    }
    case 0xDD: {  /* where the laser is, as the disc's subchannel Q says */
        const DiscTrack *t = disc_track_at(c->disc, c->lba);
        c->reply.reads = c->reply.writes = 0;
        put(c, c->mode == PLAYING ? 0 : c->mode == PAUSED ? 2 : c->mode == STOPPED ? 3 : 1);
        if (!t) t = disc_tracks(c->disc, &n) + n - 1;
        put(c, t->data ? 0x41 : 0x01), put(c, bcd(t->number)), put(c, c->lba >= t->start);
        put_time(c, abs(c->lba - t->start)), put_time(c, c->lba + 2 * DISC_RATE);
        send(c);
        break;
    }
    case 0xDE: {  /* the table of contents */
        const DiscTrack *t = disc_tracks(c->disc, &n);
        c->reply.reads = c->reply.writes = 0;
        if ((q[1] & 3) == 0) {
            put(c, bcd(t->number)), put(c, bcd(t[n - 1].number)), put(c, 0), put(c, 0);
        } else if ((q[1] & 3) == 1) {
            put_time(c, end + 2 * DISC_RATE), put(c, 0);
        } else {
            t = q[2] ? track(c, binary(q[2])) : t;
            const int32_t at = t ? t->start : end;
            if ((q[1] & 3) == 2) put_time(c, at + 2 * DISC_RATE);
            else put(c, at >> 16), put(c, at >> 8), put(c, at);
            put(c, t && !t->data ? 0 : 4);
        }
        send(c);
        break;
    }
    default:
        answer(c, 0);
    }
}

/* Brings the bus to where its lines say it is. */
static void update(PceCd *c) {
    if (c->rst) {
        c->mode = INACTIVE;
        c->irq &= (uint8_t)~(IRQ_READY | IRQ_DONE);
        c->bsy = c->req = c->msg = c->cd = c->io = c->sel = c->selected = 0;
        c->command.writes = c->reply.reads = c->reply.writes = 0;
        c->last_sent = c->message_next = c->message_sent = c->status_sent = 0;
        return;
    }
    if (!c->selected && c->sel) c->selected = c->bsy = c->req = c->cd = 1, c->msg = c->io = 0, c->command.writes = 0;
    if (!c->bsy) return;
    const int taken = c->req && c->ack;
    if (taken) c->req = 0;
    if (c->msg) {
        if (taken) c->message_sent = 1;
        if (!c->req && !c->ack && c->message_sent) {  /* the end: the bus is free */
            c->message_sent = c->bsy = c->selected = c->msg = c->cd = c->io = 0;
            c->irq &= (uint8_t)~IRQ_DONE;
        }
    } else if (!c->io) {  /* a command, byte by byte */
        if (taken && c->command.writes < 10) c->command.data[c->command.writes++] = c->bus;
        if (!c->req && !c->ack && c->command.writes) {
            const uint8_t op = c->command.data[0];
            const int known = op == 0x00 || op == 0x08 || op == 0xD8 || op == 0xD9 || op == 0xDA || op == 0xDD || op == 0xDE;
            if (known && c->command.writes < (op < 0x20 ? 6u : 10u)) {
                c->req = 1;
            } else {
                run_command(c);
                c->command.writes = 0;
                if (c->io && !c->cd) update(c);  /* its first byte */
            }
        }
    } else if (c->cd) {  /* the status, then a message */
        if (taken) c->status_sent = 1;
        if (!c->req && !c->ack && c->status_sent) {
            c->status_sent = 0;
            if (c->message_next) c->message_next = 0, c->req = c->msg = 1, c->bus = 0;
        }
    } else if (!c->req && !c->ack) {  /* data */
        if (c->reply.reads < c->reply.writes) {
            c->bus = c->reply.data[c->reply.reads++], c->req = 1;
        } else {
            c->irq &= (uint8_t)~IRQ_READY;
            if (c->last_sent) c->last_sent = 0, c->irq |= IRQ_DONE, answer(c, 1);
        }
    }
}

static int data_waits(const PceCd *c) { return c->req && !c->ack && !c->cd && c->io; }

/* The bus's byte; a data byte is acknowledged by the unit itself. */
static uint8_t take(PceCd *c) {
    const uint8_t v = c->bus;
    if (data_waits(c)) {
        c->ack = 1;
        update(c);
        c->ack_clocks = ACK_CLOCKS;
    }
    return v;
}

/* ---- ADPCM ---- */

static void half(PceCd *c) { c->irq = (uint8_t)((c->irq & ~IRQ_HALF) | (c->length < 0x8000 ? IRQ_HALF : 0)); }

static void at_end(PceCd *c) {
    c->irq = (uint8_t)((c->irq & ~IRQ_HALF) | IRQ_END);
    if (c->control & STOP_AT_END) c->playing = 0;
}

static void decode(PceCd *c, unsigned v) {  /* the MSM5205 */
    static const uint16_t STEP[49] = {
        16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209,
        230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552};
    static const int8_t MOVE[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    const int s = STEP[c->step], d = (v & 4 ? s : 0) + (v & 2 ? s / 2 : 0) + (v & 1 ? s / 4 : 0) + s / 8;
    const int level = c->level + (v & 8 ? -d : d), step = c->step + MOVE[v & 7];
    c->level = (int16_t)(level > 2047 ? 2047 : level < -2048 ? -2048 : level);
    c->step = (uint8_t)(step > 48 ? 48 : step < 0 ? 0 : step);
}

static void adpcm(PceCd *c) {
    if (++c->period < c->divider) return;
    c->period = 0;
    if (!c->playing) return;
    if (!c->nibble) {
        c->byte = c->ram[c->read_at++];
        if (!(c->control & LENGTH_SET) && c->length) c->length--;
    }
    decode(c, c->nibble ? c->byte & 15 : c->byte >> 4);
    c->nibble ^= 1;
    half(c);
    if (!(c->control & LENGTH_SET) && !c->length) at_end(c);
}

static void adpcm_control(PceCd *c, uint8_t v) {
    if (v & RESET) {
        c->irq &= (uint8_t)~(IRQ_HALF | IRQ_END);
        c->read_at = c->write_at = c->latch = 0, c->length = 0;
        c->read_data = c->write_data = c->read_wait = c->write_wait = 0;
        c->playing = c->nibble = c->byte = 0;
        c->control = 0;
        return;
    }
    if (v & ~c->control & WRITE_SET) c->write_at = (uint16_t)(c->latch - !(v & WRITE_WHOLE));
    if (v & ~c->control & READ_SET) c->read_at = (uint16_t)(c->latch - !(v & READ_WHOLE));
    if (v & LENGTH_SET) c->irq &= (uint8_t)~IRQ_END, c->length = c->latch;
    if (!(v & PLAY)) {
        c->playing = 0;
    } else if (!c->playing) {
        c->irq &= (uint8_t)~IRQ_HALF;
        c->playing = 1, c->nibble = 0, c->level = 0, c->step = 0;
    }
    if (c->irq & IRQ_END && v & STOP_AT_END) c->playing = 0;
    c->control = v;
}

/* ---- time ---- */

static void ram_written(PceCd *c) {
    half(c);
    if (!(c->control & LENGTH_SET) && c->length < 0xFFFF) c->length++;
    c->ram[c->write_at++] = c->write_data;
}

static void ram_read(PceCd *c) {
    c->read_data = c->ram[c->read_at++];
    half(c);
    if (c->control & LENGTH_SET) return;
    if (c->length) c->length--;
    else at_end(c);
}

static void next_sample(PceCd *c) {
    memmove(c->sample[0], c->sample[1], sizeof c->sample - sizeof c->sample[0]);
    int16_t *s = c->sample[3];
    s[0] = s[1] = 0;
    if (c->mode != PLAYING || c->at >= DISC_AUDIO_SECTOR) return;
    s[0] = (int16_t)(c->sector[c->at] | c->sector[c->at + 1] << 8);
    s[1] = (int16_t)(c->sector[c->at + 2] | c->sector[c->at + 3] << 8);
    c->at += 4;
}

static void dma(PceCd *c) {
    if (c->dma && !c->write_wait && data_waits(c)) c->write_data = take(c), c->write_wait = RAM_CLOCKS;
}

void pce_cd_run(PceCd *c, unsigned clocks) {
    c->rest += (uint64_t)clocks * PCE_CD_CLOCK;
    uint32_t left = (uint32_t)(c->rest / MASTER_CLOCK);
    c->rest %= MASTER_CLOCK;
    while (left) {
        dma(c);
        uint32_t n = left;  /* to the next thing that happens */
#define UNTIL(what) do { if ((what) && (what) < n) n = (what); } while (0)
        UNTIL(c->to_sector);
        UNTIL(c->to_sample);
        UNTIL(c->to_adpcm);
        UNTIL(c->to_fade);
        UNTIL(c->ack_clocks);
        UNTIL(c->read_wait);
        UNTIL(c->write_wait);
#undef UNTIL
        left -= n;
        if (!(c->to_sector -= n)) c->to_sector = SECTOR_CLOCKS, sector(c);
        if (!(c->to_sample -= n)) c->to_sample = SAMPLE_CLOCKS, next_sample(c);
        if (!(c->to_adpcm -= n)) c->to_adpcm = ADPCM_CLOCKS, adpcm(c);
        if (!(c->to_fade -= n)) {
            c->to_fade = FADE_CLOCKS;
            if (c->fade_left) c->fade_left--;
        }
        if (c->ack_clocks && !(c->ack_clocks = (uint8_t)(c->ack_clocks - n))) {
            c->ack = 0;
            update(c);
            if (c->cd) c->dma = 0;
        }
        if (c->write_wait && !(c->write_wait = (uint8_t)(c->write_wait - n))) ram_written(c);
        if (c->read_wait && !(c->read_wait = (uint8_t)(c->read_wait - n))) ram_read(c);
    }
}

/* ---- the registers ---- */

uint8_t pce_cd_read(PceCd *c, unsigned reg) {
    switch (reg) {
    case 0x0: return (uint8_t)(c->bsy << 7 | c->req << 6 | c->msg << 5 | c->cd << 4 | c->io << 3 | (c->regs[0] & 7));
    case 0x1: return c->bus;
    case 0x2: return (uint8_t)(c->ack << 7 | (c->irq_mask & 0x7F));
    case 0x3: return (uint8_t)(c->irq | (c->right ^= 1) << 1);
    case 0x4: return c->regs[4];
    case 0x5: return (uint8_t)c->sample[3][c->right];
    case 0x6: return (uint8_t)(c->sample[3][c->right] >> 8);
    case 0x8: return take(c);
    case 0xA:
        c->read_wait = RAM_CLOCKS;
        return c->read_data;
    case 0xB: return c->dma;
    case 0xC: return (uint8_t)((c->read_wait ? 0x80 : 0) | (c->playing ? 0x08 : 0) | (c->write_wait ? 0x04 : 0) | (c->irq & IRQ_END ? 0x01 : 0));
    case 0xD: return (uint8_t)((c->control & ~PLAY) | (c->playing ? PLAY : 0));
    default: return c->regs[reg];
    }
}

void pce_cd_write(PceCd *c, unsigned reg, uint8_t v) {
    c->regs[reg] = v;
    switch (reg) {
    case 0x0:  /* selects the drive */
        c->irq &= (uint8_t)~(IRQ_READY | IRQ_DONE);
        c->sel = 1;
        update(c);
        c->sel = 0;
        update(c);
        break;
    case 0x1:
        c->bus = v;
        update(c);
        break;
    case 0x2:
        c->irq_mask = v;
        c->ack = v >> 7;
        c->ack_clocks = 0;
        update(c);
        break;
    case 0x4:
        c->rst = v >> 1 & 1;
        update(c);
        break;
    case 0x8: case 0x9:
        c->latch = (uint16_t)(reg == 8 ? (c->latch & 0xFF00) | v : (c->latch & 0xFF) | v << 8);
        if (c->control & LENGTH_SET) c->length = c->latch;
        break;
    case 0xA:
        c->write_wait = RAM_CLOCKS, c->write_data = v;
        break;
    case 0xB:
        c->dma = v & 3;
        break;
    case 0xD:
        adpcm_control(c, v);
        break;
    case 0xE:
        c->divider = (uint8_t)(16 - (v & 15)), c->period = 0;
        break;
    case 0xF:
        if (v == c->fade) break;
        c->fade = v;
        c->fade_length = c->fade_left = v & 8 ? v & 4 ? 2500 : 6000 : 0;
        break;
    default: break;
    }
}

/* ---- the sound ---- */

void pce_cd_mix(const PceCd *c, int16_t *out) {
    /* t, in 256ths, of the way from the second sample to the third: a cubic through the four (Catmull-Rom) */
    const int t = (int)((SAMPLE_CLOCKS - c->to_sample) * 256 / SAMPLE_CLOCKS);
    const int fade_adpcm = c->fade & 2;
    int adpcm_level = c->playing ? c->level * 27 / 4 : 0;  /* as loud as Mednafen's */
    if (c->fade_length && fade_adpcm) adpcm_level = adpcm_level * (int)c->fade_left / (int)c->fade_length;
    for (int k = 0; k < 2; k++) {
        const int a = c->sample[0][k], b = c->sample[1][k], d = c->sample[2][k], e = c->sample[3][k];
        const int cubic = 3 * (b - d) + e - a, square = 2 * a - 5 * b + 4 * d - e;
        int cd = b + ((((cubic * t / 256 + square) * t / 256 + d - a) * t / 256) / 2);
        if (c->fade_length && !fade_adpcm) cd = cd * (int)c->fade_left / (int)c->fade_length;
        const int v = out[k] + cd / 2 + adpcm_level;
        out[k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

void pce_cd_reset(PceCd *c) {
    Disc *disc = c->disc;
    memset(c, 0, sizeof *c);
    c->disc = disc;
    c->to_sector = SECTOR_CLOCKS, c->to_sample = SAMPLE_CLOCKS, c->to_adpcm = ADPCM_CLOCKS, c->to_fade = FADE_CLOCKS;
    c->divider = 1;
}

int pce_cd_sane(const PceCd *c) {
    return c->to_sector - 1 < SECTOR_CLOCKS && c->to_sample - 1 < SAMPLE_CLOCKS && c->to_adpcm - 1 < ADPCM_CLOCKS &&
           c->to_fade - 1 < FADE_CLOCKS && c->mode <= STOPPED && c->after_seek <= STOPPED && c->play_mode <= ONCE &&
           c->seek < 1000 && c->lba >= -2 * DISC_RATE && c->lba < 1 << 22 && c->start >= -2 * DISC_RATE && c->start < 1 << 22 &&
           c->end >= 0 && c->end < 1 << 22 && (c->rst | c->ack | c->sel | c->io | c->cd | c->msg | c->req | c->bsy) <= 1 &&
           c->command.writes <= 10 && c->reply.reads <= c->reply.writes && c->reply.writes <= sizeof c->reply.data &&
           c->right <= 1 && c->at <= DISC_AUDIO_SECTOR && !(c->at & 3) && c->fade_length <= 6000 && c->fade_left <= c->fade_length &&
           c->length <= 0xFFFF && c->ack_clocks <= ACK_CLOCKS && c->read_wait <= RAM_CLOCKS && c->write_wait <= RAM_CLOCKS &&
           c->divider - 1 < 16 && c->playing <= 1 && c->nibble <= 1 && c->step <= 48 && c->level >= -2048 && c->level <= 2047 &&
           c->rest < MASTER_CLOCK;
}
