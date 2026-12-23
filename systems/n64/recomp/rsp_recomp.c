/* Each region of RSP code becomes a C function with a label per
 * instruction, as the CPU's do (cpu/vr4300/vr4300_recomp.c); the bodies are
 * the interpreter's (runtime/rsp_ops.h). The RSP has no exceptions and its
 * code does not change while it runs, so nothing has to leave early: only a
 * branch with another branch or BREAK in its delay slot is left to the
 * interpreter. */
#include "rsp_recomp.h"

#include <string.h>

#include "rsp_code.h"

enum { MOST_INSTRUCTIONS = 24 };                /* the RSP runs 85 at a time at most */

typedef struct {
    const vr4300_region *r;
    int flow[1024];
    bool runs[1024];       /* reached other than as a delay slot, and not left out */
    bool head[1024];       /* a stretch starts here */
    unsigned count[1024];  /* instructions from here to the stretch's end */
} Code;

static bool branches(int flow) { return flow != RSP_PLAIN && flow < RSP_COP0; }

static void analyse(Code *k, const vr4300_region *r)
{
    memset(k, 0, sizeof *k);
    k->r = r;
    for (unsigned i = 0; i < 1024; ++i) if (r->known[i]) k->flow[i] = rsp_flow(r->word[i]);
    for (unsigned i = 0; i < 1024; ++i) {
        if (!r->known[i]) continue;
        unsigned to = k->flow[i] == RSP_BRANCH ? (i + 1 + (uint32_t)(int16_t)r->word[i]) & 1023 : r->word[i] & 1023;
        if (k->flow[i] == RSP_BRANCH || k->flow[i] == RSP_JUMP || k->flow[i] == RSP_CALL) k->head[to] = r->known[to];
    }
    for (unsigned i = 0; i < 1024; ++i) {
        if (!r->known[i]) continue;
        bool slot = i && k->runs[i - 1] && branches(k->flow[i - 1]);
        k->runs[i] = !slot || k->head[i];
        if (branches(k->flow[i]) && (i == 1023 || !r->known[i + 1] || !rsp_slot(r->word[i + 1]))) k->runs[i] = false;
        if (!i || !k->runs[i - 1] || k->flow[i - 1] != RSP_PLAIN) k->head[i] = true;
    }
    for (unsigned i = 0, n = 0; i < 1024; ++i) {                 /* cut the long stretches */
        n = !k->runs[i] || k->head[i] ? 1 : n + 1;
        if (n <= MOST_INSTRUCTIONS) continue;
        k->head[i] = true;
        n = 1;
    }
    for (int i = 1023; i >= 0; --i) {
        if (!k->runs[i]) continue;
        k->count[i] = 1 + branches(k->flow[i]);
        if (k->flow[i] == RSP_PLAIN && i < 1023 && k->runs[i + 1] && !k->head[i + 1]) k->count[i] += k->count[i + 1];
    }
}

static void go(Buf *o, const Code *k, unsigned to)
{
    to &= 1023;
    if (k->count[to] && k->head[to]) bprintf(o, "goto l_%u;\n", to);
    else bprintf(o, "RSP_LEAVE(0x%03X, false);\n", to * 4);
}

static void cop0(Buf *o, uint32_t w)
{
    unsigned rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 15;
    if (rs == 4) bprintf(o, "    n64_rsp_cop0_write(n, %u, s->r[%u]);\n", rd, rt);
    else if (rs == 0 && rt) bprintf(o, "    s->r[%u] = n64_rsp_cop0_read(n, %u);\n", rt, rd);
    else if (rs == 0) bprintf(o, "    n64_rsp_cop0_read(n, %u);\n", rd);
}

/* A write to COP0 may halt the RSP. */
static bool may_halt(uint32_t w) { return rsp_flow(w) == RSP_COP0 && (w >> 21 & 31) == 4; }

static void slot(Buf *o, uint32_t w)
{
    if (rsp_flow(w) == RSP_COP0) cop0(o, w);
    else bprintf(o, "    rsp_plain(n, 0x%08X);\n", (unsigned)w);
}

