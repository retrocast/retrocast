#include "dsp1.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct {
    uint8_t command, inputs, outputs;
    uint16_t argument[7], answer[12];
} vector;

/* Responses captured from bsnes 115 for both DSP-1 mask ROM revisions.
 * Each command follows the preceding one on the same running DSP. */
static const vector cases[] = {
    {0x00, 2, 1, {0x4000, 0x6000}, {0x3000}},
    {0x20, 2, 1, {0xc000, 0x4000}, {0xe001}},
    {0x10, 2, 2, {0x4000, 0}, {0x7fff, 0x0001}},
    {0x04, 2, 2, {0x2000, 0x4000}, {0x2d41, 0x2d41}},
    {0x08, 3, 2, {42, 105, 234}, {0x0fb2, 0x0002}},
    {0x18, 4, 1, {42, 105, 234, 225}, {0x0000}},
    {0x28, 3, 1, {42, 105, 234}, {0x0103}},
    {0x0c, 3, 2, {0x1500, 100, 200}, {0x00b9, 0x007d}},
    {0x1c, 6, 3, {0x2400, 0x0a00, 0x0100, 100, 200, 300}, {0x008a, 0x0038, 0x0155}},
    {0x02, 7, 4, {100, 200, 300, 150, 250, 0x1000, 0x2500}, {0, 0xff3d, 0x00f6, 0xff66}},
    {0x06, 3, 3, {100, 200, 400}, {0, 0xff21, 0x02d7}},
    {0x0e, 2, 2, {42, 79}, {0x00e2, 0x0020}},
    {0x0a, 1, 12, {42}, {0x01f1, 0xfeb0, 0x00ce, 0x0329, 0x01f1, 0xfeb0,
                         0x00ce, 0x0329, 0x01ef, 0xfeb2, 0x00cd, 0x0325}},
};

static bool ready(snes_dsp1 *d)
{
    /* A 5A22 takes several bus cycles to issue its next DR access. */
    snes_dsp1_run(d, 8);
    for (unsigned i = 0; i < 8192; ++i) {
        if (snes_dsp1_read(d, true) & 0x80) return true;
        snes_dsp1_run(d, 1);
    }
    return false;
}

static bool transmit(snes_dsp1 *d, uint8_t data)
{
    if (!ready(d)) return false;
    snes_dsp1_write(d, false, data);
    return true;
}

static bool run_case(snes_dsp1 *d, const vector *test)
{
    if (!transmit(d, test->command)) return false;
    for (unsigned i = 0; i < test->inputs; ++i)
        if (!transmit(d, (uint8_t)test->argument[i]) || !transmit(d, (uint8_t)(test->argument[i] >> 8)))
            return false;
    for (unsigned i = 0; i < test->outputs; ++i) {
        if (!ready(d)) return false;
        unsigned word = snes_dsp1_read(d, false);
        if (!ready(d)) return false;
        word |= (unsigned)snes_dsp1_read(d, false) << 8;
        if (word != test->answer[i]) {
            fprintf(stderr, "response %u: expected %04x, got %04x\n", i, (unsigned)test->answer[i], word);
            return false;
        }
    }
    return true;
}

static bool check_firmware(const char *variable, const char *path)
{
    uint8_t firmware[SNES_DSP1_FIRMWARE_SIZE];
    FILE *file = fopen(path, "rb");
    bool ok = file && fread(firmware, 1, sizeof(firmware), file) == sizeof(firmware) &&
        fgetc(file) == EOF && !ferror(file);
    if (file) fclose(file);
    if (!ok) {
        fprintf(stderr, "%s: expected an 8192-byte firmware dump\n", variable);
        return false;
    }
    snes_dsp1 dsp;
    snes_dsp1_power(&dsp, firmware);
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        if (!run_case(&dsp, &cases[i])) {
            fprintf(stderr, "%s: command %02x failed\n", variable, (unsigned)cases[i].command);
            return false;
        }
    }
    printf("%s: %zu DSP-1 command vectors passed\n", variable, sizeof(cases) / sizeof(*cases));
    return true;
}

int main(void)
{
    const char *variables[] = {"SNES_DSP1", "SNES_DSP1B"};
    unsigned tested = 0;
    for (unsigned i = 0; i < sizeof(variables) / sizeof(*variables); ++i) {
        const char *path = getenv(variables[i]);
        if (!path || !*path) continue;
        if (!check_firmware(variables[i], path)) return 1;
        ++tested;
    }
    return tested ? 0 : 77;
}
