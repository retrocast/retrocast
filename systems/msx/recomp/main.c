/* msxrecomp ROM -o OUT.c [--misses TRACE]... [--no-rom]
 *
 * Recompiles the reachable Z80 instructions of an MSX cartridge into C
 * basic blocks, as smsrecomp does for the Master System. An instruction is
 * keyed by its address and the 8 KB ROM bank under it (msx_code_bank), so
 * the same bank seen at another address, a bank switch or a slot change
 * never runs the wrong code; the BIOS and RAM stay in the interpreter. An
 * instruction's bytes must sit in one 8 KB window. A block runs instruction
 * after instruction and returns to the runtime at MSX_STOP or when the bank
 * under the next instruction is not its own; every instruction is also an
 * entry point (a switch at the top), and a block chains to the next one
 * when that is known here. Operand bytes and addresses are baked in as
 * constants; every bus cycle still happens.
 *
 * Entry points: the cartridge header's INIT address, "MISS $PC bank B"
 * lines from msx_headless --misses (a play trace or the user's
 * NAME.misses), and the targets and fallthrough of what they reach; one in
 * another window is taken in the bank the cartridge maps there at power-on.
 * DD CB / FD CB instructions and the DD/FD opcodes that run as base ones
 * stay in the interpreter.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "msx.h"
#include "template.h"
#include "z80.h"

#define MAX_BLOCK 256

typedef struct { uint16_t pc; unsigned bank; } At;
typedef struct {
    unsigned bank;
    uint16_t pc, next, target;      /* target: a constant jump target, else $FFFF */
    uint8_t jump;
    unsigned block;                 /* the block it is in */
} Ins;

typedef struct {
    At *pending;
    unsigned npending, cap_pending;
    Ins *ins;
    unsigned n, cap;
    uint8_t *seen;                  /* by bank << 16 | pc: 1 = queued */
    unsigned banks;
    Msx m;                          /* the machine at power-on, slot 1 in every page: the banks it maps */
    const uint8_t *rom;
    size_t size;
} Work;

typedef struct {
    int table;
    uint8_t op;
    unsigned nprefix;                 /* M1 fetches before the opcode's M1 */
    uint16_t operand_pc;              /* address of the first template @F */
    uint16_t next;                    /* address after the instruction */
    int jump;                         /* a template has @J or @B */
    uint16_t target;                  /* a constant @J 0xXXXX, else 0xFFFF */
} Decoded;

static void usage(void) {
    fprintf(stderr, "usage: msxrecomp ROM -o OUT.c [--misses TRACE]... [--no-rom]\n");
    exit(2);
}

static void *grow(void *p, unsigned *cap, size_t size) {
    *cap = *cap ? *cap * 2 : 1024;
    p = realloc(p, (size_t)*cap * size);
    if (!p) exit(1);
    return p;
}

/* Where the cartridge could put a bank: anywhere for a plain ROM (mirrored),
 * $4000-$BFFF for the mappers, less the SCC's window. */
static int window_ok(const Work *w, uint16_t pc) {
    if (w->m.mapper == MSX_PLAIN || w->m.mapper == MSX_CROSSBLAIM) return 1;
    if (pc < 0x4000 || pc >= 0xC000) return 0;
    return !(w->m.mapper == MSX_KONAMI_SCC && pc >= 0x9800 && pc < 0xA000);  /* shortcut: the SCC may be there; no code is taken from it */
}

static void add(Work *w, uint16_t pc, int bank) {
    if (bank < 0 || (unsigned)bank >= w->banks || !window_ok(w, pc)) return;
    size_t at = (size_t)bank << 16 | pc;
    if (w->seen[at]) return;
    if (w->npending == w->cap_pending) w->pending = grow(w->pending, &w->cap_pending, sizeof *w->pending);
    w->pending[w->npending++] = (At){pc, (unsigned)bank};
    w->seen[at] = 1;
}

/* A target: in the same window, the same bank; elsewhere the power-on one. */
static void add_from(Work *w, uint16_t from, unsigned bank, uint16_t pc) {
    add(w, pc, (from >> 13) == (pc >> 13) ? (int)bank : msx_code_bank(&w->m, pc));
}

