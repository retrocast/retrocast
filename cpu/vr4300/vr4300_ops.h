/* The VR4300's instructions, written once. vr4300_execute runs one
 * instruction word: the interpreter passes the word it fetched; recompiled
 * code passes the word as a constant, so the compiler keeps only that
 * instruction's case. The PC is never named here except through c->pc
 * (this instruction's address) and the branch helpers, which set
 * c->next and c->after the same way in both. Coprocessors, exceptions
 * and memory translation are out of line, in vr4300.c. */
#ifndef VR4300_OPS_H
#define VR4300_OPS_H

#include <string.h>

#include "vr4300.h"

#ifdef VR4300_BLOCKS  /* recompiled code runs in kernel mode only (vr4300_code.c) */
#define vr4300_kernel64_ok(c) true
#endif

#define VR_RS c->r[(w >> 21) & 31]
#define VR_RT c->r[(w >> 16) & 31]
#define VR_RD c->r[(w >> 11) & 31]
#define VR_SA ((w >> 6) & 31)
#define VR_IMM ((uint64_t)(int64_t)(int16_t)w)
#define VR_UIMM ((uint64_t)(w & 0xffff))

static inline uint64_t vr4300_sx32(uint64_t v) { return (uint64_t)(int64_t)(int32_t)(uint32_t)v; }

/* -- memory without translation ---------------------------------------- */

/* In kernel mode with 32-bit addresses kseg0 needs no translation, and with
 * K0 as every game leaves it, it is cached. vr4300_kseg0 gives the physical
 * address, or false for any other (the TLB, kseg1, an error, not aligned). */
static inline bool vr4300_direct(const vr4300 *c)
{
    uint32_t s = (uint32_t)c->cop0[VR4300_STATUS];
    return !(s & 0x80) && ((s & 6) || !(s & 0x18));              /* KX; EXL and ERL; KSU */
}

static inline bool vr4300_k0_cached(const vr4300 *c) { return (c->cop0[VR4300_CONFIG] & 7) != 2; }

static inline bool vr4300_kseg0(uint64_t address, unsigned size, uint32_t *physical)
{
    uint64_t a = address - 0xffffffff80000000ull;
    *physical = (uint32_t)a;
    return !(a & (~0x1fffffffull | (size - 1)));
}

static inline uint32_t vr4300_tag(uint32_t physical) { return (physical & 0xfffff000u) | VR4300_VALID; }

static inline uint64_t vr4300_be_read(const uint8_t *p, unsigned size)
{
    uint64_t v = 0;
    for (unsigned i = 0; i < size; ++i) v = v << 8 | p[i];
    return v;
}

static inline void vr4300_be_write(uint8_t *p, unsigned size, uint64_t v)
{
    for (unsigned i = size; i-- > 0; v >>= 8) p[i] = (uint8_t)v;
}

/* -- FPU registers ------------------------------------------------------ */

/* Register access by the FR bit, as the console does it: a 32-bit read of
 * an odd register with FR clear is the high half of the even one for moves
 * (MFC1, MTC1, LWC1, SWC1); arithmetic reads fs from the even register,
 * and ft and fd by their own number. */
static inline bool vr4300_fr(const vr4300 *c) { return c->cop0[VR4300_STATUS] & (1 << 26); }

static inline uint32_t vr4300_fpr32(const vr4300 *c, unsigned n)
{
    if (vr4300_fr(c)) return (uint32_t)c->fpr[n];
    return (uint32_t)(c->fpr[n & ~1u] >> (n & 1 ? 32 : 0));
}

static inline void vr4300_set_fpr32(vr4300 *c, unsigned n, uint32_t v)
{
    if (vr4300_fr(c)) {
        c->fpr[n] = (c->fpr[n] & 0xffffffff00000000ull) | v;
    } else if (n & 1) {
        c->fpr[n & ~1u] = (c->fpr[n & ~1u] & 0xffffffffull) | (uint64_t)v << 32;
    } else {
        c->fpr[n] = (c->fpr[n] & 0xffffffff00000000ull) | v;
    }
}

