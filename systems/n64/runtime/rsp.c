/* The RSP's interpreter: the branches, COP0 and BREAK; the other
 * instructions are in rsp_ops.h. */
#include "rsp_block.h"
#include "rsp_ops.h"

uint16_t rsp_reciprocal[512], rsp_inverse_root[512];

void rsp_init(void)
{
    rsp_reciprocal[0] = 0xffff;
    for (uint32_t i = 1; i < 512; ++i)
        rsp_reciprocal[i] = (uint16_t)((((uint64_t)1 << 34) / (i + 512) + 1) >> 8);
    for (uint32_t i = 0; i < 512; ++i) {
        uint64_t a = (i + 512) >> (i & 1), b = 1 << 17;          /* the largest b below 2^22 / sqrt(a) */
        for (uint64_t bit = 1 << 16; bit; bit >>= 1)
            if (a * (b + bit) * (b + bit) < (uint64_t)1 << 44) b += bit;
        rsp_inverse_root[i] = (uint16_t)(b >> 1);
    }
}

void rsp_set_pc(rsp *s, uint32_t pc)
{
    s->pc = pc & 0xffc;
    s->next = (s->pc + 4) & 0xffc;
    s->at = s->turn = 0;
}

static void step(N64 *n)
{
    rsp *s = &n->rsp;
    uint32_t pc = s->pc, op = rsp_word(n, pc);
    rsp_timed *t = &n->rsp_code.step[pc >> 2].time;
    if (n->rsp_code.step[pc >> 2].word != op || !t->in) {
        const int flow = rsp_flow(op);
        n->rsp_code.step[pc >> 2].word = op;
        n->rsp_code.step[pc >> 2].kind = flow == RSP_PLAIN && op >> 26 != 1 ? rsp_kind_of(op) : NULL;
        t->in = 0;
    }
    if (t->in != s->at + 1) rsp_time(n, t, pc, 1);
    s->clock += t->cycles;
    s->at = t->out;
    const uint32_t turn = s->turn;
    s->turn = 0;
    const rsp_kind kind = n->rsp_code.step[pc >> 2].kind;
    if (kind) {
        s->pc = s->next;
        s->next = (s->next + 4) & 0xffc;
        kind(n, op);
        if (turn) RSP_TURN(turn - 1);
        return;
    }
    unsigned rs = op >> 21 & 31, rt = op >> 16 & 31, rd = op >> 11 & 31;
    uint32_t a = s->r[rs], b = s->r[rt], link = (pc + 8) & 0xfff;
    s->pc = s->next;
    s->next = (s->next + 4) & 0xffc;
#define BRANCH(to) (s->next = (to) & 0xffc, s->turn = 1 + (s->next >> 2 & 1))
    switch (op >> 26) {
    case 0x00:
        if ((op & 0x3f) == 0x0d) {
            n64_rsp_break(n);
        } else if ((op & 0x3e) == 0x08) {                        /* JR, JALR */
            BRANCH(a);
            if ((op & 1) && rd) s->r[rd] = link;
        }
        break;
    case 0x02: BRANCH(op << 2); break;
    case 0x03: s->r[31] = link; BRANCH(op << 2); break;
    case 0x01:
        if (rt & 0x0e) break;
        /* fall through */
    case 0x04: case 0x05: case 0x06: case 0x07:
        if (rsp_taken(s, op)) BRANCH(pc + 4 + ((uint32_t)(int16_t)op << 2));
        if (op >> 26 == 1 && (rt & 0x10)) s->r[31] = link;
        break;
    case 0x10:
        if (rs == 4) n64_rsp_cop0_write(n, rd & 15, b);
        else if (rs == 0) {
            uint32_t v = n64_rsp_cop0_read(n, rd & 15);
            if (rt) s->r[rt] = v;
        }
        break;
    }
#undef BRANCH
    if (turn) RSP_TURN(turn - 1);
}

void rsp_run(N64 *n, uint64_t until)
{
    rsp *s = &n->rsp;
    rsp_code *c = &n->rsp_code;
    bool code = c->program || c->record;
    while (!(n->sp_status & 1) && s->clock < until) {
        if (code && !s->turn) {
            rsp_block block = rsp_code_at(n);
            if (block) {
                if (!block(n, until) || s->clock >= until) continue;
                /* The stretch's last instruction starts outside this slice.
                 * Retrying at each remaining instruction cannot fit it. */
                code = false;
            }
        }
        ++c->interpreted;
        ++c->ran;
        step(n);
    }
}
