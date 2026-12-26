/* Save states (core/state_file.h): the machine up to N64.rom, the saves, the
 * last picture and RDRAM. The ROM, recompiled code and what the owner keeps
 * (the text, the "written" marks) are not in it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "state_file.h"

enum { N64_STATE_VERSION = 4 };  /* raised when a part or anything before N64.rom changes */
enum { PICTURE = 640 * 288 * sizeof(uint32_t), HIDDEN = N64_RDRAM / 2 };

/* The registers come first: fuzz_state changes a state's first MB. */
static int state_file(const char *path, N64 *n, uint32_t size[2], char *err, size_t errlen)
{
    const StatePart parts[] = {
        {n, offsetof(N64, rom)}, {size, 2 * sizeof *size}, {n->save, sizeof n->save}, {n->pak, sizeof n->pak},
        {n->isv, sizeof n->isv}, {n->picture, PICTURE}, {n->hidden, HIDDEN}, {n->rdram, N64_RDRAM},
    };
    const int count = sizeof parts / sizeof *parts;
    return err ? state_file_load(path, "N64", N64_STATE_VERSION, n->rom_hash, parts, count, err, errlen)
               : state_file_save(path, "N64", N64_STATE_VERSION, n->rom_hash, parts, count);
}

int n64_state_save(const N64 *n, const char *path)
{
    N64 *copy = malloc(sizeof *copy);
    if (!copy) return -1;
    if (n->hle) hle_fetch(n, 0, N64_RDRAM);                      /* with the pictures that only the card has */
    memcpy(copy, n, sizeof *copy);
    memset(copy->cpu.written, 0, sizeof copy->cpu.written);      /* this run's own: only the recompiled code reads them */
    memset(copy->cpu.cache.same, 0, sizeof copy->cpu.cache.same);
    memset(&copy->cpu.bus, 0, sizeof copy->cpu.bus);
    copy->cpu.code = NULL;
    copy->cpu.until = 0;
    if (n->hle_due) copy->dp_done = 0;                           /* the RSP stands at its task's start: loaded, it does all of it again */
    copy->rsp.pipe = rsp_pipe_of(copy->rsp.at);
    copy->rsp.at = 0;
    uint32_t size[2] = {n->width, n->height};
    int bad = state_file(path, copy, size, NULL, 0);
    free(copy);
    return bad;
}

/* A state can be changed and its CRC made right: what the machine uses as an
 * index, a loop's end or a bool is checked before anything reads it. */
static bool bools(const bool *const *field, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (*(const uint8_t *)field[i] > 1) return false;
    return true;
}
#define BOOLS(...) bools((const bool *const[]){__VA_ARGS__}, sizeof((const bool *const[]){__VA_ARGS__}) / sizeof(bool *))

static bool within(int64_t v, int64_t low, int64_t high) { return v >= low && v <= high; }

static bool dma_valid(const sp_dma *d)
{
    return d->direction >= SP_IDLE && d->direction <= SP_SAVE && d->mem < 0x2000 && d->dram < 1 << 24 &&
        !(d->length & ~0xff8u) && d->count < 256 && !(d->skip & ~0xff8u);
}

static bool rsp_valid(const rsp *s)
{
    if (s->r[0] || (s->pc & ~0xffcu) || (s->next & ~0xffcu) || s->turn > 2) return false;
    for (unsigned i = 0; i < 8; ++i)
        if (s->vcol[i] > 1 || s->vcoh[i] > 1 || s->vccl[i] > 1 || s->vcch[i] > 1 || s->vce[i] > 1) return false;
    return true;
}

static bool rdp_valid(const rdp *r)
{
    if (!BOOLS(&r->interlace, &r->keep_odd)) return false;
    for (unsigned i = 0; i < 8; ++i) {
        const rdp_tile *t = &r->tile[i];
        if (!BOOLS(&t->clamp_s, &t->clamp_t, &t->mirror_s, &t->mirror_t) || t->fmt > 7 || t->size > 3 ||
            t->line > 511 << 3 || t->addr > 511 << 3 || t->palette > 15 || t->mask_s > 10 || t->mask_t > 10 ||
            t->shift_s > 15 || t->shift_t > 15 || !within(t->slo, 0, 0xfff) || !within(t->shi, 0, 0xfff) ||
            !within(t->tlo, 0, 0xfff) || !within(t->thi, 0, 0xfff)) return false;
    }
    for (unsigned i = 0; i < 6; ++i) if (!within(r->convert[i], -511, 511)) return false;
    for (unsigned i = 0; i < 3; ++i) if (!within(r->key_center[i], 0, 255) || !within(r->key_scale[i], 0, 255)) return false;
    for (unsigned i = 0; i < 4; ++i) if (!within(r->last_mem[i], 0, 255)) return false;
    for (unsigned i = 0; i < 2; ++i) if (!within(r->last_shift[i], 0, 15)) return false;
    return r->start < 1 << 24 && r->end < 1 << 24 && r->current < (1 << 24) + 8 &&
        r->count < 44 && !(r->count & 1) &&                      /* words come in pairs, up to a command's 44 */
        within(r->prim_min_lod, 0, 31) && within(r->prim_lod_frac, 0, 255) && !(r->prim_z & ~0x7fff0000) &&
        within(r->prim_dz, 0, 0xffff) && within(r->sxlo, 0, 0xfff) && within(r->sylo, 0, 0xfff) &&
        within(r->sxhi, 0, 0xfff) && within(r->syhi, 0, 0xfff) && r->color_width <= 1024 && r->color_fmt < 8 &&
        r->color_size < 4 && r->color_addr < 1 << 24 && r->z_addr < 1 << 24 && r->tex_addr < 1 << 24 &&
        r->tex_width <= 1024 && r->tex_size < 4;
}

