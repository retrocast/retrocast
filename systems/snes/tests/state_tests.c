#include "snes.h"
#include "file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "line %d: %s (%s)\n", __LINE__, #expr, error); return 1; } \
} while (0)

static snes_machine oracle, restored;
static uint8_t rom[65536], firmware[SNES_DSP1_FIRMWARE_SIZE], ipl[64];

int main(int argc, char **argv)
{
    char error[128] = "", path[1024], second[1024];
    CHECK(argc == 2);
    CHECK(snprintf(path, sizeof path, "%s/snes-machine-test.state.png", argv[1]) < (int)sizeof path);
    CHECK(snprintf(second, sizeof second, "%s/snes-machine-restored.state.png", argv[1]) < (int)sizeof second);
    memcpy(rom + 0xffc0, "RETROCAST DSP-1 TEST ", 21);
    rom[0xffd5] = 0x21;
    rom[0xffd6] = 5;
    rom[0xffd8] = 1;
    rom[0xfffd] = 0x80;
    rom[0x8000] = 0x78; /* SEI */
    rom[0x8001] = 0xcb; /* WAI */
    firmware[0] = 6; firmware[2] = 0xc0; /* LD 0,DR */
    firmware[3] = 4; firmware[4] = 0xc0; firmware[5] = 0x97; /* JRQM $1 */
    CHECK(snes_power_cart(&oracle, rom, sizeof rom, ipl, NULL, firmware) == SNES_CART_OK);
    CHECK(snes_power_cart(&restored, rom, sizeof rom, ipl, NULL, firmware) == SNES_CART_OK);
    snes_write(&oracle, 0x006000, 0x34); /* First byte of a DSP host write. */
    snes_write(&oracle, 0x206123, 0x9e);
    snes_frame(&oracle);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) == 0);
    CHECK(snes_read(&restored, 0x007000) == 0x90 && snes_read(&restored, 0x206123) == 0x9e);
    snes_write(&restored, 0x006000, 0x12);
    snes_write(&oracle, 0x006000, 0x12);
    snes_frame(&restored);
    snes_frame(&oracle);
    CHECK(snes_state_save(&oracle, path) == 0 && snes_state_save(&restored, second) == 0);
    size_t oracle_size, restored_size;
    uint8_t *expected = file_read(path, &oracle_size), *actual = file_read(second, &restored_size);
    bool same = expected && actual && oracle_size == restored_size && !memcmp(expected, actual, oracle_size);
    free(expected);
    free(actual);
    CHECK(same);
    remove(second);

    oracle.ppu.width = 0;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.ppu.width == 256);
    oracle.ppu.width = 256;
    oracle.apu.dsp.phase = 32;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.apu.dsp.phase < 32);
    oracle.apu.dsp.phase = restored.apu.dsp.phase;
    unsigned char invalid = 2;
    memcpy(&oracle.cpu.e, &invalid, 1);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.cpu.e);
    remove(path);
    puts("SNES state: DSP handshake, SRAM, deterministic resume and invalid payload rejection passed");
    return 0;
}
