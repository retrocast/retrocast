/* The VR4300 recompiler's emitter (vr4300_recomp.h). Each region becomes a
 * C function with a label per instruction: straight stretches end at a
 * branch (with its delay slot), at a branch's target, or before an
 * instruction left to the interpreter. The instruction bodies are the
 * interpreter's (vr4300_ops.h), with the word a constant. */
#include "vr4300_recomp.h"
#include "vr4300.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Longer stretches rarely fit before the next event (the RSP's slice is 128 cycles). */
enum { MOST_CYCLES = 64 };

typedef struct {
    const vr4300_region *r;
    bool runs[1024];       /* reached other than as a delay slot */
    bool head[1024];       /* a stretch starts here */
    unsigned count[1024];  /* instructions from here to the stretch's end */
    unsigned time[1024];   /* their cycles, but the FPU's and MULT's and DIV's */
    unsigned most[1024];   /* all their cycles, at most */
} Code;

/* The interpreter's: COP0, CACHE, the traps, LL and SC, rare arithmetic with overflow */
static bool interpreted(uint32_t w)
{
    unsigned f = w & 63;
    switch (w >> 26) {
    case 0x00: return (f >= 0x30 && f <= 0x36) || f == 0x22 || f == 0x2c || f == 0x2e;
    case 0x01: return ((w >> 16) & 31) >= 8 && ((w >> 16) & 31) < 16;
    case 0x10: case 0x18: case 0x2f: case 0x30: case 0x34: case 0x38: case 0x3c: return true;
    default: return false;
    }
}

/* Word i is the interpreter's: those, and its idle loops */
static bool left_out(const vr4300_region *r, unsigned i)
{
    return interpreted(r->word[i]) || vr4300_to_itself(r->word[i], r->page + 4 * i);
}

static unsigned cycles(uint32_t w)
{
    unsigned f = w & 63;
    if (w >> 26 == 0) return f == 0x18 || f == 0x19 ? 5 : f == 0x1a || f == 0x1b ? 37 : f == 0x1c || f == 0x1d ? 8 : f == 0x1e || f == 0x1f ? 69 : 1;
    if (w >> 26 == 0x11 && ((w >> 21) & 31) >= 16) return f == 3 || f == 4 ? 58 : 8;
    return 1;
}

static bool likely(uint32_t w)
{
    unsigned op = w >> 26;
    return op >= 0x14 || ((op == 0x01 || op == 0x11) && (w >> 17) & 1);
}

static bool branches(uint32_t w) { return vr4300_flow(w) != VR4300_PLAIN; }

static long target(const vr4300_region *r, unsigned i)  /* a word of this page, or -1 */
{
    uint32_t w = r->word[i];
    long t = -1;
    if (vr4300_flow(w) == VR4300_BRANCH) t = (long)i + 1 + (int16_t)w;
    else if (vr4300_flow(w) == VR4300_JUMP && (((r->page + 4 * i + 4) & 0xf0000000u) | (w & 0x3ffffff) << 2) >> 12 == r->page >> 12) t = w & 1023;
    return t >= 0 && t < 1024 && r->known[t] ? t : -1;
}

