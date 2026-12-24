/* Random VR4300 and RSP code, recompiled and run beside the interpreter: after every
 * slice of random length both must agree. Whatever the code does is right
 * if both do it, so there are no expected results (and CI needs no game).
 *   n64_random --trace OUT   run in the interpreter, write the trace for n64recomp
 *   n64_random               with the recompiled code: compare
 *
 * The program calls random functions in turn, some through a TLB mapping.
 * Before each round it copies one of two versions of a page of functions
 * over the other (an overlay) and changes an instruction of a third page;
 * one function changes its own next instruction, another one a few lines on.
 * Their loads, stores and FPU operations fault now and then; the handler
 * skips the instruction. Interrupts come at random, and the mapping moves. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"

enum { CODE = 0x2000, FUNCTIONS = 0x10000, PAGES = 4, OVERLAY = 0x10000, SPARE = 0x20000, DATA = 0x100000,
       PATCHED = 0x13000, PATCHES = 0x30000, MAPPED = 0x00400000, ELSEWHERE = 0x200000, PER_PAGE = 6, CYCLES = 12000000 };

static uint8_t image[VR4300_RAM], ram[2][VR4300_RAM];
static uint32_t at, seed = 7;

static uint32_t rnd(uint32_t below)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 4) % below;
}

static void store(uint32_t a, uint32_t w)
{
    for (int i = 0; i < 4; ++i) image[a + i] = (uint8_t)(w >> (24 - 8 * i));
}
static void put(uint32_t w) { store(at, w); at += 4; }

static uint32_t itype(unsigned op, unsigned rs, unsigned rt, unsigned imm) { return op << 26 | rs << 21 | rt << 16 | (imm & 0xffff); }
static void address(unsigned r, uint32_t a)  /* lui, ori */
{
    put(itype(0x0f, 0, r, a >> 16));
    put(itype(0x0d, r, r, a));
}

/* r1-r15: any value; r16, r17: the data, cached and not; r18: no RAM; r19: mapped data */
static unsigned any(void) { return rnd(16); }

static uint32_t plain(void)
{
    static const uint8_t special[] = {0x00, 0x02, 0x03, 0x04, 0x06, 0x07, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17, 0x18, 0x19,
                                      0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2a,
                                      0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x34, 0x38, 0x3a, 0x3b, 0x3c, 0x3e, 0x3f};
    static const uint8_t memory[] = {0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37, 0x28, 0x29, 0x2b, 0x3f, 0x31, 0x35, 0x39, 0x3d,
                                     0x1a, 0x1b, 0x22, 0x26, 0x2a, 0x2c, 0x2d, 0x2e, 0x30, 0x38};
    static const uint8_t fpu[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0x20, 0x21, 0x24, 0x25, 0x32, 0x34, 0x3c, 0x3e};
    unsigned kind = rnd(16), rs = any(), rt = any(), rd = any(), imm = rnd(0x10000), sa = rnd(32);
    if (kind < 5) return rs << 21 | rt << 16 | rd << 11 | sa << 6 | special[rnd(sizeof special)];
    if (kind < 8) return itype(8 + rnd(8), rs, rt, imm);
    if (kind == 8) return itype(0x18 + rnd(2), rs, rt, imm);
    if (kind < 13) {
        unsigned op = memory[rnd(sizeof memory)], base = rnd(40);
        base = base < 24 ? 16 : base < 34 ? 17 : base < 38 ? 19 : base < 39 ? 18 : rs;
        if (rnd(16)) imm &= op == 0x37 || op == 0x3f || op == 0x35 || op == 0x3d ? 0xfff8 : 0xfffc;
        return itype(op, base, rt, imm);
    }
    unsigned fs = rnd(32), fd = rnd(32), pick = rnd(1000);
    if (kind == 13) return 0x44000000 | (pick & 5) << 21 | rt << 16 | fs << 11;                     /* MFC1 and the like */
    static const uint8_t format[] = {16, 16, 17, 17, 20, 21};
    if (kind == 14) return 0x44000000 | (uint32_t)format[pick % 6] << 21 | sa << 16 | fs << 11 | fd << 6 | fpu[pick / 6 % sizeof fpu];
    switch (rnd(4)) {
    case 0: {                                                                                       /* CACHE, all but the tag stores */
        static const uint8_t ops[] = {0x00, 0x04, 0x10, 0x14, 0x18, 0x01, 0x05, 0x0d, 0x11, 0x15, 0x19};
        return itype(0x2f, 16, ops[rt % sizeof ops], imm & 0xfffc);
    }
    case 1: return 0x40000000 | rt << 16 | 9 << 11;                                                 /* MFC0 Count */
    case 2: return 0x44400000 | rt << 16 | 31 << 11;                                                /* CFC1 FCR31 */
    default: return 0x00000034 | rs << 21 | rt << 16;                                               /* TEQ */
    }
}

