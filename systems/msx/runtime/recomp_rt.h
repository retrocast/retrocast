/* Interface between the MSX runtime and recompiled Z80 code
 * (systems/msx/recomp). Code is keyed by its address and the 8 KB ROM bank
 * the cartridge gives there (msx_code_bank), so a bank switch or a slot
 * change never runs the wrong code; only the cartridge's ROM is
 * recompiled, not the BIOS or RAM. A block runs from c->pc, an instruction
 * at a time, until MSX_STOP or the bank under the next instruction is not
 * its own; the generated code bakes the opcode and its operands into
 * constants. */
#ifndef MSX_RECOMP_RT_H
#define MSX_RECOMP_RT_H

#include <stddef.h>
#include <stdint.h>

#include "z80_cpu.h"

typedef void (*MsxRecompFn)(Z80 *c);

typedef struct {
    uint32_t rom_hash;          /* FNV-1a of the ROM it was made from */
    const char *rom_name;
    MsxRecompFn (*lookup)(uint16_t pc, unsigned bank);  /* NULL when that instruction was not recompiled */
    const uint8_t *rom;         /* embedded, or NULL with --no-rom */
    size_t rom_size;
} MsxRecompProgram;

/* Defined by the generated code; NULL in interpreter-only builds. */
extern const MsxRecompProgram *const msx_recomp_program;

/* Back to the runtime when it would do something else before the next
 * instruction (msx_frame): the line is over, the CPU halted, or an
 * interrupt is due that the Z80 would take (IFF1 on, not right after EI). */
#define MSX_STOP(m) ((m)->cpu.tstates >= (m)->line_start + MSX_LINE_TSTATES || (m)->cpu.halted || \
                     ((m)->cpu.iff1 && !(m)->cpu.ei && tms9918_irq(&(m)->vdp)))

/* A guaranteed tail call where the compiler has one, else back to the
 * runtime, which looks the next block up. */
#if defined(__clang__) || (defined(__GNUC__) && __GNUC__ >= 15)
#define RECOMP_CHAIN(f) __attribute__((musttail)) return f(c)
#else
#define RECOMP_CHAIN(f) return
#endif

#endif