/* The 64 KB image template_expand reads operand bytes from: the bank in
 * pc's window (an instruction's operands are in its own window), and the
 * power-on one in the next, only to find where an instruction crossing
 * into it ends (it is not recompiled). */
static void build_mem(uint8_t mem[0x10000], const Work *w, unsigned bank, uint16_t pc) {
    memset(mem, 0xFF, 0x10000);
    unsigned base = pc & 0xE000;
    int after = msx_code_bank(&w->m, (uint16_t)(base + 0x2000));
    for (unsigned i = 0; i < 0x2000; i++) {
        size_t off = (size_t)bank * 0x2000 + i, next = (size_t)after * 0x2000 + i;
        mem[base + i] = off < w->size ? w->rom[off] : 0xFF;
        if (after >= 0) mem[(uint16_t)(base + 0x2000 + i)] = next < w->size ? w->rom[next] : 0xFF;
    }
}

static void expand_line(Buf *o, const char *indent, const char *line, uint32_t *pc,
                        const uint8_t *mem, uint32_t at, unsigned *fetched, int *jump) {
    bprintf(o, "%s", indent);
    template_expand(o, line, pc, mem, 0xFFFF, at, fetched, jump);
    bprintf(o, "\n");
}

/* Decode a prefix sequence and the template lines. A zero return means the
 * instruction is left to the interpreter; -1 too, but d->next is known (it
 * crosses into another window): what follows it is still code. */
static int decode(const Work *w, unsigned bank, uint16_t pc, Decoded *d, Lines *l, uint8_t *mem) {
    build_mem(mem, w, bank, pc);
    uint8_t op = mem[pc];
    memset(d, 0, sizeof *d);
    d->op = op;
    d->target = 0xFFFF;
    d->table = Z80_T_BASE;
    d->operand_pc = (uint16_t)(pc + 1);
    if (op == 0xCB || op == 0xED) {
        d->table = op == 0xCB ? Z80_T_CB : Z80_T_ED;
        d->nprefix = 1;
        d->op = mem[(uint16_t)(pc + 1)];
        d->operand_pc = (uint16_t)(pc + 2);
    } else if (op == 0xDD || op == 0xFD) {
        uint8_t op2 = mem[(uint16_t)(pc + 1)];
        if (op2 == 0xCB || op2 == 0xDD || op2 == 0xED || op2 == 0xFD) return 0;
        d->table = op == 0xDD ? Z80_T_DD : Z80_T_FD;
        d->op = op2;
        d->nprefix = 1;
        d->operand_pc = (uint16_t)(pc + 2);
    }
    char name[64];
    if (!z80_body(d->table, d->op, l, name, sizeof name)) return 0;
    unsigned fetched = 0;
    uint32_t p = d->operand_pc;
    Buf probe = {0};
    for (int k = 0; k < l->n; k++)
        expand_line(&probe, "", l->s[k], &p, mem, pc, &fetched, &d->jump);
    free(probe.s);
    for (int k = 0; k < l->n; k++)  /* template_expand reports @J; a taken @B leaves the block too */
        if (strstr(l->s[k], "@B")) d->jump = 1;
    d->next = (uint16_t)p;
    unsigned expected = 0;
    for (uint32_t a = d->operand_pc; a != d->next; a = (a + 1) & 0xFFFF)
        expected |= 1u << ((a - pc) & 15);
    if (fetched != expected) return 0;  /* template and operand decoding disagree */
    for (uint16_t a = pc; a != d->next; a++) {
        size_t off = (size_t)bank * 0x2000 + (a & 0x1FFF);
        if ((a >> 13) != (pc >> 13) || !window_ok(w, a) || off >= w->size) return -1;  /* another window, or past the ROM */
    }
    if (d->jump) {
        for (int k = 0; k < l->n; k++) {
            const char *s = strstr(l->s[k], "@J 0x");
            unsigned t = 0;
            if (s && sscanf(s + 5, "%4x", &t) == 1) { d->target = (uint16_t)t; break; }
        }
        if (d->target == 0xFFFF) {
            /* JP nn / CALL nn, JR e / DJNZ e: the target is in the operand bytes */
            if (op == 0xC3 || op == 0xCD) {
                d->target = (uint16_t)(mem[d->operand_pc] | mem[(uint16_t)(d->operand_pc + 1)] << 8);
            } else if (op == 0x18 || op == 0x10 || op == 0x20 || op == 0x28 || op == 0x30 || op == 0x38) {
                d->target = (uint16_t)(d->next + (int8_t)mem[d->operand_pc]);
            }
        }
    }
    return 1;
}

