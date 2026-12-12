/* Interface between the SG-1000 runtime and recompiled Z80 code
 * (systems/sg1000/recomp). No bank switching: a block is keyed by its
 * address alone, and only addresses the cartridge's ROM always backs are
 * recompiled (sg_code_at). A block runs from c->pc, an instruction at a
 * time, until SG_STOP; the generated code bakes the opcode and its operands
 * into constants. */
#ifndef SG_RECOMP_RT_H
#define SG_RECOMP_RT_H

#include <stddef.h>
#include <stdint.h>

#include "z80_cpu.h"

typedef void (*SgRecompFn)(Z80 *c);

typedef struct {
    uint32_t rom_hash;          /* FNV-1a of the ROM it was made from */
    const char *rom_name;
    unsigned machine;           /* SG_MACHINE_*: the map the code was decoded with */
    SgRecompFn (*lookup)(uint16_t pc);  /* NULL when that instruction was not recompiled */
    const uint8_t *rom;         /* embedded, or NULL with --no-rom */
    size_t rom_size;
} SgRecompProgram;

/* Defined by the generated code; NULL in interpreter-only builds. */
extern const SgRecompProgram *const sg_recomp_program;

/* Back to the runtime when it would do something else before the next
 * instruction (sg_frame): the line is over, the CPU halted, or the VDP's
 * interrupt needs looking at: on the SG-1000 when the Z80 would take it
 * (IFF1 on, not right after EI), on the ColecoVision when its line (the
 * NMI's) changed. */
#define SG_STOP(s) ((s)->cpu.tstates >= (s)->line_start + SG_LINE_TSTATES || (s)->cpu.halted || \
                    ((s)->machine == SG_MACHINE_COLECO ? (uint8_t)tms9918_irq(&(s)->vdp) != (s)->nmi_line \
                                                       : (s)->cpu.iff1 && !(s)->cpu.ei && tms9918_irq(&(s)->vdp)))

/* A guaranteed tail call where the compiler has one, else back to the
 * runtime, which looks the next block up. */
#if defined(__clang__) || (defined(__GNUC__) && __GNUC__ >= 15)
#define RECOMP_CHAIN(f) __attribute__((musttail)) return f(c)
#else
#define RECOMP_CHAIN(f) return
#endif

#endif