static void analyse(Code *k, const vr4300_region *r)
{
    memset(k, 0, sizeof *k);
    k->r = r;
    for (unsigned i = 0; i < 1024; ++i) {
        long t = r->known[i] ? target(r, i) : -1;
        if (t >= 0) k->head[t] = k->runs[t] = true;
    }
    for (unsigned i = 0; i < 1024; ++i) {
        if (!r->known[i]) continue;
        bool slot = i && r->known[i - 1] && k->runs[i - 1] && branches(r->word[i - 1]);
        if (!slot) k->runs[i] = true;
        if (!i || !r->known[i - 1] || !k->runs[i - 1] || left_out(r, i - 1) ||
            (i > 1 && r->known[i - 2] && k->runs[i - 2] && branches(r->word[i - 2]) && !left_out(r, i - 2))) k->head[i] = true;
        if (branches(r->word[i]) && (i == 1023 || !r->known[i + 1])) k->runs[i] = false;  /* a slot that is a branch itself */
    }
    for (unsigned i = 0; i < 1024; i += 8) if (k->runs[i]) k->head[i] = true;  /* a line of the code cache each */
    for (unsigned i = 0; i < 1024; ++i) {                        /* cut the long stretches */
        unsigned most = 0;
        for (unsigned j = i; j < 1024 && k->runs[j] && !left_out(r, j) && (j == i || !k->head[j]); ++j) {
            most += cycles(r->word[j]) + (branches(r->word[j]) ? cycles(r->word[j + 1]) : 0);
            if (j > i && k->head[i] && most > MOST_CYCLES) {
                k->head[j] = true;
                break;
            }
            if (branches(r->word[j])) break;
        }
    }
    for (int i = 1023; i >= 0; --i) {
        if (!k->runs[i] || left_out(r, i)) continue;
        bool branch = branches(r->word[i]);
        k->count[i] = 1 + branch;
        k->time[i] = 1 + branch;
        k->most[i] = cycles(r->word[i]) + (branch ? cycles(r->word[i + 1]) : 0);
        if (branch || i == 1023 || !k->count[i + 1] || k->head[i + 1]) continue;
        k->count[i] += k->count[i + 1];
        const unsigned wait = vr4300_waits(r->word[i + 1], vr4300_leaves(r->word[i]));
        k->time[i] += wait + k->time[i + 1];
        k->most[i] += wait + k->most[i + 1];
    }
}

/* One instruction that does not branch. `leave`: how to stop before it; more:
 * the cycles the stretch may still take beyond `time`. */
static void plain(Buf *o, uint32_t w, uint32_t pc, bool slot, unsigned left, unsigned time, unsigned more, const char *leave)
{
    static const struct { uint8_t size, sign; } loads[8] = {{1, 1}, {2, 1}, {0, 0}, {4, 1}, {1, 0}, {2, 0}, {0, 0}, {4, 0}};
    unsigned op = w >> 26, rs = (w >> 21) & 31;
    if (interpreted(w)) {
        bprintf(o, "%s;\n", leave);
        return;
    }
    switch (op) {
    case 0x00:
        if ((w & 63) == 0x20) bprintf(o, "ADD_CHECKED(0x%08X, VR_RT, %s);\n", (unsigned)w, leave);
        else if (w) bprintf(o, "vr4300_special(c, 0x%08X); c->r[0] = 0;\n", (unsigned)w);
        else bprintf(o, ";\n");
        break;
    case 0x08: bprintf(o, "ADD_CHECKED(0x%08X, VR_IMM, %s);\n", (unsigned)w, leave); break;
    case 0x20: case 0x21: case 0x23: case 0x24: case 0x25: case 0x27:
        bprintf(o, "LOAD(0x%08X, %u, %u, %u, %s);\n", (unsigned)w, loads[op & 7].size, loads[op & 7].sign, more, leave);
        break;
    case 0x37: bprintf(o, "LOAD(0x%08X, 8, 0, %u, %s);\n", (unsigned)w, more, leave); break;
    case 0x28: case 0x29: case 0x2b: case 0x3f:
        bprintf(o, "STORE(0x%08X, %u, %u, %s);\n", (unsigned)w, op == 0x3f ? 8 : 1 << (op & 3) >> (op == 0x2b), more, leave);
        break;
    case 0x31: case 0x35: bprintf(o, "LOAD_FPU(0x%08X, %d, %u, %s);\n", (unsigned)w, op == 0x31 ? 4 : 8, more, leave); break;
    case 0x39: case 0x3d: bprintf(o, "STORE_FPU(0x%08X, %d, %u, %s);\n", (unsigned)w, op == 0x39 ? 4 : 8, more, leave); break;
    case 0x1a: case 0x1b: case 0x22: case 0x26:
        bprintf(o, "LEFT_RIGHT(0x%08X, %d, 0, %u, %s);\n", (unsigned)w, op < 0x20 ? 8 : 4, more, leave);
        break;
    case 0x2a: case 0x2c: case 0x2d: case 0x2e:
        bprintf(o, "LEFT_RIGHT(0x%08X, %d, 1, %u, %s);\n", (unsigned)w, op == 0x2c || op == 0x2d ? 8 : 4, more, leave);
        break;
    case 0x11:
        if (rs == 0 || rs == 1 || rs == 4 || rs == 5) bprintf(o, "MOVE_FPU(0x%08X, %s);\n", (unsigned)w, leave);
        else bprintf(o, "FPU(0x%08X, 0x%08X, %d, %u, %u, %s);\n", (unsigned)w, (unsigned)pc, slot, left - 1, time - 1, leave);
        break;
    default: bprintf(o, "vr4300_execute(c, 0x%08X);\n", (unsigned)w); break;
    }
}

