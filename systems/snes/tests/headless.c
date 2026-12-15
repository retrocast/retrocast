#include "snes.h"
#include "play.h"
#ifdef SNES_BUILD_CART
#include "detect_snes.h"
#include "file.h"
#endif

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static snes_machine machine;
#ifdef SNES_RECOMPILED_HEADLESS
static snes_machine reference;
#endif

enum { TRACE_MODE_BYTES = 1 << 21 };

static bool trace_frame(FILE *file, uint8_t *seen)
{
    unsigned frame = machine.frames;
    while (machine.frames == frame) {
        unsigned address, mode;
        uint8_t opcode;
        if (snes_trace_opcode(&machine, &address, &mode, &opcode)) {
            uint8_t *entry = seen + mode * TRACE_MODE_BYTES + (address >> 3);
            unsigned bit = 1u << (address & 7);
            if (!(*entry & bit)) {
                *entry |= (uint8_t)bit;
                if (fprintf(file, "%06x %u %02x\n", address, mode, (unsigned)opcode) < 0)
                    return false;
            }
        }
        snes_step(&machine);
    }
    return true;
}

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
    const char *trace_path = NULL;
#ifdef SNES_RECOMPILED_HEADLESS
    bool diff = argc > 1 && !strcmp(argv[1], "--diff");
    if (diff) { --argc; ++argv; }
#endif
    if (argc > 2 && !strcmp(argv[1], "--trace")) {
        trace_path = argv[2];
        argc -= 2;
        argv += 2;
    }
    bool play = argc > 1 && !strcmp(argv[1], "--play");
    if (play) { --argc; ++argv; }
#ifdef SNES_BUILD_CART
    char *named[5] = {argv[0], "-", "-", "60", "-"};
    /* Keep the standalone positional interface, and allow the shared
     * NAME_headless convention when the cartridge is embedded. */
    bool automatic_ipl = false;
    if (argc < 5 || (argc > 1 && !strncmp(argv[1], "--", 2)) ||
        (argc > 2 && !strncmp(argv[2], "--", 2))) {
        int i = 1;
        automatic_ipl = true;
        if (argc > 1 && strncmp(argv[1], "--", 2)) named[1] = argv[i++];
        for (; i + 1 < argc; i += 2) {
            if (!strcmp(argv[i], "--ipl")) { named[2] = argv[i + 1]; automatic_ipl = false; }
            else if (!strcmp(argv[i], "--frames")) named[3] = argv[i + 1];
            else if (!strcmp(argv[i], "--ppm")) named[4] = argv[i + 1];
            else break;
        }
        if (i != argc) {
            fprintf(stderr, "usage: %s [--diff] [ROM] [--ipl FILE] [--frames N] [--ppm FILE]\n", argv[0]);
            return 2;
        }
        argv = named;
        argc = 5;
    }
#endif
    if (argc < 5 || !(argc & 1)) {
        fprintf(stderr,
#ifdef SNES_RECOMPILED_HEADLESS
                "usage: snes_recompiled_headless [--diff | --trace FILE] "
#else
                "usage: snes_headless [--trace FILE] "
#endif
                "ROM IPL|- FRAMES PPM|- [FRAMES PPM|- ...]\n");
        return 2;
    }
    size_t size = 0, ipl_size = 0;
    const char *rom_path = argv[1], *ipl_path = argv[2];
    uint8_t *rom = NULL, *ipl = NULL;
    bool need_ipl = strcmp(ipl_path, "-") != 0;
#ifdef SNES_BUILD_CART
    const char *beside = strcmp(rom_path, "-") ? rom_path : NULL;
    if (!beside) {
        if (snes_rom_code.rom) {
            size = snes_rom_code.rom_size;
            rom = malloc(size);
            if (rom) memcpy(rom, snes_rom_code.rom, size);
        } else {
            fprintf(stderr, "cartridge path required for this build\n");
            return 2;
        }
    } else {
        long long bytes = file_size(rom_path);
        if (bytes >= 0 && bytes <= 32LL * 1024 * 1024) rom = file_read(rom_path, &size);
        if (rom && size >= 4 && !memcmp(rom, "PK\x03\x04", 4)) {
            int confidence;
            uint8_t *image = snes_zip_cartridge(rom, size, &size, &confidence, true);
            free(rom);
            rom = image;
        }
    }
    if (automatic_ipl) {
        const char *setting = getenv("SNES_IPL");
        need_ipl = setting && *setting;
        ipl = file_read_beside(need_ipl ? setting : "ipl.rom", beside, &ipl_size);
        need_ipl |= ipl != NULL;
    }
#else
    rom = load(rom_path, SNES_ROM_LIMIT, &size);
