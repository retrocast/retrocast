/* How long RSP instructions take: a scalar and a vector instruction side by
 * side, the waits for registers and DMEM, and a taken branch's lost cycle.
 *
 * That depends on the few instructions before (rsp_pipe). Each such state
 * gets a number, and code remembers what it did from the last one it was
 * entered with: the cycles and the next state's number. The interpreter
 * and recompiled code (rsp_block.h) share it, so they agree. */
#ifndef N64_RSP_TIME_H
#define N64_RSP_TIME_H

#include <stdbool.h>
#include <stdint.h>

struct N64;

/* The last cycles' instructions: [0] is the last cycle's. No padding: compared as bytes. */
typedef struct rsp_pipe {
    uint64_t wrote[4];              /* registers not to be had yet: r0-r31, then v0-v31 */
    uint8_t load[4];
    uint8_t open;                   /* another instruction may go beside the last: 1, it is scalar; 2, vector; 0: none may */
    uint8_t group, control, store;  /* of an open one: MTC2, LTV or VNOP; the flag registers written; a store */
    uint8_t single;                 /* the next goes alone */
    uint8_t zero[7];
} rsp_pipe;

typedef struct rsp_timed {
    uint32_t in, out;               /* states' numbers; in and turned: plus 1, 0: none yet */
    uint32_t turned[2];             /* out after a taken branch, to an even or an odd word */
    uint16_t before, cycles;        /* until its last instruction starts, and all; in half CPU cycles */
} rsp_timed;

enum { RSP_CYCLE = 3 };             /* in half CPU cycles */

/* `count` instructions of IMEM from pc on, entered as n->rsp.at says */
void rsp_time(const struct N64 *n, rsp_timed *t, uint32_t pc, unsigned count);
/* Only for generated code's entries, one per stretch: known by their addresses, so before others may have those, forget. */
void rsp_time_block(const struct N64 *n, rsp_timed *t, uint32_t pc, unsigned count);
void rsp_time_forget(void);
void rsp_time_turned(rsp_timed *t, bool odd);

/* For save states: a state's number is this run's own. 0 is always the empty pipeline. */
rsp_pipe rsp_pipe_of(uint32_t number);
uint32_t rsp_pipe_number(const rsp_pipe *p);

#endif