static void emit_ins(Buf *o, const Decoded *d, const Lines *l, const uint8_t *mem, uint16_t pc) {
    bprintf(o, "i_%04X:  /* $%02X */\n", pc, mem[pc]);
    bprintf(o, "    c->qprev = c->q; c->q = 0; c->p = 0; c->ei = 0;\n");
    bprintf(o, "    (void)z80_m1(c);\n");
    for (unsigned k = 0; k < d->nprefix; k++) bprintf(o, "    (void)z80_m1(c);  /* prefix */\n");
    if (d->table == Z80_T_DD || d->table == Z80_T_FD)  /* as the interpreter's DD/FD case */
        bprintf(o, "    c->qprev = 0;\n");
    bprintf(o, "    {\n        c->pc = 0x%04X;\n", d->next);
    unsigned fetched = 0;
    uint32_t p = d->operand_pc;
    int jump = 0;
    for (int k = 0; k < l->n; k++) expand_line(o, "        ", l->s[k], &p, mem, pc, &fetched, &jump);
    bprintf(o, "    }\n");
}

static int by_bank_pc(const void *x, const void *y) {
    const Ins *a = x, *b = y;
    if (a->bank != b->bank) return a->bank < b->bank ? -1 : 1;
    return a->pc < b->pc ? -1 : a->pc > b->pc;
}

/* The instruction at (bank, pc), or NULL. */
static const Ins *find(const Work *w, unsigned bank, uint16_t pc) {
    Ins key = {bank, pc, 0, 0, 0, 0};
    return bsearch(&key, w->ins, w->n, sizeof *w->ins, by_bank_pc);
}

static void string_literal(Buf *o, const char *s) {
    bprintf(o, "\"");
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') bprintf(o, "\\%c", *s);
        else if (*s == '\n') bprintf(o, "\\n");
        else bprintf(o, "%c", *s);
    }
    bprintf(o, "\"");
}

static void load_misses(Work *w, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;  /* a game's own .misses need not exist yet */
    char line[128];
    unsigned pc = 0, bank = 0;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x bank %u", &pc, &bank) == 2 && pc < 0x10000) add(w, (uint16_t)pc, (int)bank);
    fclose(f);
}

