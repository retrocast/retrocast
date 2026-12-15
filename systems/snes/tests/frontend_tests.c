#include "file.h"
#include "snes.h"
#include "system.h"

#include <stdlib.h>

extern const System snes_system;

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

static uint8_t rom[32768];
static uint32_t picture[SNES_WIDTH * SNES_HEIGHT];

static void fixture(void)
{
    static const uint8_t code[] = {
        0x78,                         /* SEI */
        0xaf, 5, 0, 0x70,             /* Copy a previously saved byte on power-up. */
        0x8f, 4, 0, 0x70,
        0xa9, 0x01, 0x8d, 0x00, 0x42, /* Auto controller reads. */
        0xa9, 0x1f, 0x8d, 0x22, 0x21, /* Red backdrop. */
        0x9c, 0x22, 0x21,
        0xa9, 0x0f, 0x8d, 0x00, 0x21,
        0xad, 0x18, 0x42, 0x8f, 0, 0, 0x70,
        0xad, 0x19, 0x42, 0x8f, 1, 0, 0x70,
        0xad, 0x1a, 0x42, 0x8f, 2, 0, 0x70,
        0xad, 0x1b, 0x42, 0x8f, 3, 0, 0x70,
        0xa9, 1, 0x8d, 0x16, 0x40,   /* Strobe and read first bit on each port. */
        0x9c, 0x16, 0x40,
        0xad, 0x16, 0x40, 0x29, 1, 0x8f, 6, 0, 0x70,
        0xad, 0x17, 0x40, 0x29, 1, 0x8f, 7, 0, 0x70,
        0x80, 0xc8,                   /* Repeat the input reads. */
    };
    memcpy(rom, code, sizeof(code));
    uint8_t *header = rom + 0x7fc0;
    memcpy(header, "RETROCAST SNES INPUT ", 21);
    header[21] = 0x20;
    header[22] = 2;
    header[23] = 5;
    header[24] = 1;
    header[28] = 0xcb;
    header[29] = 0xed;
    header[30] = 0x34;
    header[31] = 0x12;
    header[61] = 0x80;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const System *system = &snes_system;
    char game[768], save[800], ipl_path[512], err[256];
    CHECK(snprintf(game, sizeof game, "%s/snes-frontend-test.sfc", argv[1]) < (int)sizeof game);
    CHECK(snprintf(save, sizeof save, "%s.sav", game) < (int)sizeof save);
    CHECK(snprintf(ipl_path, sizeof ipl_path, "%s/snes-frontend-test.ipl", argv[1]) < (int)sizeof ipl_path);
    fixture();
    CHECK(system->detector->score(rom, sizeof rom) >= DETECT_SURE);
    CHECK(system->detector->score(rom, 100) == 0);
    uint8_t ipl[64] = {0};
    uint8_t sram[2048] = {0};
    sram[5] = 0xa6;
    CHECK(file_save(game, rom, sizeof rom));
    CHECK(file_save(save, sram, sizeof sram));
    CHECK(file_save(ipl_path, ipl, sizeof ipl));
    CHECK(system->setting("ipl", ipl_path));
    Settings config = {0};
    SysInfo info = {0};
    CHECK(system->open(game, &config, &info, err, sizeof err) == 0);
    CHECK(!strcmp(info.tag, "NTSC") && info.channels == 2 && info.sample_rate == 32000);
    CHECK(info.width == SNES_WIDTH && info.height == SNES_HEIGHT);
    InputFrame input = {.pad = {PAD_B | PAD_Y | PAD_RIGHT | PAD_X | PAD_R,
                                PAD_START | PAD_LEFT | PAD_A | PAD_L}};
    float audio[1400];
    int count = system->frame(&input, picture, audio, 700);
    CHECK(count > 520 && count < 545);
    CHECK(picture[0] == 0 && picture[SNES_WIDTH * 100] == 0xff0000);
    CHECK(system->open("", &config, &info, err, sizeof err) != 0);
    system->reset();
    CHECK(system->frame(&input, picture, audio, 2) == 2);
    system->close();
    size_t size = 0;
    uint8_t *written = file_read(save, &size);
    static const uint8_t expected[] = {0x50, 0xc1, 0xa0, 0x12, 0xa6, 0xa6, 1, 0};
    CHECK(written && size == sizeof sram && !memcmp(written, expected, sizeof expected));
    free(written);
    CHECK(system->open(game, &config, &info, err, sizeof err) == 0);
    CHECK(system->frame(&input, picture, NULL, 0) == 0);
    system->close();
    remove(save);
    remove(game);
    remove(ipl_path);
    puts("SNES frontend: detection, picture, stereo timing, two pads and battery save passed");
    return 0;
}
