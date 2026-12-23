#include "vr4300_regions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int vr4300_flow(uint32_t w)
{
    unsigned op = w >> 26, rt = (w >> 16) & 31;
    switch (op) {
    case 0x00:
        switch (w & 63) {
        case 0x08: return VR4300_RETURN;
        case 0x09: return VR4300_CALL_REGISTER;
        case 0x0c: case 0x0d: return VR4300_STOP;                /* SYSCALL, BREAK */
        case 0x01: case 0x05: case 0x0a: case 0x0b: case 0x0e: case 0x15: case 0x28: case 0x29:
        case 0x35: case 0x37: case 0x39: case 0x3d: return VR4300_STOP;  /* reserved */
        default: return VR4300_PLAIN;
        }
    case 0x01: return rt < 4 || (rt >= 16 && rt < 20) ? VR4300_BRANCH : rt >= 8 && rt < 15 && rt != 13 ? VR4300_PLAIN : VR4300_STOP;
    case 0x02: return VR4300_JUMP;
    case 0x03: return VR4300_CALL;
    case 0x04: case 0x05: case 0x06: case 0x07: case 0x14: case 0x15: case 0x16: case 0x17: return VR4300_BRANCH;
    case 0x10: return w == 0x42000018 ? VR4300_STOP : VR4300_PLAIN;  /* ERET */
    case 0x11: return ((w >> 21) & 31) == 8 ? (rt < 4 ? VR4300_BRANCH : VR4300_STOP) : VR4300_PLAIN;
    case 0x12: case 0x13: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
    case 0x32: case 0x33: case 0x36: case 0x3a: case 0x3b: case 0x3e: return VR4300_STOP;  /* reserved, COP2 */
    default: return VR4300_PLAIN;
    }
}

void vr4300_explore(vr4300_region *r, unsigned at)
{
    unsigned work[2048], n = 0;
    bool queued[1024] = {false};
    work[n++] = at;
    queued[at] = true;
    while (n) {
        unsigned i = work[--n], next[2], nexts = 0;
        uint32_t w = r->word[i];
        int flow = vr4300_flow(w);
        if (flow == VR4300_STOP) continue;
        if (flow == VR4300_PLAIN) {
            next[nexts++] = i + 1;
        } else {
            if (i == 1023 || vr4300_flow(r->word[i + 1]) != VR4300_PLAIN) continue;  /* its delay slot: the interpreter's */
            r->known[i + 1] = true;
            if (flow == VR4300_BRANCH) next[nexts++] = i + 1 + (uint32_t)(int16_t)w;
            if (flow == VR4300_JUMP && (((r->page + 4 * i + 4) & 0xf0000000u) | (w & 0x3ffffff) << 2) >> 12 == r->page >> 12)
                next[nexts++] = w & 1023;
            if (flow == VR4300_BRANCH || flow == VR4300_CALL || flow == VR4300_CALL_REGISTER) next[nexts++] = i + 2;
        }
        r->known[i] = true;
        while (nexts) {
            unsigned t = next[--nexts];
            if (t < 1024 && !queued[t]) {
                queued[t] = true;
                work[n++] = t;
            }
        }
    }
}

/* 0: no word in common; 1: some, all the same; -1: one differs */
static int compare(const vr4300_region *a, const vr4300_region *b)
{
    int common = 0;
    for (unsigned i = 0; i < 1024; ++i) {
        if (!a->known[i] || !b->known[i]) continue;
        if (a->word[i] != b->word[i]) return -1;
        common = 1;
    }
    return common;
}

bool vr4300_regions_add(vr4300_regions *set, const vr4300_region *region)
{
    vr4300_region **list = &set->list[(region->page >> 12) % 1024], *into = NULL;
    for (vr4300_region **p = list; *p;) {
        vr4300_region *r = *p;
        if (r->page != region->page || compare(r, into ? into : region) != 1) {
            p = &r->next;
            continue;
        }
        const vr4300_region *from = into ? r : region;
        vr4300_region *to = into ? into : r;
        for (unsigned i = 0; i < 1024; ++i) {
            if (!from->known[i] || to->known[i]) continue;
            to->known[i] = true;
            to->word[i] = from->word[i];
            set->changed = true;
        }
        if (into) {                                              /* it joins two */
            *p = r->next;
            free(r);
            --set->count;
            set->changed = true;
        } else {
            into = r;
            p = &r->next;
        }
    }
    if (into) return true;
    into = malloc(sizeof *into);
    if (!into) return false;
    *into = *region;
    into->next = *list;
    *list = into;
    ++set->count;
    set->changed = true;
    return true;
}

bool vr4300_regions_load(vr4300_regions *set, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    bool ok = true;
    static vr4300_region r;
    char tag[8];
    while (ok && fscanf(f, "%7s", tag) == 1) {
        memset(&r, 0, sizeof r);
        unsigned page = 0, at, words = 0;
        ok = !strcmp(tag, "CODE") && fscanf(f, "%x", &page) == 1 && !(page & 0xfff);
        r.page = page;
        while (ok && fscanf(f, " %u:", &at) == 1) {              /* a run: its first word, then hex words up to a '.' */
            unsigned w;
            while (at < 1024 && fscanf(f, "%8x", &w) == 1) {
                r.known[at] = true;
                r.word[at++] = w;
                ++words;
            }
            ok = fgetc(f) == '.';
        }
        ok = ok && words && vr4300_regions_add(set, &r);
    }
    fclose(f);
    return ok;
}

bool vr4300_regions_save(const vr4300_regions *set, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    for (unsigned l = 0; l < 1024; ++l) {
        for (const vr4300_region *r = set->list[l]; r; r = r->next) {
            fprintf(f, "CODE %08X", (unsigned)r->page);
            for (unsigned i = 0; i < 1024; ++i) {
                if (!r->known[i]) continue;
                if (!i || !r->known[i - 1]) fprintf(f, " %u:", i);
                fprintf(f, "%08X", (unsigned)r->word[i]);
                if (i == 1023 || !r->known[i + 1]) fprintf(f, ".");
            }
            fprintf(f, "\n");
        }
    }
    bool ok = !ferror(f);
    return !fclose(f) && ok;
}

void vr4300_regions_free(vr4300_regions *set)
{
    for (unsigned l = 0; l < 1024; ++l) {
        while (set->list[l]) {
            vr4300_region *r = set->list[l];
            set->list[l] = r->next;
            free(r);
        }
    }
    memset(set, 0, sizeof *set);
}