static void recompile(Work *w, Buf *main_o, Buf parts[RECOMP_PARTS], const char *name, int embed) {
    Buf *o = main_o;
    for (const char *p = name; *p; p++)  /* the file's name, not where it was: the window names its saves by it */
        if (*p == '/' || *p == '\\') name = p + 1;
    static uint8_t mem[0x10000];
    /* 1. every instruction reachable from the entry points */
    while (w->npending) {
        At a = w->pending[--w->npending];
        Decoded d;
        Lines l;
        int r = decode(w, a.bank, a.pc, &d, &l, mem);
        if (r < 0) add(w, d.next, msx_code_bank(&w->m, d.next));  /* the interpreter runs it; then the bank mapped there */
        if (r <= 0) continue;
        if (w->n == w->cap) w->ins = grow(w->ins, &w->cap, sizeof *w->ins);
        w->ins[w->n++] = (Ins){a.bank, a.pc, d.next, d.target, (uint8_t)(d.jump != 0), 0};
        add_from(w, a.pc, a.bank, d.next);  /* after a jump too: a conditional one falls through */
        if (d.target != 0xFFFF) add_from(w, a.pc, a.bank, d.target);
    }
    /* 2. blocks: runs of consecutive instructions in one bank and window, ended by a jump */
    qsort(w->ins, w->n, sizeof *w->ins, by_bank_pc);
    unsigned nblocks = 0;
    for (unsigned i = 0, len = 0; i < w->n; i++, len++) {
        const Ins *prev = i ? &w->ins[i - 1] : NULL;
        if (!prev || prev->bank != w->ins[i].bank || prev->next != w->ins[i].pc || prev->jump ||
            (prev->pc >> 13) != (w->ins[i].pc >> 13) || len == MAX_BLOCK)
            nblocks++, len = 0;
        w->ins[i].block = nblocks - 1;
    }

    bprintf(o, "/* Generated by msxrecomp from %s. Do not edit. */\n", name);
    bprintf(o, "#include \"z80_ops.h\"\n#include \"msx.h\"\n#include \"recomp_rt.h\"\n\n");
    recomp_parts_begin(parts, o->s);
    /* a block's name is its first instruction's bank and address: the same
     * however many blocks there are, so new misses change only their part */
    unsigned *first = malloc(sizeof *first * (nblocks + 1));
    if (!first) exit(1);
    for (unsigned i = w->n; i-- > 0;) first[w->ins[i].block] = i;
#define NAME(b) w->ins[first[b]].bank, w->ins[first[b]].pc
    if (embed) {
        bprintf(o, "static const unsigned char rom_data[] = {");
        for (size_t k = 0; k < w->size; k++) bprintf(o, "%s0x%02X,", k % 24 ? "" : "\n    ", w->rom[k]);
        bprintf(o, "\n};\n\n");
    }
    for (unsigned b = 0; b < nblocks; b++) bprintf(o, "void b_%u_%04X(Z80 *c);\n", NAME(b));
    bprintf(o, "\n");

    /* 3. the blocks, in parts of 4 KB of the ROM, in turn */
    Buf body = {0};
    for (unsigned i = 0; i < w->n;) {
        unsigned b = w->ins[i].block, last = i;
        while (last + 1 < w->n && w->ins[last + 1].block == b) last++;
        unsigned bank = w->ins[i].bank;
        Buf *part = &parts[((bank << 13 | (w->ins[i].pc & 0x1FFFu)) >> 12) % RECOMP_PARTS];
        body.len = 0;
        o = &body;
        bprintf(o, "/* bank %u, $%04X-$%04X */\nvoid b_%u_%04X(Z80 *c) {\n    Msx *const s = c->bus;\n    switch (c->pc) {\n",
                bank, w->ins[i].pc, w->ins[last].pc, NAME(b));
        for (unsigned k = i; k <= last; k++) bprintf(o, "    case 0x%04X: goto i_%04X;\n", w->ins[k].pc, w->ins[k].pc);
        bprintf(o, "    default: return;\n    }\n");
        for (unsigned k = i; k <= last; k++) {
            const Ins *n = &w->ins[k];
            Decoded d;
            Lines l;
            decode(w, bank, n->pc, &d, &l, mem);
            emit_ins(o, &d, &l, mem, n->pc);
            bprintf(o, "    if (MSX_STOP(s)");
            if (!n->jump) bprintf(o, " || msx_code_bank(s, 0x%04X) != %u", n->next, bank);  /* a write may have switched it */
            bprintf(o, ") return;\n");
        }
        /* chain to the next block: the fallthrough, or the jump's constant target */
        const Ins *end = &w->ins[last];
        uint16_t to[2] = {end->next, end->target};
        for (int k = 0; k < 2; k++) {
            if (to[k] == 0xFFFF || (k == 1 && to[1] == to[0])) continue;
            int tb = (to[k] >> 13) == (end->pc >> 13) ? (int)bank : msx_code_bank(&w->m, to[k]);
            const Ins *t = tb < 0 ? NULL : find(w, (unsigned)tb, to[k]);
            if (!t) continue;
            bprintf(o, "    if (c->pc == 0x%04X && msx_code_bank(s, 0x%04X) == %d) RECOMP_CHAIN(b_%u_%04X);\n", to[k], to[k], tb, NAME(t->block));
            bprintf(part, "void b_%u_%04X(Z80 *c);\n", NAME(t->block));  /* it may be in another part */
        }
        bprintf(o, "    return;\n}\n\n");
        bprintf(part, "%s", body.s);
        o = main_o;
        i = last + 1;
    }
    free(body.s);

    /* 4. the lookup: any instruction's block, by bank and address */
    bprintf(o, "static MsxRecompFn lookup(uint16_t pc, unsigned bank) {\n    switch (bank) {\n");
    for (unsigned i = 0; i < w->n;) {
        unsigned bank = w->ins[i].bank;
        bprintf(o, "    case %u:\n        switch (pc) {\n", bank);
        for (; i < w->n && w->ins[i].bank == bank; i++)
            bprintf(o, "        case 0x%04X: return b_%u_%04X;\n", w->ins[i].pc, NAME(w->ins[i].block));
        bprintf(o, "        default: return NULL;\n        }\n");
    }
    bprintf(o, "    default: return NULL;\n    }\n}\n\n");
    bprintf(o, "static const MsxRecompProgram program = {0x%08Xu, ", msx_rom_hash(w->rom, w->size));
    string_literal(o, name);
    bprintf(o, ", lookup, %s, %zu};\n", embed ? "rom_data" : "NULL", w->size);
    bprintf(o, "const MsxRecompProgram *const msx_recomp_program = &program;\n");
    fprintf(stderr, "msxrecomp: %u instructions in %u blocks\n", w->n, nblocks);
    free(first);
#undef NAME
}

