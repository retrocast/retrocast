/* sgrecomp ROM -o OUT.c [--misses TRACE]... [--no-rom]
 *
 * Recompiles the reachable Z80 instructions of an SG-1000 or ColecoVision
 * cartridge into C basic blocks, as smsrecomp does for the Master System.
 * There is no bank switching: an instruction is keyed by its address, and
 * only addresses the cartridge's ROM always backs are recompiled
 * (sg_code_at: not its RAM, the ColecoVision's BIOS or open bus). A block
 * runs instruction after instruction and returns to the runtime at SG_STOP;
 * every instruction is also an entry point (a switch at the top), and a
 * block chains to the next one when that is known here. Operand bytes and
 * addresses are baked in as constants; every bus cycle still happens.
 *
 * Entry points: the reset and RST/NMI vectors (SG-1000), the cartridge
 * header's start address and its RST/NMI jumps (ColecoVision), "MISS $PC"
 * lines from sg_headless --misses (a play trace or the user's NAME.misses),
 * and the targets and fallthrough of what they reach. DD CB / FD CB
 * instructions and the DD/FD opcodes that run as base ones stay in the
 * interpreter.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "sg1000.h"
#include "template.h"
#include "z80.h"

#define MAX_BLOCK 256

typedef struct {
    uint16_t pc, next, target;      /* target: a constant jump target, else $FFFF */
    uint8_t jump;
    unsigned block;                 /* the block it is in */
} Ins;

typedef struct {
    uint16_t pending[0x10000];
    unsigned npending;
    Ins ins[0x10000];
    unsigned n;
    uint8_t seen[0x10000];          /* 1 = queued */
    int at_ins[0x10000];            /* index into ins + 1, 0 = none */
    Sg sg;                          /* the machine, for its memory map */
    uint8_t mem[0x10000];           /* what the Z80 reads at each address */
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
    fprintf(stderr, "usage: sgrecomp ROM -o OUT.c [--misses TRACE]... [--no-rom]\n");
    exit(2);
}

static void add(Work *w, uint16_t pc) {
    if (!sg_code_at(&w->sg, pc) || w->seen[pc]) return;
    w->pending[w->npending++] = pc;
    w->seen[pc] = 1;
}

static void expand_line(Buf *o, const char *indent, const char *line, uint32_t *pc,
                        const uint8_t *mem, uint32_t at, unsigned *fetched, int *jump) {
    bprintf(o, "%s", indent);
    template_expand(o, line, pc, mem, 0xFFFF, at, fetched, jump);
    bprintf(o, "\n");
}

/* Decode a prefix sequence and the template lines. A zero return means the
 * instruction is left to the interpreter. */
static int decode(const Work *w, uint16_t pc, Decoded *d, Lines *l) {
    const uint8_t *mem = w->mem;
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
    for (uint16_t a = pc; a != d->next; a++)
        if (!sg_code_at(&w->sg, a)) return 0;  /* a byte past the ROM, or in RAM */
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

static void emit_ins(Buf *o, const Work *w, const Decoded *d, const Lines *l, uint16_t pc) {
    bprintf(o, "i_%04X:  /* $%02X */\n", pc, w->mem[pc]);
    bprintf(o, "    c->qprev = c->q; c->q = 0; c->p = 0; c->ei = 0;\n");
    bprintf(o, "    (void)z80_m1(c);\n");
    for (unsigned k = 0; k < d->nprefix; k++) bprintf(o, "    (void)z80_m1(c);  /* prefix */\n");
    if (d->table == Z80_T_DD || d->table == Z80_T_FD)  /* as the interpreter's DD/FD case */
        bprintf(o, "    c->qprev = 0;\n");
    bprintf(o, "    {\n        c->pc = 0x%04X;\n", d->next);
    unsigned fetched = 0;
    uint32_t p = d->operand_pc;
    int jump = 0;
    for (int k = 0; k < l->n; k++) expand_line(o, "        ", l->s[k], &p, w->mem, pc, &fetched, &jump);
    bprintf(o, "    }\n");
}

static int by_pc(const void *x, const void *y) {
    const Ins *a = x, *b = y;
    return a->pc < b->pc ? -1 : a->pc > b->pc;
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
    unsigned pc = 0;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "MISS $%x", &pc) == 1 && pc < 0x10000) add(w, (uint16_t)pc);
    fclose(f);
}

