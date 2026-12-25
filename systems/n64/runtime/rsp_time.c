/* Which instructions go side by side; two cycles until a loaded scalar
 * register can be read, three for a vector register; a store two cycles
 * after a load waits for DMEM. The rules follow ares (docs/sources.md):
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
#include "rsp_time.h"

#include <stdlib.h>
#include <string.h>

#include "rsp_ops.h"

typedef struct {
    uint64_t use, def;              /* as rsp_pipe.wrote */
    uint64_t fake;                  /* a field that names a vector register it does not read: only for pairing */
    uint8_t control_use, control_def;
    bool vector, load, store, branch, group;
} Op;

enum { VCO = 1, VCC = 2, VCE = 4 };
#define R(n) ((uint64_t)1 << (n) & ~(uint64_t)1)
#define V(n) ((uint64_t)1 << 32 << (n))
#define VECTORS 0xffffffff00000000ull

static Op decode(uint32_t w)
{
    const unsigned op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, sa = w >> 6 & 31, f = w & 63;
    const uint64_t eight = (uint64_t)0xff << 32 << (rt & ~7u);   /* LTV and STV */
    Op o = {0};
    switch (op) {
    case 0x00:                                                   /* what only computes is there for the next one */
        if (f == 0x0d) o.branch = true;                          /* BREAK */
        else if (f == 0x08 || f == 0x09) o.branch = true, o.use = R(rs);
        else if (f == 0x00 || f == 0x02 || f == 0x03) o.use = R(rt);
        else if (f == 0x04 || f == 0x06 || f == 0x07 || (f >= 0x20 && f <= 0x27) || f == 0x2a || f == 0x2b) o.use = R(rs) | R(rt);
        break;
    case 0x01: if (!(rt & 0x0e)) o.branch = true, o.use = R(rs); break;
    case 0x02: case 0x03: o.branch = true; break;
    case 0x04: case 0x05: o.branch = true, o.use = R(rs) | R(rt); break;
    case 0x06: case 0x07: o.branch = true, o.use = R(rs); break;
    case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: o.use = R(rs); break;
    case 0x10:
        if (rs == 0) o.def = R(rt), o.load = o.store = true;
        else if (rs == 4) o.use = R(rt), o.load = o.store = true;
        break;
    case 0x12:
        if (rs < 16) {
            if (rs & 1 || rs > 6) break;
            o.load = o.store = true;
            if (rs == 0) o.def = R(rt), o.use = V(rd);           /* MFC2 */
            else if (rs == 2) o.def = R(rt), o.control_use = (uint8_t)(1 << (rd & 3));
            else if (rs == 4) o.use = R(rt), o.def = V(rd), o.group = true;
            else o.use = R(rt), o.control_def = (uint8_t)(1 << (rd & 3));
            break;
        }
        o.vector = true;
        if (f == 0x37) {                                         /* VNOP */
            o.fake = V(sa), o.group = true;
        } else if (f >= 0x30 && f < 0x37) {                      /* VRCP to VRSQH, VMOV */
            o.def = V(sa), o.use = V(rt), o.fake = V(rd);
        } else if (f < 0x12 || (f >= 0x13 && f < 0x16) || f == 0x1d || (f >= 0x20 && f < 0x2e)) {
            o.def = V(sa);
            if (f == 0x02 || f == 0x0a) o.use = V(rt);           /* VRNDP, VRNDN */
            else if (f != 0x0b && f != 0x1d) o.use = V(rd) | V(rt);  /* not VMACQ, VSAR */
            if (f >= 0x10 && f < 0x16) o.control_use = VCO;
            else if (f >= 0x20 && f < 0x28) o.control_use = VCO | VCC | (f >= 0x24 && f < 0x27 ? VCE : 0);
            o.control_def = o.control_use;
        }
        break;
    case 0x20: case 0x21: case 0x23: case 0x24: case 0x25: case 0x27: o.def = R(rt), o.use = R(rs), o.load = true; break;
    case 0x28: case 0x29: case 0x2b: o.use = R(rs) | R(rt), o.store = true; break;
    case 0x32:
        if (rd > 0x0b || rd == 0x0a) break;
        o.use = R(rs), o.load = true, o.group = rd == 0x0b, o.def = rd == 0x0b ? eight : V(rt);
        break;
    case 0x3a:
        if (rd > 0x0b) break;
        o.use = R(rs) | (rd == 0x0b ? eight : V(rt)), o.store = true;
        break;
    }
    return o;
}

