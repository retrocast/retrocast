/* The RSP's microcode recompiled in the browser, while the game runs. The interpreter records the code it runs
 * (rsp_code.c); from time to time rsp_web.js makes a WebAssembly module of it, a function per region, and the program is
 * replaced. A function does what the desktop recompiler's does (recomp/rsp_recomp.c): the instructions' bodies are this
 * program's own compiled functions (rsp_kinds.c and the parts below), copied and joined by rsp_web.js. */
#include "rsp_web.h"

#include <emscripten.h>
#include <stdlib.h>
#include <string.h>

#include "rsp_block.h"

/* -- what is not an instruction's own: rsp_web.js names them by their place in PARTS ------------------------------- */

static uint32_t pay(N64 *n, rsp_timed *t, uint32_t start, uint32_t count, uint64_t until)  /* 1: left */
{
    rsp *s = &n->rsp;
    if (__builtin_expect(t->in != s->at + 1, 0)) rsp_time_block(n, t, start, count);
    if (__builtin_expect(s->clock + t->before >= until, 0)) {
        s->pc = start;
        s->next = (start + 4) & 0xffc;
        return 1;
    }
    s->clock += t->cycles;
    s->at = t->out;
    n->rsp_code.ran += count;
    return 0;
}
static void turn(N64 *n, rsp_timed *t, uint32_t odd) { rsp *s = &n->rsp; RSP_TURN(odd); }
static void leave(N64 *n, uint32_t to) { n->rsp.pc = to; n->rsp.next = (to + 4) & 0xffc; }
static void set_link(N64 *n, uint32_t r, uint32_t to) { n->rsp.r[r] = to; }
static uint32_t jump(N64 *n, uint32_t r) { return n->rsp.r[r] & 0xffc; }
static uint32_t halted(N64 *n) { return n->sp_status & 1; }
static void cop0_write(N64 *n, uint32_t rd, uint32_t rt) { n64_rsp_cop0_write(n, rd, n->rsp.r[rt]); }
static void cop0_read(N64 *n, uint32_t rd, uint32_t rt) { uint32_t v = n64_rsp_cop0_read(n, rd); if (rt) n->rsp.r[rt] = v; }
static uint32_t taken(N64 *n, uint32_t op) { return rsp_taken(&n->rsp, op); }
static uint32_t at(N64 *n) { return n->rsp.pc >> 2 & 1023; }

typedef void (*part)(void);
static const part PARTS[] = {(part)pay, (part)turn, (part)leave, (part)set_link, (part)jump, (part)halted, (part)cop0_write, (part)cop0_read,
    (part)n64_rsp_break, (part)taken, (part)at, (part)rsp_time_block, (part)rsp_time_turned};

/* -- the program ---------------------------------------------------------------------------------------------------- */

_Static_assert(sizeof(rsp_shape) == 7168 && sizeof(rsp_timed) == 20, "rsp_web.js has these sizes");

enum { SETTLED = 30, LONGEST = 300 };  /* fields without new code before a module is made; and with, at most */
enum { MOST_REGIONS = 64 };         /* shortcut: beyond, nothing more is compiled (games: 18 at most; n64-systemtest: 379) */

typedef struct module {             /* one program, its tables in one allocation */
    rsp_program program;
    uint32_t regions;
    rsp_shape *shape;
    rsp_timed *time;                /* 1024 a region */
    rsp_block *block;
} module;

static vr4300_regions seen;
static module *now, *next;
static N64 *machine;
static bool fresh;                  /* code was seen that `now` and `next` lack */
static unsigned quiet, waited, id;

static void drop(module *m)
{
    if (!m) return;
    rsp_time_forget();
    free(m->shape);
    free(m->time);
    free(m->block);
    free((void *)m->program.code.entry_pc);
    free((void *)m->program.code.entry_region);
    free((void *)m->program.code.region_run);
    free((void *)m->program.code.run);
    free((void *)m->program.code.word);
    free(m);
}