/* One function: forward branches over a few instructions, a counted loop now and then, jr ra.
 * patches: the word of its own it changes first, or 0. */
static void function(uint32_t start, unsigned patches)
{
    at = start;
    if (patches) {
        put(0x40194800);                                                                            /* mfc0 r25, Count */
        put(itype(0x0c, 25, 25, 3));
        put(itype(0x0f, 0, 24, 0x24a5));                                                            /* addiu r5, r5, 0 to 3 */
        put(24u << 21 | 25u << 16 | 25u << 11 | 0x25);
        address(24, 0x80000000 | (start + 4 * patches));
        if (patches > 7) {                                                                          /* its line is not in the code cache, */
            put(itype(0x2f, 24, 0x10, 0));
            put(0);
        }
        put(itype(0x2b, 24, 25, 0));
        if (patches > 7) put(itype(0x23, 24, 12, 0x2000));                                          /* and RAM has the new word */
        while (at < start + 4 * patches) put(0);
        put(0x24a50000);
        put(itype(0x2b, 16, 5, 0x40));                                                              /* what it did stays to be compared */
    }
    uint32_t end = start + 4 * (40 + rnd(80));
    bool loop = rnd(2);
    if (loop) put(itype(0x09, 0, 20, 2 + rnd(5)));                                                  /* the counter */
    uint32_t top = at;
    while (at < end) {
        if (rnd(6)) {
            put(plain());
            if (!rnd(12)) {                                                                         /* a value used as soon as it is loaded */
                unsigned r = 1 + rnd(15);
                put(itype(0x23, 16, r, rnd(64) * 4));
                put(rnd(2) ? 0x00000034 | r << 21 : itype(0x09, r, any(), 1));                      /* TEQ is the interpreter's */
            }
            continue;
        }
        unsigned over = 1 + rnd(6), kind = rnd(5), which = rnd(4), rs = any(), rt = any();
        if (kind == 0) put(itype(0x01, rs, which, over));                                           /* BLTZ and the like */
        else if (kind == 1) put(itype(0x11, 8, which, over));                                       /* BC1 */
        else put(itype((kind & 1 ? 0x04 : 0x14) + which, rs, rt, over));
        for (unsigned i = 0; i < over; ++i) put(plain());                                           /* the slot and what is jumped over */
    }
    if (loop) {
        put(itype(0x09, 20, 20, 0xffff));
        put(itype(rnd(2) ? 0x07 : 0x17, 20, 0, (uint32_t)((int32_t)(top - at - 4) / 4)));
        put(plain());
    }
    put(0x03e00008);                                                                                /* jr ra; a fault in its slot would skip it */
    put(itype(0x09, 0, 5, 1));
}

