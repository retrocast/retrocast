/* For recompiled VR4300 code (vr4300_recomp.c writes it). A block holds the
 * common case of each instruction; anything else (an access through the TLB
 * or to a register of the system, an exception, COP0) leaves before the
 * instruction, for the interpreter to run it. So a block can only do what the
 * interpreter does, or stop early.
 *
 * A stretch without a branch lies in one line of the code cache (a branch's
 * slot may be in the next). It pays its cycles at its start, if they fit
 * before c->until; one left early gives the rest back. A line either cache
 * misses is filled here if that fits too.
 *
 * Only a data line written back changes RAM. The stretch goes on: the code
 * cache still has its words. The next one finds its line stale (CACHED), or
 * missing: that is not filled once the page has changed (`written`: its
 * generation when the block was entered and its words were known). */
#ifndef VR4300_BLOCK_H
#define VR4300_BLOCK_H

#define VR4300_BLOCKS
#include "vr4300_code.h"
#include "vr4300_ops.h"

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define BE(w) w
#else
#define BE(w) ((uint32_t)(w) >> 24 | ((uint32_t)(w) >> 8 & 0xff00) | ((uint32_t)(w) << 8 & 0xff0000) | (uint32_t)(w) << 24)
#endif
#define RARELY(x) __builtin_expect(!!(x), 0)
#define PC(a) ((uint64_t)(int64_t)(int32_t)(a))

/* Go on at `target`; `left` instructions and their `time` were paid and not
 * run. One that waited for the last (`pending`) has done so: then after = 0. */
#define LEAVE(target, left, time, after, interpret) do { \
        c->cycles -= (time); \
        c->steps -= (left); \
        c->pending = (uint8_t)(after); \
        c->pc = (target); \
        c->next = c->pc + 4; \
        return (interpret); \
    } while (0)
/* The same before a delay slot, its branch done */
#define LEAVE_SLOT(at, target) do { \
        --c->cycles; \
        --c->steps; \
        c->pending = 0; \
        c->branch_pc = PC(at) - 4; \
        c->delay = true; \
        c->pc = PC(at); \
        c->next = (target); \
        return true; \
    } while (0)
/* Is the code at this address in the cache, with RAM's words (`page` is of RAM)? */
#define CACHED(at) (c->cache.same[(uint32_t)(at) >> 5 & (VR4300_LINES - 1)] == (page << 12 | VR4300_VALID))
/* A stretch of `count` instructions, `first` its first: `time` cycles without
 * the wait for the instruction before it and the FPU's, at most `most` with those */
#define PAY(at, first, count, time, most) do { \
        const unsigned wait = vr4300_waits(first, pending); \
        if (RARELY(c->cycles + wait + (most) > c->until) || \
            RARELY(!CACHED(at) && !(c->written[page] == written && vr4300_code_miss(c, at, page, wait + (most))))) LEAVE(PC(at), 0, 0, pending, true); \
        if (((at) & 31) + 4 * (count) > 32 && RARELY(!CACHED((at) + 4 * (count) - 4))) LEAVE(PC(at), 0, 0, pending, true); \
        c->cycles += (time) + wait; \
        c->steps += (count); \
    } while (0)
/* The same wait where a block is entered; the instruction from the cache, as RAM has it */
#define ENTRY_WAIT (pending && vr4300_waits((uint32_t)vr4300_be_read(c->cache.code[(uint32_t)c->pc >> 5 & (VR4300_LINES - 1)] + (c->pc & 31), 4), pending))

/* p: the data in the cache; l: its line; more: the cycles the stretch may still take beyond those it paid */
#define LINE(address, size, more, leave) \
    uint32_t o; \
    const bool direct = vr4300_kseg0(address, size, &o); \
    const unsigned l = o >> 4 & (VR4300_LINES - 1); \
    if (RARELY(!direct || c->cache.dtag[l] != vr4300_tag(o)) && !(direct && vr4300_data_miss(c, o, more))) leave; \
    uint8_t *const p = c->cache.data[l] + (o & 15)
#define USABLE(leave) if (RARELY(!(c->cop0[VR4300_STATUS] & (1 << 29)))) leave

#define LOAD(W, size, sign, more, leave) do { \
        const uint32_t w = W; \
        LINE(VR_RS + VR_IMM, size, more, leave); \
        VR_RT = vr4300_extend(vr4300_be_read(p, size), size, sign); \
        c->r[0] = 0; \
    } while (0)
#define STORE(W, size, more, leave) do { \
        const uint32_t w = W; \
        LINE(VR_RS + VR_IMM, size, more, leave); \
        c->cache.dirty[l] = true; \
        vr4300_be_write(p, size, VR_RT); \
    } while (0)
#define LOAD_FPU(W, size, more, leave) do { \
        const uint32_t w = W; \
        USABLE(leave); \
        LINE(VR_RS + VR_IMM, size, more, leave); \
        if (size == 4) vr4300_set_fpr32(c, (w >> 16) & 31, (uint32_t)vr4300_be_read(p, 4)); \
        else vr4300_set_fpr64(c, (w >> 16) & 31, vr4300_be_read(p, 8)); \
    } while (0)
#define STORE_FPU(W, size, more, leave) do { \
        const uint32_t w = W; \
        USABLE(leave); \
        LINE(VR_RS + VR_IMM, size, more, leave); \
        c->cache.dirty[l] = true; \
        vr4300_be_write(p, size, size == 4 ? vr4300_fpr32(c, (w >> 16) & 31) : vr4300_fpr64(c, (w >> 16) & 31)); \
    } while (0)
/* LWL and the like: any alignment */
#define LEFT_RIGHT(W, size, store, more, leave) do { \
        const uint32_t w = W; \
        LINE((VR_RS + VR_IMM) & ~(uint64_t)((size) - 1), size, more, leave); \
        (void)p; \
        if (store) vr4300_store_left_right(c, w); \
        else vr4300_load_left_right(c, w); \
    } while (0)
#define ADD_CHECKED(W, b, leave) do { \
        const uint32_t w = W; \
        if (RARELY(vr4300_add32_overflows((uint32_t)VR_RS, (uint32_t)(b)))) leave; \
        vr4300_execute(c, w); \
    } while (0)
#define MOVE_FPU(W, leave) do { \
        USABLE(leave); \
        vr4300_cop1_move(c, W); \
    } while (0)
/* An FPU instruction that can trap. An exception leaves with it done. */
#define FPU(W, at, slot, left, time, leave) do { \
        USABLE(leave); \
        c->pc = PC(at); \
        c->in_delay = (slot); \
        if (slot) c->branch_pc = PC(at) - 4; \
        c->next = 1; \
        vr4300_cop1(c, W); \
        if (RARELY(c->next != 1)) LEAVE(c->next, left, time, 0, false); \
    } while (0)

#endif
