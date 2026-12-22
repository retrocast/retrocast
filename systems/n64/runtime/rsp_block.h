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
#define RSP_PAY(at, count) do { \
        if (__builtin_expect(s->clock + 3 * ((count) - 1) >= until, 0)) RSP_LEAVE(at, true); \
        s->clock += 3 * (count); \
    } while (0)

#endif