/* A cycle passes before the last one's instructions could start */
static void stall(rsp_pipe *p)
{
    p->wrote[3] = p->wrote[2], p->load[3] = p->load[2];
    p->wrote[2] = p->wrote[1], p->load[2] = p->load[1];
    p->wrote[1] = 0, p->load[1] = 0;
}

static unsigned waits(rsp_pipe *p, uint64_t use, bool store)
{
    const uint32_t r = (uint32_t)use;
    const uint64_t v = use & VECTORS;
    unsigned n = r & p->wrote[1] ? 2 : r & p->wrote[2] ? 1 : 0;
    unsigned vector = v & p->wrote[1] ? 3 : v & p->wrote[2] ? 2 : v & p->wrote[3] ? 1 : 0;
    if (n < vector) n = vector;
    for (unsigned i = 0; i < n; ++i) stall(p);
    for (; store && p->load[2]; ++n) stall(p);
    return n;
}

/* A new cycle: what was the last is the one before */
static void pass(rsp_pipe *p)
{
    p->open = p->group = p->control = p->store = 0;
    stall(p);
    p->wrote[1] = p->wrote[0], p->load[1] = p->load[0];
    p->wrote[0] = 0, p->load[0] = 0;
}

/* Nothing that no longer matters: fewer states */
static void tidy(rsp_pipe *p)
{
    p->load[3] = 0;
    p->wrote[3] &= VECTORS;
    if (p->open) return;
    p->group = p->control = p->store = 0;
    p->wrote[3] = 0;
    p->wrote[2] &= VECTORS;
    p->load[2] = 0;
}

/* The cycles this instruction adds: none beside the last one */
static unsigned issue(rsp_pipe *p, uint32_t w)
{
    const Op o = decode(w);
    const uint64_t written = p->wrote[0] & VECTORS;
    unsigned cycles;
    if (p->open && (p->open == 2) != o.vector && !(written & (o.use | o.def)) && !(p->control & (o.control_use | o.control_def)) &&
        !((p->group || !o.group) && (written & o.fake))) {
        cycles = waits(p, o.use, p->store || o.store);
        p->open = 0;
    } else {
        pass(p);
        cycles = 1 + waits(p, o.use, o.store);
        p->open = p->single || o.branch ? 0 : 1 + o.vector;
        p->group = o.group;
        p->control = o.control_def;
        p->store = o.store;
    }
    p->wrote[0] |= o.def;
    p->load[0] |= o.load;
    p->single = o.branch;
    tidy(p);
    return cycles;
}

/* -- the states' numbers ---------------------------------------------- */

/* shortcut: with too many states all but the running RSP's are forgotten; another machine's
 * RSP would go on with an empty pipeline. Games have a few thousand. */
enum { STATES = 1 << 17, SLOTS = 2 * STATES };
static struct {
    struct { uint32_t word; rsp_timed time; } recent[4096];
    struct { const rsp_timed *block; rsp_timed time; } blocks[4096];
    rsp_pipe state[STATES];
    uint32_t slot[SLOTS];           /* index + 1 */
    uint32_t count, first;          /* a number is first + index, from 1 */
} *known;

static const rsp_pipe empty;

rsp_pipe rsp_pipe_of(uint32_t number)
{
    return known && number >= known->first && number - known->first < known->count ? known->state[number - known->first] : empty;
}

