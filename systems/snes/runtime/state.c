#include "snes.h"
#include "state_file.h"
#include "zip.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SNES_STATE_VERSION = 5 };

typedef struct {
    uint64_t rom;
    uint32_t ipl, dsp_program, dsp_data, chips;
} StateIdentity;

static StateIdentity identity(const snes_machine *s)
{
    StateIdentity id = {.rom = snes_rom_hash(s), .chips = s->apu.has_ipl | (s->has_dsp1 << 1) | (s->has_sa1 << 2) |
                                                        (s->has_superfx << 3) | (s->has_cx4 << 4) |
                                                        (s->has_sdd1 << 5)};
    if (s->apu.has_ipl) id.ipl = zip_crc32(s->apu.ipl, sizeof s->apu.ipl);
    if (s->has_dsp1) {
        id.dsp_program = zip_crc32((const uint8_t *)s->dsp1.program, sizeof s->dsp1.program);
        id.dsp_data = zip_crc32((const uint8_t *)s->dsp1.data, sizeof s->dsp1.data);
    }
    return id;
}

/* Preserve the current cartridge mappings, firmware and host callbacks.
 * The ranges contain only machine state. Bump the version if they change. */
#define RANGE(first, end) {(uint8_t *)s + offsetof(snes_machine, first), \
                           offsetof(snes_machine, end) - offsetof(snes_machine, first)}
static int state_file(const char *path, snes_machine *s, StateIdentity *id,
                      uint32_t game, char *error, size_t length)
{
    const StatePart parts[] = {
        {id, sizeof *id},
        RANGE(sram, apu.cpu),
        /* SPC reset assigns a struct literal. Its trailing padding can
         * differ across compilers, even with identical register values. */
        {&s->apu.cpu, offsetof(spc700_state, stopped) + sizeof s->apu.cpu.stopped},
        RANGE(apu.dsp, apu.ipl),
        RANGE(apu.to_apu, dsp1.program),
        RANGE(dsp1.ram, audio_emit),
    };
    const int count = sizeof(parts) / sizeof(*parts);
    return error ? state_file_load(path, "SNES", SNES_STATE_VERSION, game, parts, count, error, length)
                 : state_file_save(path, "SNES", SNES_STATE_VERSION, game, parts, count);
}
#undef RANGE

/* A byte-edited state can carry a valid CRC and still contain invalid
 * representations of _Bool. Inspect their bytes before any typed read. */
static bool bools_valid(const bool *const *fields, size_t count)
{
    const bool no = false, yes = true;
    for (size_t i = 0; i < count; ++i)
        if (memcmp(fields[i], &no, sizeof no) && memcmp(fields[i], &yes, sizeof yes))
            return false;
    return true;
}

#define CHECK_BOOLS(...) do { \
    const bool *fields[] = {__VA_ARGS__}; \
    if (!bools_valid(fields, sizeof fields / sizeof *fields)) return false; \
} while (0)

