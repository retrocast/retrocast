/* Recompiled RSP microcode at run time, as the CPU's is (vr4300_code.h): a
 * region of IMEM's code carries its words and runs only while IMEM holds
 * them. IMEM changes between two calls of rsp_run, never inside one. */
#ifndef N64_RSP_CODE_H
#define N64_RSP_CODE_H

#include "rsp_kinds.h"
#include "rsp_time.h"
#include "vr4300_code.h"

struct N64;

enum { RSP_PAGE = 0x04001000 };                 /* the regions' page in traces: IMEM's address */

/* Runs from rsp.pc. False: go on at rsp.pc; true: the interpreter goes first (or the time is up). */
typedef bool (*rsp_block)(struct N64 *n, uint64_t until);

typedef struct rsp_program {
    vr4300_program code;                        /* its tables; no blocks */
    const rsp_block *block;
} rsp_program;

typedef struct rsp_code {
    const rsp_program *program;                 /* NULL: none */
    uint32_t written;                           /* raised when IMEM changes */
    struct { uint32_t written, region; rsp_block block; } at[1024];  /* by pc; written: IMEM's when looked up */
    struct { uint32_t written, region; bool holds; } looked[64];  /* by region: whether IMEM held it then */
    vr4300_regions *record;                     /* where interpreted code goes, or NULL */
    uint32_t seen[1024];                        /* recording: `written` when this word's code was recorded */
    struct { rsp_timed time; uint32_t word; rsp_kind kind; } step[1024];  /* the interpreter's, by pc; kind: NULL if step() decodes it */
    uint64_t interpreted, ran;                  /* instructions */
} rsp_code;

/* IMEM may hold other words now. */
void rsp_code_changed(struct N64 *n);
/* The recompiled code at rsp.pc, or NULL. */
rsp_block rsp_code_at(struct N64 *n);

/* What an instruction does to the flow of the code */
enum { RSP_PLAIN, RSP_BRANCH, RSP_JUMP, RSP_CALL, RSP_RETURN, RSP_CALL_REGISTER, RSP_COP0, RSP_BREAK };
int rsp_flow(uint32_t word);
bool rsp_slot(uint32_t word);                   /* recompiled in a delay slot */

/* A region as recompiled code runs it: in stretches without a branch, each paid for at its start */
typedef struct rsp_shape {
    uint32_t word[1024];
    uint8_t flow[1024];
    uint8_t head[1024];                         /* a stretch starts here */
    uint8_t count[1024];                        /* instructions from here to the stretch's end; 0: not run from here */
} rsp_shape;
void rsp_shape_of(rsp_shape *k, const vr4300_region *r);

#endif
