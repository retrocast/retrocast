#include "snes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static snes_machine machine;

static uint8_t *load(const char *path, size_t limit, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *data = malloc(limit + 1);
    *size = data ? fread(data, 1, limit + 1, f) : 0;
    bool ok = *size && *size <= limit && !ferror(f);
    fclose(f);
    if (ok) return data;
    free(data);
    return NULL;
}

static bool capture(const char *path, const snes_ppu *p)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "P6\n%u %u\n255\n", p->width, p->height);
    for (unsigned y = 0; y < p->height; ++y) {
        uint8_t row[SNES_WIDTH * 3];
        for (unsigned x = 0; x < p->width; ++x) {
            unsigned pixel = p->picture[y][x];
            for (unsigned c = 0; c < 3; ++c) {
                unsigned v = (pixel >> (c * 5)) & 31;
                row[x * 3 + c] = (uint8_t)((v << 3) | (v >> 2));
            }
        }
        if (fwrite(row, 3, p->width, f) != p->width) {
            fclose(f);
            return false;
        }
    }
    return fclose(f) == 0;
}

int main(int argc, char **argv)
{
    if (argc < 5 || !(argc & 1)) {
        fprintf(stderr, "usage: snes_headless ROM IPL|- FRAMES PPM|- [FRAMES PPM|- ...]\n");
        return 2;
    }
    size_t size = 0, ipl_size = 0;
    uint8_t *rom = load(argv[1], 4194304 + 512, &size);
    uint8_t *ipl = strcmp(argv[2], "-") ? load(argv[2], 64, &ipl_size) : NULL;
    if (!rom || (strcmp(argv[2], "-") && (!ipl || ipl_size != 64))) {
        fprintf(stderr, "could not read ROM or 64-byte IPL\n");
        free(ipl);
        free(rom);
        return 2;
    }
    if (!snes_power(&machine, rom, size, ipl)) {
        fprintf(stderr, "unsupported cartridge header or coprocessor\n");
        free(ipl);
        free(rom);
        return 3;
    }
    bool ok = true;
    for (int i = 3; i < argc; i += 2) {
        char *end;
        unsigned long frame = strtoul(argv[i], &end, 10);
        if (!argv[i][0] || *end || frame <= machine.frames || frame > 100000) {
            ok = false;
            break;
        }
        while (machine.frames < frame) snes_frame(&machine);
        if (strcmp(argv[i + 1], "-") && !capture(argv[i + 1], &machine.ppu)) {
            ok = false;
            break;
        }
    }
    printf("%s %s frames=%u pc=%02x:%04x apu=%04x stopped=%u\n",
           machine.hirom ? "HiROM" : "LoROM", machine.pal ? "PAL" : "NTSC",
           machine.frames, machine.cpu.pbr, machine.cpu.pc, machine.apu.cpu.pc,
           (unsigned)machine.cpu.stopped);
    free(ipl);
    free(rom);
    return ok ? 0 : 1;
}