static inline uint64_t vr4300_fpr64(const vr4300 *c, unsigned n) { return c->fpr[vr4300_fr(c) ? n : n & ~1u]; }
static inline void vr4300_set_fpr64(vr4300 *c, unsigned n, uint64_t v) { c->fpr[vr4300_fr(c) ? n : n & ~1u] = v; }

/* MFC1, DMFC1, MTC1, DMTC1 (the FPU is known to be usable) */
static inline void vr4300_cop1_move(vr4300 *c, uint32_t w)
{
    unsigned fs = (w >> 11) & 31;
    switch ((w >> 21) & 31) {
    case 0x00: VR_RT = vr4300_sx32(vr4300_fpr32(c, fs)); break;
    case 0x01: VR_RT = vr4300_fpr64(c, fs); break;
    case 0x04: vr4300_set_fpr32(c, fs, (uint32_t)VR_RT); break;
    default: vr4300_set_fpr64(c, fs, VR_RT); break;
    }
    c->r[0] = 0;
}

/* -- branches ----------------------------------------------------------- */

/* A branch's delay slot runs next whether or not it is taken; a likely
 * branch not taken skips it. A branch counts from the address the PC holds
 * when it runs, c->next: pc + 4, or the outer target when it sits in
 * another branch's delay slot. */
static inline void vr4300_branch(vr4300 *c, bool taken, bool likely, uint64_t target)
{
    if (taken) {
        c->after = target;
        c->delay = true;
        c->branch_pc = c->pc;
    } else if (likely) {
        c->next = c->after;
        c->after += 4;
        vr4300_advance(c, 1);                                    /* the slot passes through the pipeline all the same */
    } else {
        c->delay = true;
        c->branch_pc = c->pc;
    }
}

/* Is this branch taken? BEQ, BNE, BLEZ, BGTZ and REGIMM's, likely or not. */
static inline bool vr4300_taken(uint64_t rs, uint64_t rt, uint32_t w)
{
    switch (w >> 26) {
    case 0x01: return (w >> 16) & 1 ? (int64_t)rs >= 0 : (int64_t)rs < 0;                    /* BGEZ, BLTZ */
    case 0x04: case 0x14: return rs == rt;
    case 0x05: case 0x15: return rs != rt;
    case 0x06: case 0x16: return (int64_t)rs <= 0;
    default: return (int64_t)rs > 0;                                                         /* BGTZ */
    }
}

static inline uint64_t vr4300_branch_target(const vr4300 *c, uint32_t w)
{
    return c->next + (VR_IMM << 2);
}

/* For recompiled code: fill the missing line with this data in RAM (its kseg0
 * address), or code. False: not done, as it and `more` cycles do not fit before
 * c->until, or it is not in RAM, or the code's line is there and holds old words. */
bool vr4300_data_miss(vr4300 *c, uint32_t physical, unsigned more);
bool vr4300_code_miss(vr4300 *c, uint32_t address, uint32_t page, unsigned more);
void vr4300_store_left_right(vr4300 *c, uint32_t w);
void vr4300_load_left_right(vr4300 *c, uint32_t w);
void vr4300_load_linked(vr4300 *c, uint32_t w);
void vr4300_store_conditional(vr4300 *c, uint32_t w);
void vr4300_cache(vr4300 *c, uint32_t w);
void vr4300_cop_load_store(vr4300 *c, uint32_t w);

static inline bool vr4300_add32_overflows(uint32_t a, uint32_t b)
{
    uint32_t sum = a + b;
    return (~(a ^ b) & (a ^ sum)) >> 31;
}

static inline bool vr4300_add64_overflows(uint64_t a, uint64_t b)
{
    uint64_t sum = a + b;
    return (~(a ^ b) & (a ^ sum)) >> 63;
}

/* The recompiler passes a constant instruction. Keep its one operation
 * even in large regions where GCC would call the full decoder. */