/* Go on at a known address, after the instruction `last`: inside this function, or back to the dispatcher. */
static void go(Buf *o, const Code *k, uint32_t pc, uint32_t last)
{
    unsigned i = (pc >> 2) & 1023;
    if (pc >> 12 == k->r->page >> 12 && k->head[i] && k->count[i]) bprintf(o, "{ pending = %u; goto l_%u; }\n", vr4300_leaves(last), i);
    else bprintf(o, "LEAVE(PC(0x%08X), 0, 0, %u, false);\n", (unsigned)pc, vr4300_leaves(last));
}

static void branch(Buf *o, const Code *k, unsigned i)
{
    uint32_t w = k->r->word[i], slot = k->r->word[i + 1], pc = k->r->page + 4 * i;
    int flow = vr4300_flow(w);
    char leave[128];
    bprintf(o, "    {\n");
    if (flow == VR4300_BRANCH) {
        uint32_t to = pc + 4 + ((uint32_t)(int32_t)(int16_t)w << 2);
        if (w >> 26 == 0x11) {
            bprintf(o, "        USABLE(LEAVE(PC(0x%08X), %u, %u, 0, true));\n        c->fcr31 &= ~0x3f000u;\n", (unsigned)pc, k->count[i], k->time[i]);
            bprintf(o, "        const bool taken = %s(c->fcr31 >> 23 & 1);\n", (w >> 16) & 1 ? "" : "!");
        } else {
            bprintf(o, "        const bool taken = vr4300_taken(c->r[%u], c->r[%u], 0x%08X);\n", (unsigned)(w >> 21) & 31,
                    w >> 26 == 1 ? 0 : (unsigned)(w >> 16) & 31, (unsigned)w);
        }
        if (w >> 26 == 1 && (w >> 20) & 1) bprintf(o, "        c->r[31] = PC(0x%08X);\n", (unsigned)pc + 8);
        if (likely(w)) {
            bprintf(o, "        if (!taken) {\n            --c->steps;\n            ");
            go(o, k, pc + 8, 0);
            bprintf(o, "        }\n");
        }
        snprintf(leave, sizeof leave, "LEAVE_SLOT(0x%08X, taken ? PC(0x%08X) : PC(0x%08X))", (unsigned)pc + 4, (unsigned)to, (unsigned)pc + 8);
        bprintf(o, "        ");
        plain(o, slot, pc + 4, true, 1, 1, 0, leave);
        if (!interpreted(slot)) {
            bprintf(o, likely(w) ? "        " : "        if (taken) ");
            go(o, k, to, slot);
            if (!likely(w)) {
                bprintf(o, "        ");
                go(o, k, pc + 8, slot);
            }
        }
    } else {
        bool known = flow == VR4300_JUMP || flow == VR4300_CALL;
        uint32_t to = ((pc + 4) & 0xf0000000u) | (w & 0x3ffffff) << 2;
        if (known) {
            snprintf(leave, sizeof leave, "LEAVE_SLOT(0x%08X, PC(0x%08X))", (unsigned)pc + 4, (unsigned)to);
        } else {
            bprintf(o, "        const uint64_t to = c->r[%u];\n", (unsigned)(w >> 21) & 31);
            snprintf(leave, sizeof leave, "LEAVE_SLOT(0x%08X, to)", (unsigned)pc + 4);
        }
        if (flow == VR4300_CALL) bprintf(o, "        c->r[31] = PC(0x%08X);\n", (unsigned)pc + 8);
        if (flow == VR4300_CALL_REGISTER && (w >> 11) & 31) bprintf(o, "        c->r[%u] = PC(0x%08X);\n", (unsigned)(w >> 11) & 31, (unsigned)pc + 8);
        bprintf(o, "        ");
        plain(o, slot, pc + 4, true, 1, 1, 0, leave);
        if (!interpreted(slot)) {
            bprintf(o, "        ");
            if (known) go(o, k, to, slot);
            else bprintf(o, "LEAVE(to, 0, 0, %u, false);\n", vr4300_leaves(slot));
        }
    }
    bprintf(o, "    }\n");
}