static void make(void)
{
    /* the handler: skip the instruction (and the branch before it, if it sits in a delay slot) */
    at = 0x180;
    static const uint32_t handler[] = {
        0x401a6800,  /* mfc0 k0, Cause */
        0x335b007c,  /* andi k1, k0, 0x7c */
        0x1360000a,  /* beq k1, r0: an interrupt, only its line down */
        0x00000000,
        0x401b7000,  /* mfc0 k1, EPC */
        0x07410002,  /* bgez k0: no delay slot */
        0x277b0004,  /* addiu k1, k1, 4 */
        0x277b0004,  /* addiu k1, k1, 4 */
        0x409b7000,  /* mtc0 k1, EPC */
        0x44c0f800,  /* ctc1 r0, FCR31 */
        0x42000018,  /* eret */
        0x00000000,
        0xafa00000,  /* the interrupt: Compare written again */
        0x40805800,  /* mtc0 r0, Compare */
        0x401b6000,  /* mfc0 k1, Status: its IM2 off until the next round */
        0x3c1affff, 0x375afbff,
        0x037ad824, 0x409b6000,
        0x42000018,
    };
    for (unsigned i = 0; i < sizeof handler / 4; ++i) put(handler[i]);
    memcpy(image, image + 0x180, sizeof handler);                                                   /* the refill vector */
    for (uint32_t page = 0; page < PAGES; ++page)
        for (uint32_t f = 0; f < PER_PAGE; ++f) function(FUNCTIONS + page * 0x1000 + f * 0x2a8, page != 1 ? 0 : f == 0 ? 7 : f == 4 ? 16 : 0);
    store(FUNCTIONS + PAGES * 0x1000, 0x03e00008);                                                  /* jr ra, for code that runs past them */
    for (uint32_t page = 0; page <= PAGES; ++page)                                                  /* what the mapping changes to */
        memcpy(image + ELSEWHERE + FUNCTIONS + page * 0x1000, image + FUNCTIONS + (page < PAGES ? (page + 1) % PAGES : page) * 0x1000, 0x1000);
    memcpy(image + SPARE, image + OVERLAY, 0x1000);
    for (uint32_t f = 1; f < PER_PAGE; f += 2) function(SPARE + 0x1000 + f * 0x2a8, 0);
    for (uint32_t f = 0; f < PER_PAGE; f += 2) memcpy(image + SPARE + 0x1000 + f * 0x2a8, image + OVERLAY + f * 0x2a8, 0x2a8);
    for (uint32_t i = 0; i < 64; ++i) store(PATCHES + 4 * i, itype(0x09, i % 16, 5, i * 1021));
    for (uint32_t i = 0; i < 0x10000; i += 4) {
        uint32_t v = rnd(0x10000000);
        store(DATA + i, v & 3 ? v * 25 : 0x3f800000 + (v >> 20) * 0x10000);                         /* small floats among them */
    }

    at = CODE;
    address(16, 0x80000000 | (DATA + 0x8000));
    address(17, 0xa0000000 | (DATA + 0x8000));
    address(18, 0xa4000000);
    address(19, MAPPED + 0x18000);
    address(29, 0x80000000 | DATA);
    address(23, 0x80000000 | SPARE);
    put(itype(0x09, 0, 22, 0));
    uint32_t round = at;
    put(0x400c6000);                                                                                /* mfc0 r12, Status */
    put(itype(0x0d, 12, 12, 0x8401));                                                               /* IM7, IM2, IE */
    put(0x408c6000);                                                                                /* mtc0 r12, Status */
    put(0x400c4800);                                                                                /* mfc0 r12, Count */
    put(itype(0x09, 12, 12, 3000));
    put(0x408c5800);                                                                                /* mtc0 r12, Compare */
    /* the overlay: 0x1000 bytes from one of the two copies */
    address(24, 0x80000000 | OVERLAY);
    put(itype(0x09, 23, 25, 0));
    put(itype(0x09, 23, 21, 0x1000));
    uint32_t copy = at;
    put(itype(0x37, 25, 12, 0));                                                                    /* ld, addiu, sd, bne, addiu */
    put(itype(0x09, 25, 25, 8));
    put(itype(0x3f, 24, 12, 0));
    put(itype(0x05, 25, 21, (uint32_t)((int32_t)(copy - at - 4) / 4)));
    put(itype(0x09, 24, 24, 8));
    put(itype(0x0e, 23, 23, 0x1000));                                                               /* xori: the other next time */
    /* most often its lines are written back and the code cache's dropped; else old code may run */
    put(itype(0x0c, 22, 12, 0x18));                                                                 /* andi r12, r22, 0x18 */
    put(itype(0x04, 12, 0, 6));                                                                     /* beq r12, r0 */
    put(itype(0x09, 24, 25, 0xf000));                                                               /* addiu r25, r24, -0x1000 */
    put(itype(0x2f, 25, 0x19, 0));
    put(itype(0x2f, 25, 0x10, 0));
    put(itype(0x09, 25, 25, 16));
    put(itype(0x05, 25, 24, 0xfffc));                                                               /* bne r25, r24 */
    put(0);
    /* a new instruction in the patched page's first function */
    address(24, 0x80000000 | PATCHES);
    put(itype(0x0c, 22, 25, 0xfc));
    put(24u << 21 | 25u << 16 | 25u << 11 | 0x21);                                                  /* addu r25, r24, r25 */
    put(itype(0x23, 25, 25, 0));
    address(24, 0x80000000 | PATCHED);
    put(itype(0x2b, 24, 25, 16));
    put(itype(0x09, 22, 22, 4));
    for (unsigned i = 0; i < 100; ++i) {
        uint32_t f = rnd(PAGES * PER_PAGE), target = FUNCTIONS + f / PER_PAGE * 0x1000 + f % PER_PAGE * 0x2a8;
        if (rnd(2)) {
            put(0x0c000000 | target >> 2);                                                          /* jal */
        } else {
            address(24, rnd(4) ? MAPPED + target : 0x80000000 | target);
            put(24u << 21 | 31 << 11 | 9);                                                          /* jalr */
        }
        put(plain());
    }
    put(0x08000000 | round >> 2);
    put(0);
}

