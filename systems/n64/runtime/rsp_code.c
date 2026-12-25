#include "rsp_code.h"

#include <stdlib.h>

#include "rsp_ops.h"

int rsp_flow(uint32_t w)
{
    switch (w >> 26) {
    case 0x00:
        switch (w & 63) {
        case 0x08: return RSP_RETURN;
        case 0x09: return RSP_CALL_REGISTER;
        case 0x0d: return RSP_BREAK;
        default: return RSP_PLAIN;
        }
    case 0x01: return w >> 16 & 0x0e ? RSP_PLAIN : RSP_BRANCH;
    case 0x02: return RSP_JUMP;
    case 0x03: return RSP_CALL;
    case 0x04: case 0x05: case 0x06: case 0x07: return RSP_BRANCH;
    case 0x10: return RSP_COP0;
    default: return RSP_PLAIN;
    }
}

bool rsp_slot(uint32_t w) { return rsp_flow(w) == RSP_PLAIN || rsp_flow(w) == RSP_COP0; }

enum { MOST_INSTRUCTIONS = 24 };                /* the RSP runs 85 at a time at most */

static bool branches(int flow) { return flow != RSP_PLAIN && flow < RSP_COP0; }

void rsp_shape_of(rsp_shape *k, const vr4300_region *r)
{
    bool runs[1024] = {0};                      /* reached other than as a delay slot, and not left out */
    memset(k, 0, sizeof *k);
    memcpy(k->word, r->word, sizeof k->word);
    for (unsigned i = 0; i < 1024; ++i) if (r->known[i]) k->flow[i] = (uint8_t)rsp_flow(r->word[i]);
    for (unsigned i = 0; i < 1024; ++i) {
        if (!r->known[i]) continue;
        unsigned to = k->flow[i] == RSP_BRANCH ? (i + 1 + (uint32_t)(int16_t)r->word[i]) & 1023 : r->word[i] & 1023;
        if (k->flow[i] == RSP_BRANCH || k->flow[i] == RSP_JUMP || k->flow[i] == RSP_CALL) k->head[to] = r->known[to];
    }
    for (unsigned i = 0; i < 1024; ++i) {
        if (!r->known[i]) continue;
        bool slot = i && runs[i - 1] && branches(k->flow[i - 1]);
        runs[i] = !slot || k->head[i];
        if (branches(k->flow[i]) && (i == 1023 || !r->known[i + 1] || !rsp_slot(r->word[i + 1]))) runs[i] = false;
        if (!i || !runs[i - 1] || k->flow[i - 1] != RSP_PLAIN) k->head[i] = true;
    }
    for (unsigned i = 0, n = 0; i < 1024; ++i) {                 /* cut the long stretches */
        n = !runs[i] || k->head[i] ? 1 : n + 1;
        if (n <= MOST_INSTRUCTIONS) continue;
        k->head[i] = true;
        n = 1;
    }
    for (int i = 1023; i >= 0; --i) {
        if (!runs[i]) continue;
        k->count[i] = (uint8_t)(1 + branches(k->flow[i]));
        if (k->flow[i] == RSP_PLAIN && i < 1023 && runs[i + 1] && !k->head[i + 1]) k->count[i] = (uint8_t)(k->count[i] + k->count[i + 1]);
    }
}

/* Follows the code from word `at` within IMEM, into r->known. */
static void explore(vr4300_region *r, unsigned at)
{
    unsigned work[3072], n = 0;
    work[n++] = at;
    while (n) {
        unsigned i = work[--n];
        if (r->known[i]) continue;
        uint32_t w = r->word[i];
        int flow = rsp_flow(w);
        if (flow != RSP_PLAIN && flow < RSP_COP0) {
            if (i == 1023 || !rsp_slot(r->word[i + 1])) continue;  /* its delay slot: the interpreter's */
            if (flow == RSP_BRANCH) work[n++] = (i + 1 + (uint32_t)(int16_t)w) & 1023;
            if (flow == RSP_JUMP) work[n++] = w & 1023;
        }
        r->known[i] = true;
        if (flow == RSP_PLAIN || flow == RSP_COP0) {
            if (i < 1023) work[n++] = i + 1;
        } else if (flow < RSP_COP0) {
            r->known[i + 1] = true;
            if (flow != RSP_JUMP && flow != RSP_RETURN && i + 2 < 1024) work[n++] = i + 2;
        }
    }
}