#endif
    if (!ipl && strcmp(ipl_path, "-")) ipl = load(ipl_path, 64, &ipl_size);
    if (!rom || (need_ipl && (!ipl || ipl_size != 64))) {
        fprintf(stderr, "could not read ROM or 64-byte IPL\n");
        free(ipl);
        free(rom);
        return 2;
    }
    snes_cart_result cart = snes_power_cart(&machine, rom, size, ipl, NULL, NULL);
    if (cart == SNES_CART_NEEDS_DSP1 || cart == SNES_CART_NEEDS_DSP1B) {
        bool original = cart == SNES_CART_NEEDS_DSP1;
        const char *name = original ? "SNES_DSP1" : "SNES_DSP1B";
        const char *path = getenv(name);
        size_t firmware_size = 0;
#ifdef SNES_BUILD_CART
        uint8_t *firmware = file_read_beside(path && *path ? path : original ? "dsp1.rom" : "dsp1b.rom",
                                            beside, &firmware_size);
#else
        uint8_t *firmware = path && *path ? load(path, SNES_DSP1_FIRMWARE_SIZE, &firmware_size) : NULL;
#endif
        if (firmware && firmware_size == SNES_DSP1_FIRMWARE_SIZE)
            cart = snes_power_cart(&machine, rom, size, ipl, original ? firmware : NULL,
                                  original ? NULL : firmware);
        else
            fprintf(stderr, "%s must point to an 8192-byte %s firmware dump\n",
                    name, original ? "DSP-1" : "DSP-1B");
        free(firmware);
    } else if (cart != SNES_CART_OK) {
        fprintf(stderr, "unsupported cartridge header or coprocessor\n");
    }
    if (cart != SNES_CART_OK) {
        free(ipl);
        free(rom);
        return 3;
    }
    bool ok = true;
#ifdef SNES_RECOMPILED_HEADLESS
    uint64_t compiled = 0, interpreted = 0;
    if (!trace_path && !snes_recompiled_matches(&machine, &snes_rom_code)) {
        fprintf(stderr, "cartridge does not match the compiled ROM identity\n");
        ok = false;
    }
    if (diff && trace_path) ok = false;
    if (diff && ok) memcpy(&reference, &machine, sizeof(machine));
#endif
    FILE *trace = trace_path && ok ? fopen(trace_path, "w") : NULL;
    uint8_t *seen = trace ? calloc(5, TRACE_MODE_BYTES) : NULL;
    if (trace_path && (!seen || fprintf(trace, "snes-trace-v1 %zu %016" PRIx64 " %u\n",
                                       machine.rom_size, snes_rom_hash(&machine),
                                       (unsigned)machine.hirom) < 0)) {
        fprintf(stderr, "could not open or initialize trace: %s\n", trace_path);
        ok = false;
    }
    for (int i = 3; ok && i < argc; i += 2) {
        char *end;
        unsigned long frame = strtoul(argv[i], &end, 10);
        if (!argv[i][0] || *end || frame <= machine.frames || frame > 100000) {
            ok = false;
            break;
        }
        while (ok && machine.frames < frame) {
            if (play) machine.joy[0] = (uint16_t)snes_play_pad(machine.frames);
            if (trace) ok = trace_frame(trace, seen);
#ifdef SNES_RECOMPILED_HEADLESS
            else if (diff) {
                if (play) reference.joy[0] = machine.joy[0];
                uint32_t pc = 0;
                ok = snes_diff_frame(&reference, &machine, &snes_rom_code, &pc, &compiled, &interpreted);
                if (!ok) fprintf(stderr, "lockstep diverged at frame %u, PC %06" PRIx32 "\n",
                                 reference.frames, pc);
            } else snes_frame_recompiled(&machine, &snes_rom_code);
#else
            else snes_frame(&machine);
#endif
        }
        if (ok && strcmp(argv[i + 1], "-") && !capture(argv[i + 1], &machine.ppu)) {
            ok = false;
            break;
        }
    }
#ifdef SNES_RECOMPILED_HEADLESS
    if (ok && diff) {
        printf("lockstep compiled instructions=%" PRIu64 " interpreted=%" PRIu64 "\n", compiled, interpreted);
        ok = compiled != 0;
    }
#endif
    if (trace && fclose(trace) != 0) ok = false;
    free(seen);
    printf("%s %s frames=%u pc=%02x:%04x apu=%04x stopped=%u\n",
           machine.hirom ? "HiROM" : "LoROM", machine.pal ? "PAL" : "NTSC",
           machine.frames, machine.cpu.pbr, machine.cpu.pc, machine.apu.cpu.pc,
           (unsigned)machine.cpu.stopped);
    free(ipl);
    free(rom);
    return ok ? 0 : 1;
}
