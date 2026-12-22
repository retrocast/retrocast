#include "rsp_code.h"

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

/* Interpreted code: the code around it, as IMEM has it now. */
static void record(N64 *n, unsigned at)
{
    rsp_code *c = &n->rsp_code;
    vr4300_regions *set = n->cpu.code->record;
    if (c->seen[at] == c->written) return;
    vr4300_region now = {.page = RSP_PAGE};
    for (unsigned i = 0; i < 1024; ++i) now.word[i] = rsp_word(n, 4 * i);
    /* most often known already: the same task again, with other bytes where there is no code */
    const vr4300_region *r = set->list[(RSP_PAGE >> 12) % 1024];
    for (; r; r = r->next) {
        if (r->page != RSP_PAGE || !r->known[at]) continue;
        unsigned i = 0;
        while (i < 1024 && (!r->known[i] || r->word[i] == now.word[i])) ++i;
        if (i == 1024) break;
    }
    if (!r) {
        explore(&now, at);
        if (now.known[at]) vr4300_regions_add(set, &now);        /* out of memory: not recorded */
        r = &now;
    }
    for (unsigned i = 0; i < 1024; ++i) if (r->known[i]) c->seen[i] = c->written;
    c->seen[at] = c->written;
}

void rsp_code_changed(N64 *n) { ++n->rsp_code.written; }

rsp_block rsp_code_at(N64 *n)
{
    rsp_code *c = &n->rsp_code;
    const uint8_t *imem = n->sp_mem + 0x1000;
    unsigned at = n->rsp.pc >> 2;
    if (c->program && c->at[at].written != c->written) {
        /* most often what was there before: an overlay came and went, or the same task again */
        if (!c->at[at].block || !vr4300_region_matches(&c->program->code, c->at[at].region, imem)) {
            c->at[at].region = vr4300_region_at(&c->program->code, RSP_PAGE | n->rsp.pc, imem);
            c->at[at].block = c->at[at].region != UINT32_MAX ? c->program->block[c->at[at].region] : NULL;
        }
        c->at[at].written = c->written;
    }
    if (!c->at[at].block && n->cpu.code && n->cpu.code->record) record(n, at);
    return c->at[at].block;
}
