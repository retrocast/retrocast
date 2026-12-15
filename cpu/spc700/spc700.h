#ifndef SPC700_H
#define SPC700_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { SPC700_READ, SPC700_WRITE, SPC700_IDLE } spc700_cycle;
typedef uint8_t (*spc700_bus)(void *context, spc700_cycle cycle,
                              uint16_t address, uint8_t data);

typedef struct {
    uint16_t pc;
    uint8_t a, x, y, sp, psw;
    bool sleeping, stopped;
} spc700_state;

#if defined(_WIN32) && defined(SPC700_TEST_DLL)
__declspec(dllexport)
#endif
void spc700_step(spc700_state *cpu, spc700_bus bus, void *context);
void spc700_reset(spc700_state *cpu, uint16_t entry);

#endif
