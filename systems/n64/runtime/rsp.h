/* The RSP: a 32-bit MIPS core without multiply, exceptions or a TLB, and a
 * vector unit of eight 16-bit lanes. It runs from the SP's own 4 KB of IMEM
 * on its 4 KB of DMEM; COP0 is the SP's and the RDP's registers. */
#ifndef N64_RSP_H
#define N64_RSP_H

#include <stdint.h>

#include "rsp_time.h"

struct N64;

typedef struct rsp {
    uint32_t r[32];
    uint32_t pc, next;              /* 12 bits; next is the instruction after pc (delay slots) */
    uint16_t v[32][8];              /* lane 0 is the first in memory */
    uint16_t acch[8], accm[8], accl[8];
    /* the flags, one per lane, 0 or 1: VCO, VCC (low and high halves), VCE */
    uint16_t vcol[8], vcoh[8], vccl[8], vcch[8], vce[8];
    uint16_t div_in, div_out;       /* VRCP's and VRSQ's double-precision halves */
    uint32_t div_high;              /* VRCPH/VRSQH gave a high half */
    uint64_t clock;                 /* when the next instruction starts, in half CPU cycles */
    uint32_t at;                    /* the pipeline: its state's number (rsp_time.h) */
    uint32_t turn;                  /* pc is the slot of a branch taken to an even (1) or odd (2) word */
    rsp_pipe pipe;                  /* that state itself, in a save state only */
} rsp;

void rsp_init(void);                /* fills the reciprocal tables */
void rsp_set_pc(rsp *s, uint32_t pc);  /* and the pipeline empties */
/* Run until halted or until the time given (in half CPU cycles). */
void rsp_run(struct N64 *n, uint64_t until);

/* The machine's side (n64.c): COP0 registers 0-15, and BREAK's status bits. */
uint32_t n64_rsp_cop0_read(struct N64 *n, unsigned r);
void n64_rsp_cop0_write(struct N64 *n, unsigned r, uint32_t v);
void n64_rsp_break(struct N64 *n);

#endif