static void recompile(Work *w, Buf *main_o, Buf parts[RECOMP_PARTS], const char *name, int embed, const uint8_t *rom, size_t size) {
    Buf *o = main_o;
    for (const char *p = name; *p; p++)  /* the file's name, not where it was: the window names its saves by it */
        if (*p == '/' || *p == '\\') name = p + 1;
    /* 1. every instruction reachable from the entry points */
    while (w->npending) {
        uint16_t pc = w->pending[--w->npending];
        Decoded d;
        Lines l;
        if (!decode(w, pc, &d, &l)) continue;
        w->ins[w->n++] = (Ins){pc, d.next, d.target, (uint8_t)(d.jump != 0), 0};
        add(w, d.next);  /* after a jump too: a conditional one falls through */
        if (d.target != 0xFFFF) add(w, d.target);
    }
    /* 2. blocks: runs of consecutive instructions, ended by a jump */
    qsort(w->ins, w->n, sizeof *w->ins, by_pc);
    unsigned nblocks = 0;
    for (unsigned i = 0, len = 0; i < w->n; i++, len++) {
        const Ins *prev = i ? &w->ins[i - 1] : NULL;
        if (!prev || prev->next != w->ins[i].pc || prev->jump || len == MAX_BLOCK) nblocks++, len = 0;
        w->ins[i].block = nblocks - 1;
        w->at_ins[w->ins[i].pc] = (int)i + 1;
    }

    bprintf(o, "/* Generated by sgrecomp from %s. Do not edit. */\n", name);
    bprintf(o, "#include \"z80_ops.h\"\n#include \"sg1000.h\"\n#include \"recomp_rt.h\"\n\n");
    recomp_parts_begin(parts, o->s);
    /* a block's name is its first address: the same however many blocks
     * there are, so new misses change only their part */
    unsigned *first = malloc(sizeof *first * (nblocks + 1));
    if (!first) exit(1);
    for (unsigned i = w->n; i-- > 0;) first[w->ins[i].block] = w->ins[i].pc;
    if (embed) {
        bprintf(o, "static const unsigned char rom_data[] = {");
        for (size_t k = 0; k < size; k++) bprintf(o, "%s0x%02X,", k % 24 ? "" : "\n    ", rom[k]);
        bprintf(o, "\n};\n\n");
    }
    for (unsigned b = 0; b < nblocks; b++) bprintf(o, "void b_%04X(Z80 *c);\n", first[b]);
    bprintf(o, "\n");

    /* 3. the blocks, in parts of 4 KB of address (a cartridge is at most 48 KB) */
    Buf body = {0};
    for (unsigned i = 0; i < w->n;) {
        unsigned b = w->ins[i].block, last = i;
        while (last + 1 < w->n && w->ins[last + 1].block == b) last++;
        Buf *part = &parts[w->ins[i].pc >> 12];
        body.len = 0;
        o = &body;
        bprintf(o, "/* $%04X-$%04X */\nvoid b_%04X(Z80 *c) {\n    Sg *const s = c->bus;\n    switch (c->pc) {\n",
                w->ins[i].pc, w->ins[last].pc, first[b]);
        for (unsigned k = i; k <= last; k++) bprintf(o, "    case 0x%04X: goto i_%04X;\n", w->ins[k].pc, w->ins[k].pc);
        bprintf(o, "    default: return;\n    }\n");
        for (unsigned k = i; k <= last; k++) {
            Decoded d;
            Lines l;
            decode(w, w->ins[k].pc, &d, &l);
            emit_ins(o, w, &d, &l, w->ins[k].pc);
            bprintf(o, "    if (SG_STOP(s)) return;\n");
        }
        /* chain to the next block: the fallthrough, or the jump's constant target */
        const Ins *end = &w->ins[last];
        uint16_t to[2] = {end->next, end->target};
        for (int k = 0; k < 2; k++) {
            if (to[k] == 0xFFFF || (k == 1 && to[1] == to[0]) || !w->at_ins[to[k]]) continue;
            unsigned t = first[w->ins[w->at_ins[to[k]] - 1].block];
            bprintf(o, "    if (c->pc == 0x%04X) RECOMP_CHAIN(b_%04X);\n", to[k], t);
            bprintf(part, "void b_%04X(Z80 *c);\n", t);  /* it may be in another part */
        }
        bprintf(o, "    return;\n}\n\n");
        bprintf(part, "%s", body.s);
        o = main_o;
        i = last + 1;
    }
    free(body.s);

    /* 4. the lookup: any instruction's block, by address */
    bprintf(o, "static SgRecompFn lookup(uint16_t pc) {\n    switch (pc) {\n");
    for (unsigned i = 0; i < w->n; i++) bprintf(o, "    case 0x%04X: return b_%04X;\n", w->ins[i].pc, first[w->ins[i].block]);
    bprintf(o, "    default: return NULL;\n    }\n}\n\n");
    bprintf(o, "static const SgRecompProgram program = {0x%08Xu, ", sg_rom_hash(rom, size));
    string_literal(o, name);
    bprintf(o, ", %u, lookup, %s, %zu};\n", w->sg.machine, embed ? "rom_data" : "NULL", size);
    bprintf(o, "const SgRecompProgram *const sg_recomp_program = &program;\n");
    fprintf(stderr, "sgrecomp: %u instructions in %u blocks\n", w->n, nblocks);
    free(first);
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
    Work *w = calloc(1, sizeof *w);  /* about 1.5 MB: heap, not stack */
    if (!w) return 1;
    static const uint8_t no_bios[0x2000];  /* the BIOS is never recompiled: sg_code_at leaves it out */
    int coleco = sg_is_coleco(rom, size, rom_path);
    if (coleco ? sg_init_coleco(&w->sg, rom, size, no_bios, sizeof no_bios, 0) : sg_init(&w->sg, rom, size, 0)) {
        fprintf(stderr, "%s: not an SG-1000 (up to 48 KB) or ColecoVision (up to 32 KB) cartridge\n", rom_path);
        return 1;
    }
    for (unsigned a = 0; a < 0x10000; a++) w->mem[a] = sg_code_at(&w->sg, (uint16_t)a) ? z80_read(&w->sg.cpu, (uint16_t)a) : 0xFF;
    if (coleco) {
        if (size > 0x0B) add(w, (uint16_t)(rom[0x0A] | rom[0x0B] << 8));  /* the start address */
        for (uint16_t v = 0x800C; v <= 0x8021; v += 3) add(w, v);         /* RST $08-$30 and the NMI jump here */
    } else {
        for (unsigned v = 0; v <= 0x38; v += 8) add(w, (uint16_t)v);  /* RST $00-$38 */
        add(w, 0x0066);                                              /* NMI (Pause) */
        add(w, 0x0000);                                              /* reset */
    }
    for (int i = 0; i < nmisses; i++) load_misses(w, misses[i]);

    Buf o = {0};
    Buf parts[RECOMP_PARTS];
    recompile(w, &o, parts, rom_path, embed, rom, size);
    buf_write_file(out, &o);
    recomp_parts_write(parts, out);
    free(o.s);
    free(w);
    free(rom);
    return 0;
}