static void function(Buf *o, const Code *k, const char *name)
{
    const vr4300_region *r = k->r;
    unsigned first = 0, last = 0;
    bool any = false;
    for (unsigned i = 0; i < 1024; ++i) {
        if (!k->count[i]) continue;
        if (!any) first = i;
        last = i;
        any = true;
    }
    bprintf(o, "bool %s(vr4300 *c, uint32_t page)\n{\n", name);
    if (!any) {
        bprintf(o, "    (void)c;\n    (void)page;\n    return true;\n}\n\n");
        return;
    }
    /* entering in the middle of a stretch: what is left of it */
    bprintf(o, "    static const uint8_t left[%u][3] = {", last - first + 1);
    for (unsigned i = first; i <= last; ++i) bprintf(o, "%s{%u,%u,%u},", (i - first) % 12 ? "" : "\n        ", k->count[i], k->time[i], k->most[i]);
    bprintf(o, "\n    };\n    const unsigned at = ((uint32_t)c->pc >> 2 & 1023) - %u;\n", first);
    bprintf(o, "    const uint32_t written = c->written[page];\n    if (at >= %u || (!CACHED(c->pc) && !vr4300_code_miss(c, (uint32_t)c->pc, page, left[at][2] + 1)) ||\n        !CACHED(c->pc + 4 * left[at][0] - 4)) return true;\n", last - first + 1);
    bprintf(o, "    unsigned pending = c->pending;\n    const unsigned wait = ENTRY_WAIT;\n");
    bprintf(o, "    if (c->cycles + wait + left[at][2] > c->until) return true;\n");
    bprintf(o, "    c->cycles += left[at][1] + wait;\n    c->steps += left[at][0];\n    switch (at + %u) {\n", first);
    for (unsigned i = first; i <= last; ++i) if (k->count[i]) bprintf(o, "    case %u: goto i_%u;\n", i, i);
    bprintf(o, "    default: return true;\n    }\n");
    for (unsigned i = first; i <= last; ++i) {
        uint32_t w = r->word[i], pc = r->page + 4 * i;
        if (!k->count[i]) continue;
        if (k->head[i]) bprintf(o, "l_%u: __attribute__((unused));\n    PAY(0x%08X, 0x%08X, %u, %u, %u);\n", i, (unsigned)pc, (unsigned)w, k->count[i], k->time[i], k->most[i]);
        bprintf(o, "i_%u: /* %08X */\n", i, (unsigned)w);
        if (branches(w)) {
            branch(o, k, i);
            continue;
        }
        char leave[64];
        snprintf(leave, sizeof leave, "LEAVE(PC(0x%08X), %u, %u, 0, true)", (unsigned)pc, k->count[i], k->time[i]);
        bprintf(o, "    ");
        plain(o, w, pc, false, k->count[i], k->time[i], k->most[i] - k->time[i], leave);
        if (k->count[i] == 1) {
            bprintf(o, "    ");
            go(o, k, pc + 4, w);
        }
    }
    bprintf(o, "}\n\n");
}

static void region_function(Buf *o, const vr4300_region *r, const char *name, bool entry[1024])
{
    static Code k;
    analyse(&k, r);
    function(o, &k, name);
    for (unsigned i = 0; i < 1024; ++i) entry[i] = k.count[i] != 0;
}
const vr4300_emitter vr4300_recomp = {"vr4300_block", "vr4300 *c, uint32_t page", region_function};

typedef struct { uint32_t pc, region; } Entry;

static int by_pc(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    return x->pc != y->pc ? (x->pc > y->pc) - (x->pc < y->pc) : (x->region > y->region) - (x->region < y->region);
}

