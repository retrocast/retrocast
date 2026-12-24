/* For recompiled RSP code (recomp/rsp_recomp.c writes it). A stretch without
 * a branch pays its cycles at its start, if all its instructions start before
 * `until`; what does not fit is the interpreter's. COP0 and BREAK end a
 * stretch, so they see the clock the interpreter has there. */
#ifndef N64_RSP_BLOCK_H
#define N64_RSP_BLOCK_H

#include "rsp_ops.h"

#define RSP_LEAVE(to, interpret) do { \
        s->pc = (to); \
        s->next = (s->pc + 4) & 0xffc; \
        return (interpret); \
    } while (0)
/* t: the stretch's own time */
#define RSP_PAY(time, start, count) do { \
        t = &(time); \
        if (__builtin_expect(t->in != s->at + 1, 0)) rsp_time_block(n, t, start, count); \
        if (__builtin_expect(s->clock + t->before >= until, 0)) RSP_LEAVE(start, true); \
        s->clock += t->cycles; \
        s->at = t->out; \
        n->rsp_code.ran += (count); \
    } while (0)
/* The cycle a taken branch loses, after its slot */
#define RSP_TURN(odd) do { \
        if (__builtin_expect(!t->turned[odd], 0)) rsp_time_turned(t, odd); \
        s->at = t->turned[odd] - 1; \
        s->clock += RSP_CYCLE; \
    } while (0)

#endif