#ifdef VR4300_BLOCKS
__attribute__((always_inline))
#endif
static inline void vr4300_special(vr4300 *c, uint32_t w)
{
    uint64_t rs = VR_RS, rt = VR_RT;
    switch (w & 63) {
    case 0x00: VR_RD = vr4300_sx32((uint32_t)rt << VR_SA); break;                            /* SLL */
    case 0x02: VR_RD = vr4300_sx32((uint32_t)rt >> VR_SA); break;                            /* SRL */
    case 0x03: VR_RD = vr4300_sx32((uint64_t)((int64_t)rt >> VR_SA)); break;                 /* SRA */
    case 0x04: VR_RD = vr4300_sx32((uint32_t)rt << (rs & 31)); break;                        /* SLLV */
    case 0x06: VR_RD = vr4300_sx32((uint32_t)rt >> (rs & 31)); break;                        /* SRLV */
    case 0x07: VR_RD = vr4300_sx32((uint64_t)((int64_t)rt >> (rs & 31))); break;             /* SRAV */
    case 0x08: vr4300_branch(c, true, false, rs); break;                                     /* JR */
    case 0x09: VR_RD = c->next + 4; vr4300_branch(c, true, false, rs); break;                  /* JALR */
    case 0x0c: vr4300_exception(c, VR4300_EXC_SYS, 0); break;                                /* SYSCALL */
    case 0x0d: vr4300_exception(c, VR4300_EXC_BP, 0); break;                                 /* BREAK */
    case 0x0f: break;                                                                        /* SYNC */
    case 0x10: VR_RD = c->hi; break;                                                         /* MFHI */
    case 0x11: c->hi = rs; break;                                                            /* MTHI */
    case 0x12: VR_RD = c->lo; break;                                                         /* MFLO */
    case 0x13: c->lo = rs; break;                                                            /* MTLO */
    case 0x18: {                                                                             /* MULT */
        /* operands not sign-extended give the console's 64 by 35-bit product */
        uint64_t p = rs * (uint64_t)((int64_t)(rt << 29) >> 29);  /* unsigned: the same low 64 bits, no overflow */
        c->lo = vr4300_sx32(p);
        c->hi = vr4300_sx32(p >> 32);
        vr4300_advance(c, 4);
        break;
    }
    case 0x19: {                                                                             /* MULTU */
        uint64_t p = (uint64_t)(uint32_t)rs * (uint32_t)rt;
        c->lo = vr4300_sx32(p);
        c->hi = vr4300_sx32(p >> 32);
        vr4300_advance(c, 4);
        break;
    }
    case 0x1a:                                                                               /* DIV */
        if ((int64_t)rt) {
            int64_t a = (int32_t)rs;
            c->lo = vr4300_sx32((uint64_t)(a / (int64_t)rt));
            c->hi = vr4300_sx32((uint64_t)(a % (int64_t)rt));
        } else {
            c->lo = (int32_t)rs < 0 ? 1 : UINT64_MAX;
            c->hi = vr4300_sx32(rs);
        }
        vr4300_advance(c, 36);
        break;
    case 0x1b:                                                                               /* DIVU */
        if ((uint32_t)rt) {
            c->lo = vr4300_sx32((uint32_t)rs / (uint32_t)rt);
            c->hi = vr4300_sx32((uint32_t)rs % (uint32_t)rt);
        } else {
            c->lo = UINT64_MAX;
            c->hi = vr4300_sx32(rs);
        }
        vr4300_advance(c, 36);
        break;
    case 0x20:                                                                               /* ADD */
        if (vr4300_add32_overflows((uint32_t)rs, (uint32_t)rt)) vr4300_exception(c, VR4300_EXC_OV, 0);
        else VR_RD = vr4300_sx32((uint32_t)rs + (uint32_t)rt);
        break;
    case 0x21: VR_RD = vr4300_sx32((uint32_t)rs + (uint32_t)rt); break;                      /* ADDU */
    case 0x22:                                                                               /* SUB */
        if ((((uint32_t)rs ^ (uint32_t)rt) & ((uint32_t)rs ^ ((uint32_t)rs - (uint32_t)rt))) >> 31)
            vr4300_exception(c, VR4300_EXC_OV, 0);
        else VR_RD = vr4300_sx32((uint32_t)rs - (uint32_t)rt);
        break;
    case 0x23: VR_RD = vr4300_sx32((uint32_t)rs - (uint32_t)rt); break;                      /* SUBU */
    case 0x24: VR_RD = rs & rt; break;                                                       /* AND */
    case 0x25: VR_RD = rs | rt; break;                                                       /* OR */
    case 0x26: VR_RD = rs ^ rt; break;                                                       /* XOR */
    case 0x27: VR_RD = ~(rs | rt); break;                                                    /* NOR */
    case 0x2a: VR_RD = (int64_t)rs < (int64_t)rt; break;                                     /* SLT */
    case 0x2b: VR_RD = rs < rt; break;                                                       /* SLTU */
    case 0x30: if ((int64_t)rs >= (int64_t)rt) vr4300_exception(c, VR4300_EXC_TR, 0); break; /* TGE */
    case 0x31: if (rs >= rt) vr4300_exception(c, VR4300_EXC_TR, 0); break;                   /* TGEU */
    case 0x32: if ((int64_t)rs < (int64_t)rt) vr4300_exception(c, VR4300_EXC_TR, 0); break;  /* TLT */
    case 0x33: if (rs < rt) vr4300_exception(c, VR4300_EXC_TR, 0); break;                    /* TLTU */
    case 0x34: if (rs == rt) vr4300_exception(c, VR4300_EXC_TR, 0); break;                   /* TEQ */
    case 0x36: if (rs != rt) vr4300_exception(c, VR4300_EXC_TR, 0); break;                   /* TNE */
    /* The 64-bit instructions: reserved in 32-bit user and supervisor modes */
    case 0x14: case 0x16: case 0x17: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
    case 0x2c: case 0x2d: case 0x2e: case 0x2f: case 0x38: case 0x3a: case 0x3b:
    case 0x3c: case 0x3e: case 0x3f:
        if (!vr4300_kernel64_ok(c)) {
            vr4300_exception(c, VR4300_EXC_RI, 0);
            break;
        }
        switch (w & 63) {
        case 0x14: VR_RD = rt << (rs & 63); break;                                           /* DSLLV */
        case 0x16: VR_RD = rt >> (rs & 63); break;                                           /* DSRLV */
        case 0x17: VR_RD = (uint64_t)((int64_t)rt >> (rs & 63)); break;                      /* DSRAV */
        case 0x1c: {                                                                         /* DMULT */
            __int128 p = (__int128)(int64_t)rs * (int64_t)rt;
            c->lo = (uint64_t)p;
            c->hi = (uint64_t)(p >> 64);
            vr4300_advance(c, 7);
            break;
        }
        case 0x1d: {                                                                         /* DMULTU */
            unsigned __int128 p = (unsigned __int128)rs * rt;
            c->lo = (uint64_t)p;
            c->hi = (uint64_t)(p >> 64);
            vr4300_advance(c, 7);
            break;
        }
        case 0x1e:                                                                           /* DDIV */
            if (!rt) {
                c->lo = (int64_t)rs < 0 ? 1 : UINT64_MAX;
                c->hi = rs;
            } else if (rs == 0x8000000000000000ull && rt == UINT64_MAX) {
                c->lo = rs;
                c->hi = 0;
            } else {
                c->lo = (uint64_t)((int64_t)rs / (int64_t)rt);
                c->hi = (uint64_t)((int64_t)rs % (int64_t)rt);
            }
            vr4300_advance(c, 68);
            break;
        case 0x1f:                                                                           /* DDIVU */
            if (rt) {
                c->lo = rs / rt;
                c->hi = rs % rt;
            } else {
                c->lo = UINT64_MAX;
                c->hi = rs;
            }
            vr4300_advance(c, 68);
            break;
        case 0x2c:                                                                           /* DADD */
            if (vr4300_add64_overflows(rs, rt)) vr4300_exception(c, VR4300_EXC_OV, 0);
            else VR_RD = rs + rt;
            break;
        case 0x2d: VR_RD = rs + rt; break;                                                   /* DADDU */
        case 0x2e:                                                                           /* DSUB */
            if (((rs ^ rt) & (rs ^ (rs - rt))) >> 63) vr4300_exception(c, VR4300_EXC_OV, 0);
            else VR_RD = rs - rt;
            break;
        case 0x2f: VR_RD = rs - rt; break;                                                   /* DSUBU */
        case 0x38: VR_RD = rt << VR_SA; break;                                               /* DSLL */
        case 0x3a: VR_RD = rt >> VR_SA; break;                                               /* DSRL */
        case 0x3b: VR_RD = (uint64_t)((int64_t)rt >> VR_SA); break;                          /* DSRA */
        case 0x3c: VR_RD = rt << (VR_SA + 32); break;                                        /* DSLL32 */
        case 0x3e: VR_RD = rt >> (VR_SA + 32); break;                                        /* DSRL32 */
        case 0x3f: VR_RD = (uint64_t)((int64_t)rt >> (VR_SA + 32)); break;                   /* DSRA32 */
        }
        break;
    default: vr4300_exception(c, VR4300_EXC_RI, 0); break;
    }
}