static bool valid(const N64 *n, const uint32_t size[2])
{
    const vr4300 *c = &n->cpu;
    const n64_flash *f = &n->flash;
    if (!BOOLS(&c->delay, &c->in_delay, &c->llbit, &n->pif_joybus, &n->si_to_rdram, &n->rsp_running, &n->frame_done,
               &f->has_high, &f->stale, &f->status_asked)) return false;
    /* The clocks, as n64_run_frame leaves them: an event or a chip far behind
     * the CPU would have it catch up for ever, one far ahead never comes. */
    enum { SLACK = N64_CLOCK / 25 };
    const uint64_t t = c->cycles;
    if (t > 1ull << 56 || c->timer_at <= t || !n->vi_next || n->vi_next > t + SLACK || n->pi_write_done > t + SLACK ||
        n->rsp.clock > (t + SLACK) * 2 || (!(n->sp_status & 1) && n->rsp.clock + SLACK < t * 2) || n->sound_at > 1ull << 46 ||
        !within((int64_t)(n->sound_at * (N64_CLOCK / 6000) / 8 - t), -SLACK, SLACK)) return false;  /* 48000 a second: sound_run */
    for (unsigned i = 0; i < 2; ++i) if ((n->ai_addr[i] & ~0xfffff8u) || (n->ai_len[i] & ~0x3fff8u)) return false;
    return !c->r[0] && !n->rsp_running && n->vi_line < 1024 && n->vi_field < 2 && n->vi_idle < 1 << 20 && n->vi_fraction < N64_CLOCK && n->ai_count < 3 &&
        dma_valid(&n->sp_now) && dma_valid(&n->sp_queued) && f->sector < 8 && (n->flash_words || !(f->at & 1)) &&
        ((!size[0] && !size[1]) || (size[0] == 640 && (size[1] == 240 || size[1] == 288))) &&
        rsp_valid(&n->rsp) && rdp_valid(&n->rdp);
}

int n64_state_load(N64 *n, const char *path, char *err, size_t errlen)
{
    N64 *copy = malloc(sizeof *copy);
    uint8_t *memory = malloc((size_t)PICTURE + HIDDEN + N64_RDRAM);
    int bad = -1;
    if (!copy || !memory) {
        snprintf(err, errlen, "out of memory");
    } else {
        memcpy(copy, n, sizeof *copy);
        copy->picture = (uint32_t *)memory;
        copy->hidden = memory + PICTURE;
        copy->rdram = copy->hidden + HIDDEN;
        uint32_t size[2];
        bad = state_file(path, copy, size, err, errlen);
        if (!bad && !valid(copy, size)) {
            bad = -1;
            snprintf(err, errlen, "damaged: values no Nintendo 64 has");
        }
        if (!bad) {
            if (n->hle) hle_fetch(n, 0, N64_RDRAM);
            /* its code is checked again: every page has just been written */
            for (unsigned i = 0; i < VR4300_PAGES; ++i) copy->cpu.written[i] = n->cpu.written[i] + 2;
            memset(copy->cpu.cache.same, 0, sizeof copy->cpu.cache.same);
            copy->cpu.bus = n->cpu.bus;
            copy->cpu.code = n->cpu.code;
            copy->rsp.at = rsp_pipe_number(&copy->rsp.pipe);
            memset(&copy->rsp.pipe, 0, sizeof copy->rsp.pipe);
            memcpy(n, copy, offsetof(N64, rom));
            vr4300_tlb_changed();
            rsp_code_changed(n);
            n->hle_due = 0;
            n->width = size[0];
            n->height = size[1];
            n->save_written |= memcmp(n->save, copy->save, sizeof n->save) != 0;
            n->pak_written |= memcmp(n->pak, copy->pak, sizeof n->pak) != 0;
            memcpy(n->save, copy->save, sizeof n->save);
            memcpy(n->pak, copy->pak, sizeof n->pak);
            memcpy(n->isv, copy->isv, sizeof n->isv);
            memcpy(n->picture, copy->picture, PICTURE);
            memcpy(n->rdram, copy->rdram, N64_RDRAM);
            for (size_t i = 0; i < HIDDEN; ++i) n->hidden[i] = copy->hidden[i] & 3;
            n->sound_length = 0;
            n->ai_taken = 0;
        }
    }
    free(memory);
    free(copy);
    return bad;
}
