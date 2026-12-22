/* For recompiled VR4300 code (vr4300_recomp.c writes it). A block holds the
 * common case of each instruction; anything else (an access outside RAM, a
 * store into the code's own page, an exception, COP0) leaves before the
 * instruction, for the interpreter to run it. So a block can only do what
 * the interpreter does, or stop early.
 *
 * A stretch without a branch pays its cycles at its start, if they fit
 * before c->until; one left early gives the rest back. */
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

/* Go on at `target`; `left` instructions were paid and not run. */
#define LEAVE(target, left, interpret) do { \
        c->cycles -= (left); \
        c->steps -= (left); \
        c->pc = (target); \
        c->next = c->pc + 4; \
        return (interpret); \
    } while (0)
/* The same before a delay slot, its branch done */
#define LEAVE_SLOT(at, target) do { \
        --c->cycles; \
        --c->steps; \
        c->branch_pc = PC(at) - 4; \
        c->delay = true; \
        c->pc = PC(at); \
        c->next = (target); \
        return true; \
    } while (0)
/* A stretch of `count` instructions, at most `most` cycles */
#define PAY(at, count, most) do { \
        if (RARELY(c->cycles + (most) > c->until)) LEAVE(PC(at), 0, true); \
        c->cycles += (count); \
        c->steps += (count); \
    } while (0)

#define RAM(w, size, leave) \
    uint32_t o; \
    if (RARELY(!vr4300_ram(VR_RS + VR_IMM, size, &o))) leave
#define OWN(leave) if (RARELY(o >> 12 == page)) leave
#define USABLE(leave) if (RARELY(!(c->cop0[VR4300_STATUS] & (1 << 29)))) leave

#define LOAD(W, size, sign, leave) do { \
        const uint32_t w = W; \
        RAM(w, size, leave); \
        VR_RT = vr4300_extend(vr4300_ram_read(c, o, size), size, sign); \
        c->r[0] = 0; \
    } while (0)
#define STORE(W, size, leave) do { \
        const uint32_t w = W; \
        RAM(w, size, leave); \
        OWN(leave); \
        vr4300_ram_write(c, o, size, VR_RT); \
    } while (0)
#define LOAD_FPU(W, size, leave) do { \
        const uint32_t w = W; \
        USABLE(leave); \
        RAM(w, size, leave); \
        if (size == 4) vr4300_set_fpr32(c, (w >> 16) & 31, (uint32_t)vr4300_ram_read(c, o, 4)); \
        else vr4300_set_fpr64(c, (w >> 16) & 31, vr4300_ram_read(c, o, 8)); \
    } while (0)
#define STORE_FPU(W, size, leave) do { \
        const uint32_t w = W; \
        USABLE(leave); \
        RAM(w, size, leave); \
        OWN(leave); \
        vr4300_ram_write(c, o, size, size == 4 ? vr4300_fpr32(c, (w >> 16) & 31) : vr4300_fpr64(c, (w >> 16) & 31)); \
    } while (0)
/* LWL and the like: any alignment */
#define LEFT_RIGHT(W, size, store, leave) do { \
        const uint32_t w = W; \
        uint32_t o; \
        if (RARELY(!vr4300_ram((VR_RS + VR_IMM) & ~(uint64_t)((size) - 1), size, &o))) leave; \
        if (store) { \
            OWN(leave); \
            vr4300_store_left_right(c, w); \
        } else { \
            vr4300_load_left_right(c, w); \
        } \
    } while (0)
#define CACHE(W, leave) do { \
        const uint32_t w = W; \
        RAM(w, 4, leave); \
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
#define FPU(W, at, slot, left, leave) do { \
        USABLE(leave); \
        c->pc = PC(at); \
        c->in_delay = (slot); \
        if (slot) c->branch_pc = PC(at) - 4; \
        c->next = 1; \
        vr4300_cop1(c, W); \
        if (RARELY(c->next != 1)) LEAVE(c->next, left, false); \
    } while (0)

#endif