static inline void vr4300_regimm(vr4300 *c, uint32_t w)
{
    int64_t rs = (int64_t)VR_RS;
    uint64_t target = vr4300_branch_target(c, w);
    switch ((w >> 16) & 31) {
    case 0x10: case 0x11: case 0x12: case 0x13:                                              /* BLTZAL BGEZAL BLTZALL BGEZALL */
        c->r[31] = c->next + 4;
        /* fall through */
    case 0x00: case 0x01: case 0x02: case 0x03:                                              /* BLTZ BGEZ BLTZL BGEZL */
        vr4300_branch(c, vr4300_taken((uint64_t)rs, 0, w), (w >> 17) & 1, target);
        break;
    case 0x08: if (rs >= (int64_t)VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;      /* TGEI */
    case 0x09: if ((uint64_t)rs >= VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;     /* TGEIU */
    case 0x0a: if (rs < (int64_t)VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;       /* TLTI */
    case 0x0b: if ((uint64_t)rs < VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;      /* TLTIU */
    case 0x0c: if (rs == (int64_t)VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;      /* TEQI */
    case 0x0e: if (rs != (int64_t)VR_IMM) vr4300_exception(c, VR4300_EXC_TR, 0); break;      /* TNEI */
    default: vr4300_exception(c, VR4300_EXC_RI, 0); break;
    }
}

/* A loaded value as LB, LH and LW (sign-extended) or the unsigned loads and LD give it. */
static inline uint64_t vr4300_extend(uint64_t v, unsigned size, bool sign)
{
    if (!sign) return v;
    return size == 1 ? (uint64_t)(int64_t)(int8_t)v : size == 2 ? (uint64_t)(int64_t)(int16_t)v : vr4300_sx32(v);
}

static inline void vr4300_load_op(vr4300 *c, uint32_t w, unsigned size, bool sign)
{
    uint64_t v;
    if (vr4300_load(c, VR_RS + VR_IMM, size, &v)) VR_RT = vr4300_extend(v, size, sign);
}

static inline __attribute__((always_inline)) void vr4300_execute(vr4300 *c, uint32_t w)
{
    uint64_t rs = VR_RS;
    switch (w >> 26) {
    case 0x00: vr4300_special(c, w); break;
    case 0x01: vr4300_regimm(c, w); break;
    case 0x02:                                                                               /* J */
        vr4300_branch(c, true, false, (c->next & ~0x0fffffffull) | ((w & 0x3ffffff) << 2));
        break;
    case 0x03:                                                                               /* JAL */
        c->r[31] = c->next + 4;
        vr4300_branch(c, true, false, (c->next & ~0x0fffffffull) | ((w & 0x3ffffff) << 2));
        break;
    case 0x04: case 0x05: case 0x06: case 0x07: case 0x14: case 0x15: case 0x16: case 0x17:  /* BEQ BNE BLEZ BGTZ, likely too */
        vr4300_branch(c, vr4300_taken(rs, VR_RT, w), (w >> 26) & 0x10, vr4300_branch_target(c, w));
        break;
    case 0x08:                                                                               /* ADDI */
        if (vr4300_add32_overflows((uint32_t)rs, (uint32_t)VR_IMM)) vr4300_exception(c, VR4300_EXC_OV, 0);
        else VR_RT = vr4300_sx32((uint32_t)rs + (uint32_t)VR_IMM);
        break;
    case 0x09: VR_RT = vr4300_sx32((uint32_t)rs + (uint32_t)VR_IMM); break;                  /* ADDIU */
    case 0x0a: VR_RT = (int64_t)rs < (int64_t)VR_IMM; break;                                 /* SLTI */
    case 0x0b: VR_RT = rs < VR_IMM; break;                                                   /* SLTIU */
    case 0x0c: VR_RT = rs & VR_UIMM; break;                                                  /* ANDI */
    case 0x0d: VR_RT = rs | VR_UIMM; break;                                                  /* ORI */
    case 0x0e: VR_RT = rs ^ VR_UIMM; break;                                                  /* XORI */
    case 0x0f: VR_RT = vr4300_sx32(VR_UIMM << 16); break;                                    /* LUI */
    case 0x10: vr4300_cop0(c, w); break;
    case 0x11: vr4300_cop1(c, w); break;
    case 0x12: vr4300_cop2(c, w); break;
    case 0x18:                                                                               /* DADDI */
        if (!vr4300_kernel64_ok(c)) vr4300_exception(c, VR4300_EXC_RI, 0);
        else if (vr4300_add64_overflows(rs, VR_IMM)) vr4300_exception(c, VR4300_EXC_OV, 0);
        else VR_RT = rs + VR_IMM;
        break;
    case 0x19:                                                                               /* DADDIU */
        if (!vr4300_kernel64_ok(c)) vr4300_exception(c, VR4300_EXC_RI, 0);
        else VR_RT = rs + VR_IMM;
        break;
    case 0x1a: case 0x1b: case 0x22: case 0x26:                                              /* LDL LDR LWL LWR */
        vr4300_load_left_right(c, w);
        break;
    case 0x20: vr4300_load_op(c, w, 1, true); break;                                         /* LB */
    case 0x21: vr4300_load_op(c, w, 2, true); break;                                         /* LH */
    case 0x23: vr4300_load_op(c, w, 4, true); break;                                         /* LW */
    case 0x24: vr4300_load_op(c, w, 1, false); break;                                        /* LBU */
    case 0x25: vr4300_load_op(c, w, 2, false); break;                                        /* LHU */
    case 0x27: vr4300_load_op(c, w, 4, false); break;                                        /* LWU */
    case 0x28: vr4300_store(c, rs + VR_IMM, 1, VR_RT); break;                                /* SB */
    case 0x29: vr4300_store(c, rs + VR_IMM, 2, VR_RT); break;                                /* SH */
    case 0x2b: vr4300_store(c, rs + VR_IMM, 4, VR_RT); break;                                /* SW */
    case 0x2a: case 0x2c: case 0x2d: case 0x2e:                                              /* SWL SDL SDR SWR */
        vr4300_store_left_right(c, w);
        break;
    case 0x2f: vr4300_cache(c, w); break;                                                    /* CACHE */
    case 0x30: case 0x34: vr4300_load_linked(c, w); break;                                   /* LL LLD */
    case 0x38: case 0x3c: vr4300_store_conditional(c, w); break;                             /* SC SCD */
    case 0x37:                                                                               /* LD */
        if (!vr4300_kernel64_ok(c)) vr4300_exception(c, VR4300_EXC_RI, 0);
        else vr4300_load_op(c, w, 8, false);
        break;
    case 0x3f:                                                                               /* SD */
        if (!vr4300_kernel64_ok(c)) vr4300_exception(c, VR4300_EXC_RI, 0);
        else vr4300_store(c, rs + VR_IMM, 8, VR_RT);
        break;
    case 0x31: case 0x32: case 0x35: case 0x36: case 0x39: case 0x3a: case 0x3d: case 0x3e:
        vr4300_cop_load_store(c, w);                                                         /* LWC1 LDC1 SWC1 SDC1, COP2's */
        break;
    default: vr4300_exception(c, VR4300_EXC_RI, 0); break;
    }
    c->r[0] = 0;
}

#endif
