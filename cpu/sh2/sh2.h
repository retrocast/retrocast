#ifndef RETROCAST_SH2_H
#define RETROCAST_SH2_H

#include <stdbool.h>
#include <stdint.h>

/* The bus returns and accepts integer values in SH-2 byte order. The
 * instruction-fetch flag lets a machine separate instruction and data reads. */
typedef struct {
    void *context;
    uint32_t (*read)(void *context, uint32_t address, unsigned size, bool fetch);
    void (*write)(void *context, uint32_t address, unsigned size, uint32_t value);
    void (*irq_ack)(void *context, unsigned vector);
    /* Optional. The machine reserves the bus for TAS.B until release. */
    void (*rmw_lock)(void *context, bool acquire);
} sh2_bus;

typedef struct {
    sh2_bus bus;
    uint32_t r[16], pc, sr, pr, gbr, vbr, mach, macl;
    uint32_t delay_target;
    bool delay, irq_inhibit, sleeping, nmi_pending;
    unsigned irq_level, irq_vector, step_cycles;
} sh2_cpu;

typedef enum {
    SH2_INSTRUCTION,
    SH2_EXCEPTION,
    SH2_IDLE
} sh2_result;

void sh2_init(sh2_cpu *cpu, sh2_bus bus);
void sh2_reset(sh2_cpu *cpu, bool manual);
void sh2_set_irq(sh2_cpu *cpu, unsigned level, unsigned vector);
void sh2_request_nmi(sh2_cpu *cpu);
/* Each call advances one instruction, including an individual delay slot,
 * or enters an exception. step_cycles includes the penalty for a taken
 * BT or BF. The machine supplies other timing, including bus waits. */
sh2_result sh2_step(sh2_cpu *cpu);

#endif
