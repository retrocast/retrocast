/* The NEC VR4300 (MIPS III), the Nintendo 64's CPU: 64-bit registers,
 * COP0 with a 32-entry TLB and exceptions, COP1 (the FPU), and its two
 * caches. The system gives it a bus of physical addresses; the CPU translates
 * virtual addresses itself. */
#ifndef VR4300_H
#define VR4300_H

#include <stdbool.h>
#include <stdint.h>

/* Reads and writes of 1, 2, 4 or 8 bytes at a physical address, aligned to
 * their size. Values are right-aligned, in the console's (big-endian)
 * order. A narrow store passes the whole register: the low bytes are the
 * value, and the RCP's registers see the rest (n64-systemtest). */
typedef struct vr4300_bus {
    uint64_t (*read)(void *context, uint32_t address, unsigned size);
    void (*write)(void *context, uint32_t address, uint64_t value, unsigned size);
    void *context;
    uint8_t *ram;                /* VR4300_RAM bytes at physical address 0, big endian: what the caches hold lines of */
} vr4300_bus;

enum { VR4300_RAM = 8 << 20, VR4300_PAGES = VR4300_RAM >> 12 };
/* In a page's written[]: the owner of the bus has newer bytes for it. The CPU, before it reads or writes a line of it in
 * RAM, reads there through the bus, which is to put them there. */
#define VR4300_AWAY 0x80000000u

/* The caches: direct mapped, a line chosen by the virtual address (its bits
 * 13:5, or 12:4 for data) and known by its physical page. */
enum { VR4300_LINES = 512, VR4300_VALID = 1 };
typedef struct vr4300_caches {
    uint32_t itag[VR4300_LINES], dtag[VR4300_LINES];  /* the physical page (bits 31:12) and VR4300_VALID */
    uint8_t dirty[VR4300_LINES];
    uint8_t code[VR4300_LINES][32], data[VR4300_LINES][16];
    /* itag of a line whose words RAM holds too, else 0: recompiled code, checked
     * against RAM, may run in its place. Follows from the rest. */
    uint32_t same[VR4300_LINES];
} vr4300_caches;

typedef struct vr4300_tlb {
    uint64_t hi;          /* EntryHi: R, VPN2, ASID */
    uint32_t lo[2];       /* EntryLo0 and EntryLo1: PFN, C, D, V; G is kept in hi's bit 12 */
    uint32_t mask;        /* PageMask */
} vr4300_tlb;

enum {
    VR4300_EXC_INT = 0, VR4300_EXC_MOD = 1, VR4300_EXC_TLBL = 2, VR4300_EXC_TLBS = 3,
    VR4300_EXC_ADEL = 4, VR4300_EXC_ADES = 5, VR4300_EXC_SYS = 8, VR4300_EXC_BP = 9,
    VR4300_EXC_RI = 10, VR4300_EXC_CPU = 11, VR4300_EXC_OV = 12, VR4300_EXC_TR = 13,
    VR4300_EXC_FPE = 15, VR4300_EXC_WATCH = 23
};

struct vr4300_code;

typedef struct vr4300 {
    uint64_t r[32], hi, lo;
    uint64_t pc, next, after;    /* this instruction, the next and the one after */
    bool delay, in_delay;        /* the next (this) instruction is in a delay slot */
    uint64_t branch_pc;          /* the branch whose delay slot that is */
    bool llbit;
    uint8_t pending;             /* what the last instruction leaves the next to wait for: vr4300_leaves */
    uint64_t cop0[32];           /* the stored part of each register */
    uint64_t latch;              /* the last value written to COP0: unused registers read it */
    uint64_t cop2_latch;
    uint64_t fpr[32];
    uint32_t fcr31;
    vr4300_tlb tlb[32];
    uint64_t cycles;             /* pipeline cycles, 93.75 MHz */
    uint64_t until;              /* vr4300_run stops at this cycle; 0: after this instruction */
    uint64_t count_offset;       /* Count times two is cycles + this: it runs at half the pipeline clock */
    uint64_t timer_at;           /* the cycle after Count next reaches Compare */
    uint64_t steps, random_from; /* instructions run; when Random was last 31 */
    vr4300_caches cache;
    uint32_t written[VR4300_PAGES];  /* a page's generation: vr4300_ram_written raises it by each line of 16 bytes; and VR4300_AWAY */
    uint8_t lines;               /* external interrupt lines, Cause.IP2 to IP6 (bits 2 to 6) */
    vr4300_bus bus;
    struct vr4300_code *code;    /* recompiled code (vr4300_code.h); NULL: none */
} vr4300;

