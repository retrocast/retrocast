#ifndef CPU65816_H
#define CPU65816_H

#include <stdbool.h>
#include <stdint.h>

enum {
    CPU65816_C = 0x01, CPU65816_Z = 0x02, CPU65816_I = 0x04, CPU65816_D = 0x08,
    CPU65816_X = 0x10, CPU65816_M = 0x20, CPU65816_V = 0x40, CPU65816_N = 0x80
};

typedef enum {
    CPU65816_IDLE, CPU65816_OPCODE, CPU65816_OPERAND, CPU65816_READ, CPU65816_WRITE,
    CPU65816_VECTOR, CPU65816_LOCK_READ, CPU65816_LOCK_WRITE, CPU65816_LOCK_IDLE,
    CPU65816_DUMMY_WRITE, CPU65816_HALT
} cpu65816_cycle;

/* One call per CPU cycle. On reads return the bus byte. On idle no memory
 * is selected, even when the CPU drives an address. DUMMY_WRITE drives
 * R/W and data with memory deselected. HALT indicates a stopped clock. */
typedef uint8_t (*cpu65816_bus)(void *context, cpu65816_cycle cycle,
                               uint32_t address, uint8_t data);

typedef struct {
    uint16_t pc, s, a, x, y, d;
    uint8_t p, dbr, pbr;
    bool e;
    bool waiting, stopped;
    bool irq, nmi, nmi_edge, nmi_latched, irq_latched;
    /* Ricoh 5A22 behavior verified by gilyon's cputest-full. */
    bool wrap_indirect_x;
} cpu65816_state;

#if defined(_WIN32) && defined(CPU65816_TEST_DLL)
#define CPU65816_API __declspec(dllexport)
#else
#define CPU65816_API
#endif

/* Execute one instruction, interrupt entry, block-move byte, or WAI wake-up.
 * A halted CPU reports HALT and returns. Initialize register snapshots
 * with the hardware's width constraints (E forces M/X and page-one S,
 * and 8-bit X/Y have zero high bytes). */
CPU65816_API void cpu65816_step(cpu65816_state *cpu, cpu65816_bus bus, void *context);
CPU65816_API void cpu65816_reset(cpu65816_state *cpu, cpu65816_bus bus, void *context);
/* Signal inputs may be updated from the bus callback. IRQ is level-sensitive
 * and NMI latches the transition to asserted. */
CPU65816_API void cpu65816_set_irq(cpu65816_state *cpu, bool asserted);
CPU65816_API void cpu65816_set_nmi(cpu65816_state *cpu, bool asserted);

#undef CPU65816_API

#endif