static void instruction(Buf *o, const Code *k, unsigned i)
{
    uint32_t w = k->r->word[i];
    unsigned rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, link = (4 * i + 8) & 0xfff;
    switch (k->flow[i]) {
    case RSP_PLAIN:
        bprintf(o, "    rsp_plain(n, 0x%08X);\n", (unsigned)w);
        if (k->count[i] > 1) return;
        break;
    case RSP_COP0:
        cop0(o, w);
        if (may_halt(w)) bprintf(o, "    if (n->sp_status & 1) RSP_LEAVE(0x%03X, false);\n", (4 * i + 4) & 0xffc);
        break;
    case RSP_BREAK:
        bprintf(o, "    n64_rsp_break(n);\n    RSP_LEAVE(0x%03X, false);\n", (4 * i + 4) & 0xffc);
        return;
    case RSP_BRANCH:
        bprintf(o, "    {\n        const bool taken = rsp_taken(s, 0x%08X);\n", (unsigned)w);
        if (w >> 26 == 1 && rt & 16) bprintf(o, "        s->r[31] = 0x%03X;\n", link);
        slot(o, k->r->word[i + 1]);
        bprintf(o, "        if (taken) RSP_TURN(%u);\n", (i + 1 + (uint32_t)(int16_t)w) & 1);
        if (may_halt(k->r->word[i + 1]))
            bprintf(o, "        if (n->sp_status & 1) RSP_LEAVE(taken ? 0x%03X : 0x%03X, false);\n",
                    4 * ((i + 1 + (uint32_t)(int16_t)w) & 1023), (4 * i + 8) & 0xffc);
        bprintf(o, "        if (taken) ");
        go(o, k, i + 1 + (uint32_t)(int16_t)w);
        bprintf(o, "        ");
        go(o, k, i + 2);
        bprintf(o, "    }\n");
        return;
    case RSP_JUMP: case RSP_CALL:
        if (k->flow[i] == RSP_CALL) bprintf(o, "    s->r[31] = 0x%03X;\n", link);
        slot(o, k->r->word[i + 1]);
        bprintf(o, "    RSP_TURN(%u);\n", (unsigned)(w & 1));
        if (may_halt(k->r->word[i + 1])) bprintf(o, "    if (n->sp_status & 1) RSP_LEAVE(0x%03X, false);\n", 4 * (w & 1023));
        bprintf(o, "    ");
        go(o, k, w & 1023);
        return;
    default:                                                     /* JR, JALR */
        bprintf(o, "    pc = s->r[%u] & 0xffc;\n", rs);
        if (k->flow[i] == RSP_CALL_REGISTER && rd) bprintf(o, "    s->r[%u] = 0x%03X;\n", rd, link);
        slot(o, k->r->word[i + 1]);
        bprintf(o, "    RSP_TURN(pc >> 2 & 1);\n");
        bprintf(o, may_halt(k->r->word[i + 1]) ? "    RSP_LEAVE(pc, false);\n" : "    goto enter;\n");
        return;
    }
    bprintf(o, "    ");
    go(o, k, i + 1);
}

static void function(Buf *o, const vr4300_region *r, const char *name, bool entry[1024])
{
    static Code code;
    Code *k = &code;
    analyse(k, r);
    unsigned first = 1024, last = 0;
    for (unsigned i = 0; i < 1024; ++i) {
        entry[i] = k->count[i] != 0;
        if (!entry[i]) continue;
        if (first > i) first = i;
        last = i;
    }
    bprintf(o, "bool %s(N64 *n, uint64_t until)\n{\n", name);
    if (first > last) {
        bprintf(o, "    (void)n;\n    (void)until;\n    return true;\n}\n\n");
        return;
    }
    bprintf(o, "    rsp *const s = &n->rsp;\n    static const uint8_t left[%u] = {", last - first + 1);
    for (unsigned i = first; i <= last; ++i) bprintf(o, "%s%u,", (i - first) % 24 ? "" : "\n        ", k->count[i]);
    bprintf(o, "\n    };\n    static rsp_timed time[%u];\n    rsp_timed *t;\n    uint32_t pc = s->pc, at;\n    goto enter;\nenter:\n    at = (pc >> 2) - %u;\n", last - first + 1, first);
    bprintf(o, "    if (at >= %u || !left[at]) RSP_LEAVE(pc, false);\n    RSP_PAY(time[at], pc, left[at]);\n    switch (at + %u) {\n", last - first + 1, first);
    for (unsigned i = first; i <= last; ++i) if (k->count[i]) bprintf(o, "    case %u: goto i_%u;\n", i, i);
    bprintf(o, "    default: __builtin_unreachable();\n    }\n");
    for (unsigned i = first; i <= last; ++i) {
        if (!k->count[i]) continue;
        if (k->head[i]) bprintf(o, "l_%u: __attribute__((unused));\n    RSP_PAY(time[%u], 0x%03X, %u);\n", i, i - first, 4 * i, k->count[i]);
        bprintf(o, "i_%u: /* %03X */\n", i, 4 * i);
        instruction(o, k, i);
    }
    bprintf(o, "}\n\n");
}

const vr4300_emitter rsp_recomp = {"rsp_block", "N64 *n, uint64_t until", function};