/* Power-on, as the PIF leaves the CPU before the game's boot code. */
void vr4300_reset(vr4300 *c, vr4300_bus bus);
/* Run one instruction (or take a pending interrupt). */
void vr4300_step(vr4300 *c);
/* Run instructions while cycles < until, recompiled ones where there are. */
void vr4300_run(vr4300 *c);
/* Set or clear an external interrupt line (2 to 6; 2 is the RCP's). */
void vr4300_set_line(vr4300 *c, unsigned line, bool level);
/* After any write to RAM but the CPU's own through its cache: DMA, and the bus's write. Within RAM. */
void vr4300_ram_written(vr4300 *c, uint32_t from, uint32_t bytes);
/* After anything but the CPU itself wrote to its tlb[] (a save state). */
void vr4300_tlb_changed(void);

/* For the instruction bodies (vr4300_ops.h) */
void vr4300_exception(vr4300 *c, unsigned code, unsigned coprocessor);
bool vr4300_load(vr4300 *c, uint64_t address, unsigned size, uint64_t *value);
bool vr4300_store(vr4300 *c, uint64_t address, unsigned size, uint64_t value);
bool vr4300_probe(vr4300 *c, uint64_t address, uint32_t *physical, bool *cached);  /* a read's translation, no exceptions */
void vr4300_cop0(vr4300 *c, uint32_t word);
void vr4300_cop1(vr4300 *c, uint32_t word);
void vr4300_cop2(vr4300 *c, uint32_t word);
bool vr4300_kernel64_ok(vr4300 *c);   /* a 64-bit instruction is allowed here */
static inline void vr4300_advance(vr4300 *c, unsigned cycles) { c->cycles += cycles; }

/* The pipeline's interlocks, as n64-systemtest measured them on a console: an
 * instruction that needs what the one before it loaded waits a cycle.
 * vr4300_leaves: 0 (nothing), a register loaded from memory or COP0, or 32 +
 * an FPU register written. LWC1 and LDC1 are taken to be like the CPU's
 * loads; they were not measured. */
static inline unsigned vr4300_leaves(uint32_t w)
{
    const unsigned op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31;
    if (op == 0x11) return rs >= 16 && (w & 63) < 0x30 ? 32 + (w >> 6 & 31) : 0;
    if (op == 0x31 || op == 0x35) return 32 + rt;
    const bool load = op == 0x1a || op == 0x1b || (op >= 0x20 && op < 0x28) || op == 0x30 || op == 0x34 || op == 0x37;
    return load || (op == 0x10 && rs < 2) ? rt : 0;
}

/* The fields count, not what the instruction does with them: rt also where it
 * is written or holds a function, and COP0's rs, which holds one. */
static inline bool vr4300_waits(uint32_t w, unsigned pending)
{
    const unsigned op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31;
    if (!pending || op == 0x02 || op == 0x03) return false;          /* J, JAL */
    if (pending >= 32) return op == 0x11 && rs >= 16 && (rt == pending - 32 || (w >> 11 & 31) == pending - 32);
    if (op == 0x11) return rs < 8 && rt == pending;
    return rs == pending || (rt == pending && (op < 0x31 || op == 0x34 || op == 0x37 || op == 0x38 || op == 0x3c || op == 0x3f));
}

enum { VR4300_STATUS = 12, VR4300_CAUSE = 13, VR4300_CONFIG = 16 };

#endif