static int by_page(const void *a, const void *b)
{
    const vr4300_region *x = *(vr4300_region *const *)a, *y = *(vr4300_region *const *)b;
    if (x->page != y->page) return x->page < y->page ? -1 : 1;
    int k = memcmp(x->known, y->known, sizeof x->known);
    return k ? k : memcmp(x->word, y->word, sizeof x->word);
}

int vr4300_recomp_emit(Buf *o, Buf parts[RECOMP_PARTS], const vr4300_emitter *e, const char *name, const vr4300_regions *set, long *instructions)
{
    const vr4300_region **all = malloc((set->count + 1) * sizeof *all);
    Entry *entries = NULL;
    size_t entry_count = 0, entry_cap = 0;
    if (!all) return -1;
    unsigned n = 0;
    for (unsigned l = 0; l < 1024; ++l) for (const vr4300_region *r = set->list[l]; r; r = r->next) all[n++] = r;
    qsort(all, n, sizeof *all, by_page);
    Buf runs = {0}, words = {0}, names = {0}, firsts = {0};
    unsigned run_count = 0, word_count = 0, same = 0;
    for (unsigned a = 0; a < n; ++a) {
        const vr4300_region *r = all[a];
        char fn[64];
        bool entry[1024];
        same = a && all[a - 1]->page == r->page ? same + 1 : 0;
        snprintf(fn, sizeof fn, "%s_%08X_%u", name, (unsigned)r->page, same);
        e->function(&parts[((r->page >> 12) + same) % RECOMP_PARTS], r, fn, entry);
        bprintf(o, "bool %s(%s);\n", fn, e->arguments);
        bprintf(&names, "    %s,\n", fn);
        bprintf(&firsts, "%u,%s", run_count, a % 16 == 15 ? "\n" : "");
        for (unsigned i = 0; i < 1024; ++i) {
            if (!r->known[i]) continue;
            if (!i || !r->known[i - 1]) {
                unsigned end = i;
                while (end < 1024 && r->known[end]) ++end;
                bprintf(&runs, "{%u,%u,%u},%s", i, end - i, word_count, ++run_count % 8 ? "" : "\n");
            }
            bprintf(&words, "BE(0x%08X),%s", (unsigned)r->word[i], ++word_count % 8 ? "" : "\n");
            if (!entry[i]) continue;
            if (entry_count == entry_cap) {
                Entry *more = realloc(entries, (entry_cap = entry_cap * 2 + 1024) * sizeof *more);
                if (!more) return -1;
                entries = more;
            }
            entries[entry_count++] = (Entry){r->page + 4 * i, a};
        }
    }
    if (entry_count) qsort(entries, entry_count, sizeof *entries, by_pc);
    bprintf(o, "\nstatic const %s %s_block[] = {\n%s    NULL\n};\n", e->block, name, n ? names.s : "");
    bprintf(o, "static const uint32_t %s_region_run[] = {\n%s%u\n};\n", name, n ? firsts.s : "", run_count);
    bprintf(o, "static const vr4300_run_of_words %s_run[] = {\n%s{0,0,0}\n};\n", name, n ? runs.s : "");
    bprintf(o, "static const uint32_t %s_word[] = {\n%s0\n};\nstatic const uint32_t %s_entry_pc[] = {\n", name, n ? words.s : "", name);
    for (size_t i = 0; i < entry_count; ++i) bprintf(o, "0x%08X,%s", (unsigned)entries[i].pc, i % 8 == 7 ? "\n" : "");
    bprintf(o, "0\n};\nstatic const uint32_t %s_entry_region[] = {\n", name);
    for (size_t i = 0; i < entry_count; ++i) bprintf(o, "%u,%s", (unsigned)entries[i].region, i % 16 == 15 ? "\n" : "");
    bprintf(o, "0\n};\n#define TABLES %u, %s_entry_pc, %s_entry_region, %s_region_run, %s_run, %s_word\n", (unsigned)entry_count, name, name, name, name, name);
    *instructions = (long)entry_count;
    free(all), free(entries), free(runs.s), free(words.s), free(names.s), free(firsts.s);
    return 0;
}