static bool valid(const snes_machine *s, const snes_machine *live)
{
    const cpu65816_state *c = &s->cpu;
    const snes_apu *a = &s->apu;
    const snes_ppu *p = &s->ppu;
    const snes_sdsp *d = &a->dsp;
    CHECK_BOOLS(&c->e, &c->waiting, &c->stopped, &c->irq, &c->nmi, &c->nmi_edge,
                &c->nmi_latched, &c->irq_latched, &c->wrap_indirect_x,
                &a->cpu.sleeping, &a->cpu.stopped, &a->has_ipl, &a->dsp_half,
                &p->color_high, &p->field, &p->h_high, &p->v_high, &p->counter_latched,
                &p->range_over, &p->time_over, &d->key_sample, &d->echo_readonly,
                &s->hdma_seen, &s->dma_seen, &s->dma_active, &s->refresh_early, &s->has_dsp1, &s->has_sa1,
                &s->has_superfx, &s->superfx_oscillator, &s->plain_rom, &s->joy_strobe,
                &s->superfx.irq, &s->superfx.stopping, &s->superfx.blocked);
    const snes_cx4 *x = &s->cx4;
    CHECK_BOOLS(&s->has_cx4, &x->locked, &x->halted, &x->irq, &x->suspended, &x->preload, &x->preloading,
                &x->filling, &x->waiting, &x->dma, &x->bus, &x->bus_read, &x->bus_write);
    if (x->page > 1 || x->page_locked[0] > 1 || x->page_locked[1] > 1 || x->filled > 512 ||
        (x->filling && x->filled == 512) || x->credit > 0 || x->credit < -4096 || x->phase >= 21477272u)
        return false;
    const snes_sa1 *a1 = &s->sa1;
    const cpu65816_state *c1 = &a1->cpu;
    CHECK_BOOLS(&c1->e, &c1->waiting, &c1->stopped, &c1->irq, &c1->nmi, &c1->nmi_edge,
                &c1->nmi_latched, &c1->irq_latched, &c1->wrap_indirect_x,
                &a1->overflow, &a1->dma, &a1->convert_dma);
    /* A long debt would stop the SA-1; a long credit would stop the emulator. */
    if (a1->bit > 7 || a1->credit > 0 || a1->credit < -4096) return false;
    const snes_superfx *g = &s->superfx;
    if (g->source > 15 || g->target > 15 || g->credit > 0 || g->credit < -4096 || g->paid > 4096 ||
        g->phase >= 21477272u || g->blocked)
        return false;
    const snes_sdd1 *z = &s->sdd1;
    CHECK_BOOLS(&s->has_sdd1, &z->started, &z->second_ready);
    if (z->bit > 7 || z->planes > 3 || z->context_kind > 3 || z->plane > 7) return false;
    for (unsigned i = 0; i < 32; ++i)
        if (z->status[i] > 32 || z->likely[i] > 1) return false;
    for (unsigned i = 0; i < 8; ++i) {
        const sdsp_voice *v = &d->voice[i];
        CHECK_BOOLS(&v->end, &v->looped, &s->hdma_transfer[i]);
        if (v->write_index >= 12 || v->position > 0x7fff || v->envelope > 2047 ||
            v->key_delay > 5 || v->envelope_mode > 3 || v->brr_offset > 8)
            return false;
    }
    for (unsigned i = 0; i < 3; ++i) {
        const snes_apu_timer *t = &a->timer[i];
        CHECK_BOOLS(&t->stage, &t->line);
        if (t->divider >= (i == 2 ? 16u : 128u) || t->output > 15) return false;
    }
    /* A long debt would stop the emulator, a long lead the sound. */
    int32_t lead = (int32_t)(a->time - a->now);
    if (lead < -4096 || lead > 4096) return false;
    const snes_apu_port_queue *queues[] = {&a->to_queue, &a->from_queue};
    for (unsigned q = 0; q < 2; ++q) {
        if (queues[q]->count > SNES_APU_PORT_WRITES) return false;
        for (unsigned i = 0; i < queues[q]->count; ++i)
            if (queues[q]->write[i].port > 3) return false;
    }
    if (s->has_dsp1 != live->has_dsp1 || s->has_sa1 != live->has_sa1 ||
        s->has_superfx != live->has_superfx || s->has_cx4 != live->has_cx4 ||
        s->has_sdd1 != live->has_sdd1 || s->superfx_oscillator != live->superfx_oscillator ||
        s->plain_rom != live->plain_rom || a->has_ipl != live->apu.has_ipl ||
        c->wrap_indirect_x != live->cpu.wrap_indirect_x) return false;
    for (unsigned i = 0; i < 2; ++i) {
        const snes_dsp1_flags *f = &s->dsp1.flags[i];
        CHECK_BOOLS(&f->carry, &f->zero, &f->sign, &f->saved_sign, &f->overflow, &f->sticky_overflow);
        /* Bound intermediate signed products and additions in the mixer. */
        if (d->main_mix[i] < INT16_MIN || d->main_mix[i] > INT16_MAX ||
            d->echo_mix[i] < INT16_MIN || d->echo_mix[i] > INT16_MAX ||
            d->echo_input[i] < -262144 || d->echo_input[i] > 262144) return false;
    }
    for (unsigned i = 0; i < 16; ++i)
        if (s->dsp1.stack[i] >= 2048) return false;

    unsigned speed = s->pal ? 21281370u : 21477272u;
    return (p->width == 256 || p->width == 512) &&
        (p->height == 224 || p->height == 239 || p->height == 448 || p->height == 478) &&
        s->hdma_pending <= 2 && s->line <= (s->pal ? 312u : 262u) && s->clock < 1364 &&
        s->apu_phase < speed && s->dsp1_phase < speed && s->dma_remaining <= 65536 &&
        (!s->dma_remaining || s->dma_enable) &&
        d->phase < 32 && d->echo_history_index < 8 && d->pitch <= 0x7fff &&
        d->voice_output >= INT16_MIN && d->voice_output <= INT16_MAX &&
        s->dsp1.pc < 2048 && s->dsp1.rp < 1024 && s->dsp1.sp < 16;
}
#undef CHECK_BOOLS

int snes_state_save(snes_machine *s, const char *path)
{
    StateIdentity id = identity(s);
    return state_file(path, s, &id, (uint32_t)id.rom, NULL, 0);
}

int snes_state_load(snes_machine *s, const char *path, char *error, size_t length)
{
    snes_machine *copy = malloc(sizeof *copy);
    if (!copy) {
        snprintf(error, length, "out of memory");
        return -1;
    }
    memcpy(copy, s, sizeof *copy);
    StateIdentity expected = identity(s), found;
    int result = state_file(path, copy, &found, (uint32_t)expected.rom, error, length);
    if (!result && found.rom != expected.rom) {
        snprintf(error, length, "a state of another game");
        result = -1;
    }
    if (!result && (found.chips != expected.chips || found.ipl != expected.ipl ||
                    found.dsp_program != expected.dsp_program || found.dsp_data != expected.dsp_data)) {
        snprintf(error, length, "a state made with different SNES firmware");
        result = -1;
    }
    if (!result && !valid(copy, s)) {
        snprintf(error, length, "invalid SNES machine state");
        result = -1;
    }
    if (!result) memcpy(s, copy, sizeof *s);
    free(copy);
    return result;
}