static module *build(void)
{
    module *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    const vr4300_region *list = seen.list[(RSP_PAGE >> 12) % 1024];
    for (const vr4300_region *r = list; r; r = r->next) m->regions++;
    const size_t most = m->regions * 1024u;
    uint32_t *entry_pc = malloc(most * 4), *entry_region = malloc(most * 4), *region_run = malloc((m->regions + 1) * 4), *word = malloc(most * 4);
    vr4300_run_of_words *run = malloc(most * sizeof *run);
    m->shape = malloc(m->regions * sizeof *m->shape);
    m->time = calloc(most, sizeof *m->time);
    m->block = calloc(m->regions, sizeof *m->block);
    m->program = (rsp_program){{0, entry_pc, entry_region, region_run, run, word, NULL}, m->block};
    if (!entry_pc || !entry_region || !region_run || !word || !run || !m->shape || !m->time || !m->block) return drop(m), NULL;
    uint32_t runs = 0, words = 0, k = 0;
    for (const vr4300_region *r = list; r; r = r->next, k++) {
        rsp_shape_of(&m->shape[k], r);
        region_run[k] = runs;
        for (unsigned i = 0; i < 1024; i++) {
            if (!r->known[i]) continue;
            if (!i || !r->known[i - 1]) run[runs++] = (vr4300_run_of_words){(uint16_t)i, 0, words};
            run[runs - 1].count++;
            uint8_t *bytes = (uint8_t *)&word[words++];             /* as IMEM has them */
            for (unsigned b = 0; b < 4; b++) bytes[b] = (uint8_t)(r->word[i] >> (24 - 8 * b));
        }
    }
    region_run[k] = runs;
    for (unsigned i = 0; i < 1024; i++)
        for (k = 0; k < m->regions; k++)
            if (m->shape[k].count[i]) entry_pc[m->program.code.entry_count] = RSP_PAGE | i * 4, entry_region[m->program.code.entry_count++] = k;
    return m;
}

EM_JS_DEPS(rsp_web, "$wasmTable");  /* for rsp_web.js */
EM_JS(void, compile, (unsigned id, unsigned regions, const rsp_shape *shape, rsp_timed *time, const void *parts, N64 *n, const uint32_t *zero), {
    Module.rsp.compile(id, regions, shape, time, parts, n, zero);
})

EMSCRIPTEN_KEEPALIVE uintptr_t rsp_web_kind(uint32_t op) { return (uintptr_t)rsp_kind_of(op); }

void rsp_web_open(N64 *n)
{
    drop(next);
    drop(now);
    now = next = NULL;
    vr4300_regions_free(&seen);
    memset(&seen, 0, sizeof seen);
    machine = n;
    fresh = false;
    quiet = waited = 0;
    ++id;                                                        /* a module on its way: no longer wanted */
    n->rsp_code.record = &seen;
    rsp_code_changed(n);
}

/* From rsp_web.js, so between two fields: the module's functions are in the table from `first` on; 0: it failed. False: not wanted. */
EMSCRIPTEN_KEEPALIVE bool rsp_web_ready(unsigned which, uintptr_t first)
{
    if (!next || which != id) return false;
    module *m = next;
    next = NULL;
    if (!first) return drop(m), false;
    for (uint32_t k = 0; k < m->regions; k++) m->block[k] = (rsp_block)(first + k);
    memset(machine->rsp_code.at, 0, sizeof machine->rsp_code.at);
    machine->rsp_code.program = &m->program;
    rsp_code_changed(machine);
    drop(now);
    now = m;
    return true;
}

void rsp_web_field(void)
{
    if (seen.changed) seen.changed = false, fresh = true, quiet = 0;
    if (seen.count > MOST_REGIONS) {
        machine->rsp_code.record = NULL;
        return;
    }
    if (!fresh || next || (++waited < LONGEST && ++quiet < SETTLED)) return;
    fresh = false;
    quiet = waited = 0;
    if ((next = build())) compile(++id, next->regions, next->shape, next->time, PARTS, machine, &machine->rsp.r[0]);
}