/* -- the RSP's microcode ----------------------------------------------- */

/* A main loop in IMEM's lower half calls functions in the upper half, of
 * which there are three versions (overlays, a DMA between two slices). */
enum { RSP_FUNCTIONS = 0x800, RSP_FUNCTION = 0x100, OVERLAYS = 3, TASKS = 1500 };
static uint8_t microcode[OVERLAYS][0x1000];
static N64 machine[2];

static uint32_t rsp_instruction(void)
{
    static const uint8_t scalar[] = {0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2b};
    static const uint8_t special[] = {0x00, 0x02, 0x03, 0x04, 0x06, 0x07, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2a, 0x2b, 0x18};
    unsigned kind = rnd(12), rs = rnd(26), rt = rnd(26), rd = rnd(26), imm = rnd(0x10000);
    if (kind < 3) return itype(scalar[rnd(sizeof scalar)], rs, rt, imm);
    if (kind == 3) return rs << 21 | rt << 16 | rd << 11 | (imm & 31) << 6 | special[rnd(sizeof special)];
    if (kind < 9) return 0x4a000000 | rnd(0x2000000);            /* the vector unit */
    if (kind == 9) return 0x48000000 | rnd(16) << 21 | rt << 16 | (imm & 0xff80);
    return (kind == 10 ? 0xc8000000 : 0xe8000000) | rs << 21 | rnd(32) << 16 | rnd(12) << 11 | (imm & 0x7ff);
}

static uint32_t rsp_cop0(void)                                   /* the semaphore, the clock, the status (now and then a halt) */
{
    static const uint32_t cop0[] = {0x40003800, 0x40803800, 0x40006000, 0x40002000, 0x40003000, 0x40802000};
    unsigned k = rnd(6);
    return cop0[k] | (k == 5 ? 25 : rnd(25)) << 16;
}

static void rsp_body(unsigned count)
{
    while (count) {
        unsigned over = 1 + rnd(5), kind = rnd(8);
        if (over > --count) over = count;
        if (kind == 0 && over) {                                 /* a branch over some, its slot the first */
            static const uint32_t branch[] = {0x04000000, 0x04010000, 0x04100000, 0x04110000, 0x10000000, 0x14000000, 0x18000000, 0x1c000000};
            unsigned b = rnd(8);
            put(branch[b] | rnd(26) << 21 | (b > 3 ? rnd(26) << 16 : 0) | over);
            for (unsigned i = 0; i < over; ++i) put(i || rnd(4) ? rsp_instruction() : rsp_cop0());
            count -= over;
        } else if (kind == 1 && rnd(3) == 0) {
            put(rsp_cop0());
        } else {
            put(rsp_instruction());
        }
    }
}