static bool holds(const vr4300_region *now, const vr4300_region *r)  /* IMEM has all of r's words */
{
    for (unsigned i = 0; i < 1024; ++i) if (r->known[i] && r->word[i] != now->word[i]) return false;
    return true;
}

/* Joined with what IMEM holds beside it, and only that: words of two overlays that are never there together would make
 * a region that never runs. False: out of memory. */
static bool add(vr4300_regions *set, const vr4300_region *now)
{
    vr4300_region *into = malloc(sizeof *into);
    if (!into) return false;
    *into = *now;
    for (vr4300_region **p = &set->list[(RSP_PAGE >> 12) % 1024]; *p;) {
        vr4300_region *r = *p;
        if (r->page != RSP_PAGE || !holds(now, r)) {
            p = &r->next;
            continue;
        }
        for (unsigned i = 0; i < 1024; ++i) into->known[i] |= r->known[i];
        *p = r->next;
        free(r);
        --set->count;
    }
    into->next = set->list[(RSP_PAGE >> 12) % 1024];
    set->list[(RSP_PAGE >> 12) % 1024] = into;
    ++set->count;
    return set->changed = true;
}

/* Interpreted code: the code around it, as IMEM has it now. */
static void record(N64 *n, unsigned at)
{
    rsp_code *c = &n->rsp_code;
    vr4300_regions *set = c->record;
    if (c->seen[at] == c->written) return;
    vr4300_region now = {.page = RSP_PAGE};
    for (unsigned i = 0; i < 1024; ++i) now.word[i] = rsp_word(n, 4 * i);
    /* most often known already: the same task again, with other bytes where there is no code */
    const vr4300_region *r = set->list[(RSP_PAGE >> 12) % 1024];
    while (r && (r->page != RSP_PAGE || !r->known[at] || !holds(&now, r))) r = r->next;
    if (!r) {
        explore(&now, at);
        if (now.known[at]) add(set, &now);                       /* out of memory: not recorded */
        r = &now;
    }
    for (unsigned i = 0; i < 1024; ++i) if (r->known[i]) c->seen[i] = c->written;
    c->seen[at] = c->written;
}

void rsp_code_changed(N64 *n) { ++n->rsp_code.written; }

/* Compared once after each change: many addresses share a region */
static bool imem_holds(N64 *n, uint32_t region)
{
    rsp_code *c = &n->rsp_code;
    const unsigned slot = region % (sizeof c->looked / sizeof *c->looked);
    if (c->looked[slot].written != c->written || c->looked[slot].region != region) {
        c->looked[slot].written = c->written;
        c->looked[slot].region = region;
        c->looked[slot].holds = vr4300_region_matches(&c->program->code, region, n->sp_mem + 0x1000);
    }
    return c->looked[slot].holds;
}

rsp_block rsp_code_at(N64 *n)
{
    rsp_code *c = &n->rsp_code;
    unsigned at = n->rsp.pc >> 2;
    if (c->program && c->at[at].written != c->written) {
        /* most often what was there before: an overlay came and went, or the same task again */
        if (!c->at[at].block || !imem_holds(n, c->at[at].region)) {
            const vr4300_program *p = &c->program->code;
            const uint32_t pc = RSP_PAGE | n->rsp.pc;
            uint32_t i = vr4300_first_entry(p, pc);
            while (i < p->entry_count && p->entry_pc[i] == pc && !imem_holds(n, p->entry_region[i])) ++i;
            const bool found = i < p->entry_count && p->entry_pc[i] == pc;
            c->at[at].region = found ? p->entry_region[i] : UINT32_MAX;
            c->at[at].block = found ? c->program->block[p->entry_region[i]] : NULL;
        }
        c->at[at].written = c->written;
    }
    if (!c->at[at].block && c->record) record(n, at);
    return c->at[at].block;
}