int main(int argc, char **argv) {
    const char *rom_path = NULL, *out = NULL;
    const char *misses[64];
    int nmisses = 0, embed = 1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--misses") && i + 1 < argc && nmisses < 64) misses[nmisses++] = argv[++i];
        else if (!strcmp(argv[i], "--no-rom")) embed = 0;
        else if (argv[i][0] != '-' && !rom_path) rom_path = argv[i];
        else usage();
    }
    if (!rom_path || !out) usage();
    size_t size = 0;
    uint8_t *rom = file_read(rom_path, &size);
    if (!rom) { perror(rom_path); return 1; }
    Work *w = calloc(1, sizeof *w);
    if (!w) return 1;
    static const uint8_t no_bios[0x8000];  /* the BIOS is never recompiled: msx_code_bank leaves slot 0 out */
    if (msx_init(&w->m, rom, size, no_bios, sizeof no_bios, 0)) {
        fprintf(stderr, "%s: not an MSX cartridge (up to 4 MB)\n", rom_path);
        return 1;
    }
    w->m.slots = 0x55;  /* slot 1 everywhere: the banks a jump into another window finds at power-on */
    w->rom = rom;
    w->size = size;
    w->banks = (unsigned)((size + 0x1FFF) >> 13);
    w->seen = calloc((size_t)w->banks << 16, 1);
    if (!w->seen) return 1;
    for (size_t h = 0; h <= 0x4000 && h + 4 <= size; h += 0x4000)  /* the "AB" header and its INIT address */
        if (rom[h] == 'A' && rom[h + 1] == 'B') {
            uint16_t init = (uint16_t)(rom[h + 2] | rom[h + 3] << 8);
            add(w, init, msx_code_bank(&w->m, init));
        }
    if (w->m.mapper == MSX_RTYPE) {
        /* The BIOS sees the header in the fixed bank, away from file offset zero. */
        uint16_t init = (uint16_t)(z80_read(&w->m.cpu, 0x4002) | z80_read(&w->m.cpu, 0x4003) << 8);
        add(w, init, msx_code_bank(&w->m, init));
    }
    for (int i = 0; i < nmisses; i++) load_misses(w, misses[i]);

    Buf o = {0};
    Buf parts[RECOMP_PARTS];
    recompile(w, &o, parts, rom_path, embed);
    buf_write_file(out, &o);
    recomp_parts_write(parts, out);
    free(o.s);
    free(w->pending);
    free(w->ins);
    free(w->seen);
    free(w);
    free(rom);
    return 0;
}
