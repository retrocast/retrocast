#include "snes.h"
#include "file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "line %d: %s (%s)\n", __LINE__, #expr, error); return 1; } \
} while (0)

static snes_machine oracle, restored;
static uint8_t rom[65536], firmware[SNES_DSP1_FIRMWARE_SIZE];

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
    CHECK(snes_power_cart(&oracle, rom, sizeof rom, NULL, firmware) == SNES_CART_OK);
    CHECK(snes_power_cart(&restored, rom, sizeof rom, NULL, firmware) == SNES_CART_OK);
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
    oracle.apu.to_queue.count = SNES_APU_PORT_WRITES + 1;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && !restored.apu.to_queue.count);
    oracle.apu.to_queue.count = 0;
    unsigned char invalid = 2;
    memcpy(&oracle.cpu.e, &invalid, 1);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.cpu.e);
    CHECK(snes_power_cart(&oracle, rom, sizeof rom, NULL, firmware) == SNES_CART_OK);
    CHECK(snes_state_save(&oracle, path) == 0);

    /* The same bytes as an SA-1 cartridge: its header is at $7FC0. */
    memcpy(rom + 0x7fc0, rom + 0xffc0, 64);
    memset(rom + 0xffc0, 0, 64);
    rom[0x7fd5] = 0x23;
    rom[0x7fd6] = 0x35;
    memcpy(rom, "\x78\xcb", 2);
    memcpy(rom + 0x1000, "\xe6\x00\x80\xfc", 4);  /* INC $00, BRA back */
    CHECK(snes_power(&oracle, rom, sizeof rom) && snes_power(&restored, rom, sizeof rom));
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.has_sa1);
    snes_write(&oracle, 0x2229, 0xff);
    snes_write(&oracle, 0x2204, 0x90);
    snes_write(&oracle, 0x2200, 0);
    snes_write(&oracle, 0x3001, 0x5a);
    snes_frame(&oracle);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) == 0);
    snes_frame(&oracle);
    snes_frame(&restored);
    CHECK(restored.sa1.iram[1] == 0x5a && !memcmp(&restored.sa1, &oracle.sa1, sizeof oracle.sa1));
    oracle.sa1.credit = 1 << 30;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.sa1.credit <= 0);

    /* And as a Super FX cartridge. Its program counts in R0. */
    rom[0x7fd5] = 0x20;
    rom[0x7fd6] = 0x15;
    memcpy(rom + 0x1000, "\xd0\x05\xfd\x01", 4);  /* INC R0, BRA back */
    CHECK(snes_power(&oracle, rom, sizeof rom) && snes_power(&restored, rom, sizeof rom));
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.has_superfx);
    oracle.cpu.stopped = true;
    snes_write(&oracle, 0x303a, 0x18);
    snes_write(&oracle, 0x301f, 0x90);
    snes_frame(&oracle);
    CHECK(oracle.superfx.r[0]);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) == 0);
    snes_frame(&oracle);
    snes_frame(&restored);
    CHECK(!memcmp(&restored.superfx, &oracle.superfx, sizeof oracle.superfx));
    oracle.superfx.source = 16;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.superfx.source < 16);

    /* And with a Cx4, whose program counts in MAR. */
    rom[0x7fd6] = 0xf3;
    rom[0x7fbf] = 0x10;
    memcpy(rom + 0x2000, "\x00\x40\x00\x08", 4);  /* INC MAR, JMP 0 */
    CHECK(snes_power(&oracle, rom, sizeof rom) && snes_power(&restored, rom, sizeof rom));
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.has_cx4);
    oracle.cpu.stopped = true;
    snes_write(&oracle, 0x7f4a, 0xa0);
    snes_write(&oracle, 0x7f4f, 0);
    snes_frame(&oracle);
    CHECK(oracle.cx4.mar);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) == 0);
    snes_frame(&oracle);
    snes_frame(&restored);
    CHECK(!memcmp(&restored.cx4, &oracle.cx4, sizeof oracle.cx4));
    oracle.cx4.page = 2;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.cx4.page < 2);

    /* And with an S-DD1, in the middle of a decompression longer than a frame. */
    rom[0x7fd5] = 0x32;
    rom[0x7fd6] = 0x45;
    for (unsigned i = 0; i < 0x1000; ++i) rom[0x4000 + i] = (uint8_t)(i * 37 ^ i >> 3);
    CHECK(snes_power(&oracle, rom, sizeof rom) && snes_power(&restored, rom, sizeof rom));
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.has_sdd1);
    static const uint8_t dma[] = {0x08, 0x80, 0x00, 0x40, 0xc0, 0x00, 0xf0};
    for (unsigned i = 0; i < sizeof dma; ++i) snes_write(&oracle, 0x4300 + i, dma[i]);
    snes_write(&oracle, 0x4800, 1);
    snes_write(&oracle, 0x4801, 1);
    snes_write(&oracle, 0x420b, 1);
    snes_frame(&oracle);
    CHECK(oracle.sdd1.started);
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) == 0);
    snes_frame(&oracle);
    snes_frame(&restored);
    CHECK(!restored.sdd1.started && !memcmp(restored.wram, oracle.wram, sizeof oracle.wram));
    oracle.sdd1.status[3] = 33;
    CHECK(snes_state_save(&oracle, path) == 0);
    CHECK(snes_state_load(&restored, path, error, sizeof error) != 0 && restored.sdd1.status[3] < 33);
    remove(path);
    puts("SNES state: SA-1, Super FX, Cx4, S-DD1, DSP handshake, SRAM, deterministic resume and invalid payload rejection passed");
    return 0;
}
