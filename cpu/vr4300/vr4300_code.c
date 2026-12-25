#include "vr4300_code.h"

#include <stdlib.h>
#include <string.h>

#include "vr4300_ops.h"

vr4300_code *vr4300_code_new(const vr4300_program *program, bool record)
{
    vr4300_code *code = calloc(1, sizeof *code);
    if (!code) return NULL;
    code->program = program;
    if (record) {
        code->record = calloc(1, sizeof *code->record);
        code->seen = calloc(VR4300_RAM / 4, sizeof *code->seen);
        if (!code->record || !code->seen) {
            vr4300_code_free(code);
            return NULL;
        }
    }
    return code;
}

void vr4300_code_free(vr4300_code *code)
{
    if (!code) return;
    if (code->record) vr4300_regions_free(code->record);
    free(code->record);
    free(code->seen);
    free(code);
}

bool vr4300_region_matches(const vr4300_program *p, uint32_t region, const uint8_t *page)
{
    for (uint32_t i = p->region_run[region]; i < p->region_run[region + 1]; ++i)
        if (memcmp(page + p->run[i].at * 4, p->word + p->run[i].from, p->run[i].count * 4)) return false;
    return true;
}

uint32_t vr4300_first_entry(const vr4300_program *p, uint32_t pc)
{
    uint32_t low = 0, high = p->entry_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (p->entry_pc[middle] < pc) low = middle + 1;
        else high = middle;
    }
    return low;
}

uint32_t vr4300_region_at(const vr4300_program *p, uint32_t pc, const uint8_t *page)
{
    for (uint32_t low = vr4300_first_entry(p, pc); low < p->entry_count && p->entry_pc[low] == pc; ++low)
        if (vr4300_region_matches(p, p->entry_region[low], page)) return p->entry_region[low];
    return UINT32_MAX;
}

/* Interpreted code: the code around it, as RAM has it now. */
static void record(vr4300 *c, uint32_t pc, uint32_t physical)
{
    vr4300_code *code = c->code;
    uint32_t page = physical >> 12, stamp = c->written[page] + 1;
    uint32_t *seen = &code->seen[page << 10];
    if (seen[(pc >> 2) & 1023] == stamp) return;
    vr4300_region r = {.page = pc & ~0xfffu};
    for (unsigned i = 0; i < 1024; ++i) r.word[i] = (uint32_t)vr4300_be_read(c->bus.ram + (page << 12) + 4 * i, 4);
    vr4300_explore(&r, (pc >> 2) & 1023);
    seen[(pc >> 2) & 1023] = stamp;
    for (unsigned i = 0; i < 1024; ++i) if (r.known[i]) seen[i] = stamp;
    if (r.known[(pc >> 2) & 1023]) vr4300_regions_add(code->record, &r);  /* out of memory: not recorded */
}

vr4300_block vr4300_code_at(vr4300 *c, uint32_t *page)
{
    vr4300_code *code = c->code;
    uint32_t physical, pc = (uint32_t)c->pc;
    bool cached = true;
    if (!vr4300_direct(c) || !vr4300_k0_cached(c)) return NULL;  /* blocks take kseg0 for cached */
    if (!vr4300_kseg0(c->pc, 4, &physical) && ((pc & 3) || !vr4300_probe(c, c->pc, &physical, &cached))) return NULL;
    if (!cached || physical >= VR4300_RAM) return NULL;
    *page = physical >> 12;
    uint32_t written = c->written[*page];
    unsigned slot = (pc >> 2) % VR4300_CODE_CACHE;
    if (code->cache[slot].pc != pc || code->cache[slot].page != *page || code->cache[slot].written != written) {
        code->cache[slot].pc = pc;
        code->cache[slot].page = *page;
        code->cache[slot].written = written;
        uint32_t region = code->program ? vr4300_region_at(code->program, pc, c->bus.ram + (*page << 12)) : UINT32_MAX;
        code->cache[slot].block = region != UINT32_MAX ? code->program->block[region] : NULL;
    }
    if (!code->cache[slot].block && code->record) record(c, pc, physical);
    return code->cache[slot].block;
}