uint32_t rsp_pipe_number(const rsp_pipe *p)
{
    if (!memcmp(p, &empty, sizeof empty)) return 0;
    if (!known) {
        if (!(known = calloc(1, sizeof *known))) return 0;       /* out of memory: no waits */
        known->first = 1;
    }
    uint64_t word[sizeof *p / 8], h = 0;
    memcpy(word, p, sizeof word);
    for (unsigned i = 0; i < sizeof word / sizeof *word; ++i) h = (h ^ word[i]) * 0x9e3779b97f4a7c15ull, h ^= h >> 29;
    uint32_t at = h % SLOTS;
    for (; known->slot[at]; at = (at + 1) % SLOTS)
        if (!memcmp(&known->state[known->slot[at] - 1], p, sizeof *p)) return known->first + known->slot[at] - 1;
    if (known->count == STATES) {
        known->first += STATES;
        known->count = 0;
        memset(known->blocks, 0, sizeof known->blocks);
        memset(known->recent, 0, sizeof known->recent);
        memset(known->slot, 0, sizeof known->slot);
        at = h % SLOTS;
    }
    known->state[known->count] = *p;
    known->slot[at] = ++known->count;
    return known->first + known->count - 1;
}

void rsp_time(const N64 *n, rsp_timed *t, uint32_t pc, unsigned count)
{
    /* The same word can be reached with several pipeline states, e.g.
     * on the first and later trips round a loop. Keep alternate times
     * behind the interpreter's per-PC entry. */
    uint32_t word = 0, slot = 0;
    if (count == 1) {
        word = rsp_word(n, pc & 0xffc);
        slot = (word * 2654435761u + n->rsp.at * 2246822519u) >> 20;
        if (known && known->recent[slot].word == word && known->recent[slot].time.in == n->rsp.at + 1) {
            *t = known->recent[slot].time;
            return;
        }
    }
    rsp_pipe p = rsp_pipe_of(n->rsp.at);
    unsigned cycles = 0, before = 0;
    for (unsigned i = 0; i < count; ++i) {
        before = cycles;
        cycles += issue(&p, count == 1 ? word : rsp_word(n, (pc + 4 * i) & 0xffc));
    }
    *t = (rsp_timed){.in = n->rsp.at + 1, .out = rsp_pipe_number(&p), .before = (uint16_t)(before * RSP_CYCLE), .cycles = (uint16_t)(cycles * RSP_CYCLE)};
    if (count == 1 && known) {
        known->recent[slot].word = word;
        known->recent[slot].time = *t;
    }
}

/* Each recompiled stretch has its own static timing entry. Its address
 * identifies the instructions even when another overlay uses the same PC.
 * Keep alternate incoming states, including the cost of a taken branch. */
static unsigned block_slot(const rsp_timed *t, uint32_t state)
{
    return ((uint32_t)(uintptr_t)t * 2654435761u + state * 2246822519u) >> 20;
}

void rsp_time_block(const N64 *n, rsp_timed *t, uint32_t pc, unsigned count)
{
    if (known && t->in) {
        const unsigned slot = block_slot(t, n->rsp.at);
        const unsigned old = block_slot(t, t->in - 1);
        const bool hit = known->blocks[slot].block == t && known->blocks[slot].time.in == n->rsp.at + 1;
        const rsp_timed previous = *t;
        if (hit) *t = known->blocks[slot].time;
        known->blocks[old].block = t;
        known->blocks[old].time = previous;
        if (hit) return;
    }
    rsp_time(n, t, pc, count);
}

void rsp_time_forget(void)
{
    if (known) memset(known->blocks, 0, sizeof known->blocks);
}

void rsp_time_turned(rsp_timed *t, bool odd)
{
    rsp_pipe p = rsp_pipe_of(t->out);
    pass(&p);
    p.single = odd;                                              /* IMEM is read two words at a time */
    tidy(&p);
    t->turned[odd] = rsp_pipe_number(&p) + 1;
}