static void rsp_make(void)
{
    for (unsigned o = 0; o < OVERLAYS; ++o) {
        const uint32_t kept = seed;
        memset(image, 0, 0x1000);
        seed = 11;                                               /* the lower half: the same in each */
        at = 0;
        put(itype(0x09, 0, 26, 20));                             /* r26 counts; r27 and r31 link */
        for (unsigned i = 0; i < 40; ++i) {
            uint32_t to = RSP_FUNCTIONS + rnd(8) * RSP_FUNCTION;
            if (rnd(4)) {
                put(0x0c000000 | to >> 2);                       /* jal */
            } else {
                put(itype(0x09, 0, 27, to));
                put(27u << 21 | 31 << 11 | 9);                   /* jalr */
            }
            put(rsp_instruction());
            rsp_body(rnd(6));
        }
        put(itype(0x09, 26, 26, 0xffff));
        put(itype(0x07, 26, 0, (uint32_t)((int32_t)(4 - (int32_t)at - 4) / 4)));
        put(rsp_instruction());
        put(0x0000000d);                                         /* break */
        put(0x08000000);                                         /* started again: from the top */
        put(0);
        seed = kept + o + 1;
        for (unsigned f = 0; f < 8; ++f) {
            at = RSP_FUNCTIONS + f * RSP_FUNCTION;
            put(31u << 21 | 28 << 11 | 0x25);                    /* or r28, r31, r0: BLTZAL links to r31 */
            rsp_body(20 + rnd(36));
            put(28u << 21 | 8);                                  /* jr r28 */
            put(rsp_instruction());
        }
        memcpy(microcode[o], image, 0x1000);
    }
}

/* Trace a straight run, then replace one instruction near its end.
 * The unchanged prefix should still run recompiled. */
static int rsp_partial_overlay(bool trace)
{
    const uint64_t interpreted = machine[0].rsp_code.interpreted;
    for (unsigned m = 0; m < 2; ++m) {
        N64 *n = &machine[m];
        memset(&n->rsp, 0, sizeof n->rsp);
        rsp_set_pc(&n->rsp, 0);
        n->sp_status = 0;
        for (unsigned i = 0; i < 192; ++i) store(i * 4, itype(0x09, 1, 1, !trace && i == 160 ? 2 : 1));
        store(192 * 4, 0x0000000d);                              /* break */
        memcpy(n->sp_mem + 0x1000, image, 193 * 4);
        rsp_code_changed(n);
        rsp_run(n, 1000);
    }
    if (memcmp(&machine[0].rsp, &machine[1].rsp, sizeof(rsp)) || machine[0].rsp.r[1] != (trace ? 192u : 193u))
        return printf("FAIL RSP partial overlay result\n"), 1;
    if (!trace && machine[0].rsp_code.interpreted - interpreted >= 193)
        return printf("FAIL RSP partial overlay ran entirely in the interpreter\n"), 1;
    return 0;
}

static int rsp_begin(void)
{
    for (unsigned m = 0; m < 2; ++m) {
        N64 *n = &machine[m];
        if (!(n->rdram = calloc(1, N64_RDRAM)) || !(n->hidden = calloc(1, N64_RDRAM / 2))) return 1;
        rsp_init();
        rsp_set_pc(&n->rsp, 0);
        n->sp_status = 1;
        n->pi_done = n->si_done = n->sp_done = n->dp_done = n->ai_next = UINT64_MAX;
        for (unsigned i = 0; i < 0x1000; ++i) n->sp_mem[i] = (uint8_t)(i * 37 + (i >> 5));
    }
    return 0;
}

/* With one of the first `overlays`. 0: the same all along; 1: not. */
static int rsp_task(unsigned t, unsigned overlays)
{
    unsigned overlay = rnd(overlays), slices = 1 + rnd(200);
    for (unsigned m = 0; m < 2; ++m) {
        memcpy(machine[m].sp_mem + 0x1000, microcode[overlay], 0x1000);
        rsp_code_changed(&machine[m]);
        machine[m].sp_status &= ~1u;
    }
    while (slices--) {
        uint64_t until = machine[0].rsp.clock + 1 + rnd(rnd(4) ? 256 : 2000);
        for (unsigned m = 0; m < 2; ++m) rsp_run(&machine[m], until);
        if (!memcmp(&machine[0].rsp, &machine[1].rsp, sizeof(rsp)) && !memcmp(machine[0].sp_mem, machine[1].sp_mem, 0x2000) &&
            machine[0].sp_status == machine[1].sp_status) continue;
        printf("FAIL the RSP, task %u: pc %03x, the interpreter's %03x\n", t, (unsigned)machine[0].rsp.pc, (unsigned)machine[1].rsp.pc);
        return 1;
    }
    return 0;
}

/* 0: the same all along; 1: not; and into *share, how much the interpreter ran. */
static int rsp_compare(bool trace, double *share)
{
    if (rsp_begin()) return 1;
    for (unsigned m = 0; m < 2; ++m) if (!n64_use_code(&machine[m], m == 0 && !trace, m == 0 && trace)) return 1;
    for (unsigned t = 0; t < TASKS; ++t) if (rsp_task(t, OVERLAYS)) return 1;
    *share = (double)machine[0].rsp_code.interpreted / (double)machine[0].rsp_code.ran;
    return 0;
}

#ifdef __EMSCRIPTEN__
/* For web/test.js: the page's compiler (web/rsp_web.c) beside the interpreter. A task is a field; the overlays come one
 * after the other, so that a module replaces another. */
#include <emscripten.h>
#include "rsp_web.h"
EMSCRIPTEN_KEEPALIVE int web_begin(void)
{
    rsp_make();
    if (rsp_begin()) return 1;
    rsp_web_open(&machine[0]);
    return 0;
}
EMSCRIPTEN_KEEPALIVE int web_task(unsigned t)
{
    const int bad = rsp_task(t, t / 200 < OVERLAYS ? t / 200 + 1 : OVERLAYS);
    rsp_web_field();
    return bad;
}
EMSCRIPTEN_KEEPALIVE double web_interpreted(void) { return (double)machine[0].rsp_code.interpreted; }
EMSCRIPTEN_KEEPALIVE double web_ran(void) { return (double)machine[0].rsp_code.ran; }
#endif

/* Outside RAM there is one register, whose reads count. */
static uint64_t reads[2];
static uint64_t bus_read(void *context, uint32_t a, unsigned size)
{
    unsigned m = (unsigned)(context == &ram[1]);
    if (a + size > VR4300_RAM) return ++reads[m] & (size == 8 ? UINT64_MAX : (1ull << (8 * size)) - 1);
    uint64_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | ram[m][a + i];
    return v;
}

static vr4300 cpu[2];
static void bus_write(void *context, uint32_t a, uint64_t v, unsigned size)
{
    unsigned m = (unsigned)(context == &ram[1]);
    if (a + size > VR4300_RAM) return;
    for (unsigned i = size; i-- > 0; v >>= 8) ram[m][a + i] = (uint8_t)v;
    vr4300_ram_written(&cpu[m], a & (VR4300_RAM - 1), size);
}

static void power_on(unsigned m)
{
    vr4300 *c = &cpu[m];
    memcpy(ram[m], image, sizeof image);
    vr4300_reset(c, (vr4300_bus){bus_read, bus_write, ram[m], ram[m]});
    c->tlb[3].mask = 0x1fe000;                                   /* 1 MB pages: MAPPED to 0 and 1 MB up */
    c->tlb[3].hi = MAPPED | 0x1000;
    c->tlb[3].lo[0] = 0 << 6 | 7;
    c->tlb[3].lo[1] = 0x100 << 6 | 7;
    c->cop0[VR4300_STATUS] = 0x20000000;                         /* CU1, FR off, no BEV */
    c->pc = 0xffffffff80000000ull | CODE;
    c->next = c->pc + 4;
}

static bool same(void)
{
    const vr4300 *a = &cpu[0], *b = &cpu[1];
#define SAME(f) if (memcmp(&a->f, &b->f, sizeof a->f)) { printf("%s differs\n", #f); return false; }
    SAME(r) SAME(hi) SAME(lo) SAME(pc) SAME(next) SAME(delay) SAME(llbit) SAME(pending) SAME(cop0) SAME(latch) SAME(fpr) SAME(fcr31)
    SAME(cycles) SAME(steps) SAME(timer_at) SAME(count_offset) SAME(random_from)
#undef SAME
    return reads[0] == reads[1];
}

int main(int argc, char **argv)
{
    const char *trace = argc == 3 && !strcmp(argv[1], "--trace") ? argv[2] : NULL;
    rsp_make();
    double share;
    if (rsp_compare(trace != NULL, &share) || rsp_partial_overlay(trace != NULL)) return 1;
    if (!trace && share > 0.5) return printf("FAIL too little of the RSP's code was recompiled: %.1f%% interpreted\n", 100 * share), 1;
    memset(image, 0, 0x1000);
    make();
    power_on(0);
    power_on(1);
    if (!trace && !n64_recomp_program) return printf("FAIL no recompiled code\n"), 1;
    if (!(cpu[0].code = vr4300_code_new(n64_recomp_program, trace != NULL))) return 1;
    unsigned slices = 0;
    while (cpu[0].cycles < CYCLES) {
        uint64_t until = cpu[0].cycles + 1 + rnd(slices % 4 ? 60 : 2000);
        for (unsigned m = 0; m < 2; ++m) {
            while (cpu[m].cycles < until) {
                cpu[m].until = until;
                vr4300_run(&cpu[m]);
            }
        }
        if (!same() || (++slices % 1024 == 0 && memcmp(ram[0], ram[1], VR4300_RAM))) {
            printf("FAIL cycle %llu: pc %08x, the interpreter's %08x\n", (unsigned long long)cpu[0].cycles, (unsigned)cpu[0].pc, (unsigned)cpu[1].pc);
            return 1;
        }
        bool line = rnd(64) == 0;
        bool remap = rnd(256) == 0;
        bool fresh = rnd(256) == 0;                              /* no old code: lines of both overlays can make an endless loop */
        for (unsigned m = 0; m < 2; ++m) {
            vr4300_set_line(&cpu[m], 2, line);
            if (remap) cpu[m].tlb[3].lo[0] ^= ELSEWHERE >> 12 << 6;
            for (unsigned i = 0; fresh && i < VR4300_LINES; ++i) cpu[m].cache.itag[i] = cpu[m].cache.same[i] = 0;
        }
        vr4300_tlb_changed();
    }
    if (memcmp(ram[0], ram[1], VR4300_RAM)) return printf("FAIL RAM differs\n"), 1;
    if (trace) {
        for (unsigned l = 0; l < 1024; ++l)
            for (const vr4300_region *r = machine[0].cpu.code->record->list[l]; r; r = r->next) vr4300_regions_add(cpu[0].code->record, r);
        bool ok = vr4300_regions_save(cpu[0].code->record, trace);
        vr4300_code_free(cpu[0].code);
        return !ok;
    }
    uint64_t steps = cpu[0].steps, interpreted = cpu[0].code->interpreted;
    vr4300_code_free(cpu[0].code);
    printf("recompiled and interpreted the same: %u slices, %llu instructions, %llu of them interpreted; %.1f%% of the RSP's\n", slices,
           (unsigned long long)steps, (unsigned long long)interpreted, 100 * share);
    if (interpreted * 2 > steps) return printf("FAIL too little of it was recompiled\n"), 1;
    return 0;
}
