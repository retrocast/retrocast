/* SameBoy's core without a window, for tools/reference/gb_sameboy.py: runs a
 * game from power-on through the boot ROM, then writes OUT/NNNNN.ram (WRAM,
 * all of it, then HRAM) and OUT/NNNNN.ppm at the given frames, counted from
 * the end of the boot ROM (ours starts in the state the boot ROM leaves).
 *   gb_sameboy ROM BOOTDIR dmg|cgb FRAMES(a,b,...) OUT
 * Built by gb_sameboy.py against SameBoy's Core/ (https://github.com/LIJI32/SameBoy). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Core/gb.h"
#include "Core/random.h"

static uint32_t rgb(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b) { (void)gb; return (uint32_t)r << 16 | g << 8 | b; }
static void quiet(GB_gameboy_t *gb, const char *s, GB_log_attributes_t a) { (void)gb; (void)s; (void)a; }
/* the Pocket Camera's sensor: ours's stand-in gradient (systems/gb/runtime/cart.c camera_sensor) */
static uint8_t sensor(GB_gameboy_t *gb, uint8_t x, uint8_t y) { (void)gb; return (uint8_t)((x * 255 / 127 + y * 255 / 111) / 2); }

int main(int argc, char **argv) {
    if (argc != 6) { fprintf(stderr, "usage: gb_sameboy ROM BOOTDIR dmg|cgb FRAMES OUT\n"); return 2; }
    int cgb = !strcmp(argv[3], "cgb");
    GB_random_set_enabled(false);  /* RAM zero at power-on, as ours */
    GB_gameboy_t *gb = GB_init(GB_alloc(), cgb ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", argv[2], cgb ? "cgb_boot.bin" : "dmg_boot.bin");
    if (GB_load_boot_rom(gb, path) || GB_load_rom(gb, argv[1])) { fprintf(stderr, "cannot load %s\n", path); return 2; }
    static uint32_t px[256 * 224];
    GB_set_log_callback(gb, quiet);
    GB_set_rgb_encode_callback(gb, rgb);
    GB_set_color_correction_mode(gb, GB_COLOR_CORRECTION_DISABLED);  /* ours shows the raw 5-bit colours */
    GB_set_pixels_output(gb, px);
    GB_set_camera_get_pixel_callback(gb, sensor);
    for (int i = 0; i < 60 * 30 && !gb->boot_rom_finished; i++) GB_run_frame(gb);
    if (!gb->boot_rom_finished) { fprintf(stderr, "boot ROM did not finish\n"); return 1; }
    long last = 0;
    for (char *p = argv[4]; *p; p++) if (strtol(p, NULL, 10) > last && (p == argv[4] || p[-1] == ',')) last = strtol(p, NULL, 10);
    for (long f = 1; f <= last; f++) {
        GB_run_frame(gb);
        int hit = 0;
        for (char *p = argv[4]; *p; p++)
            if ((p == argv[4] || p[-1] == ',') && strtol(p, NULL, 10) == f) hit = 1;
        if (!hit) continue;
        size_t n;
        uint8_t *ram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, &n, NULL), *hram;
        size_t hn;
        hram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_HRAM, &hn, NULL);
        snprintf(path, sizeof path, "%s/%05ld.ram", argv[5], f);
        FILE *o = fopen(path, "wb");
        if (!o) { perror(path); return 2; }
        fwrite(ram, 1, n, o);
        fwrite(hram, 1, hn, o);
        fclose(o);
        snprintf(path, sizeof path, "%s/%05ld.ppm", argv[5], f);
        if (!(o = fopen(path, "wb"))) { perror(path); return 2; }
        fprintf(o, "P6\n160 144\n255\n");
        for (int i = 0; i < 160 * 144; i++) fputc(px[i] >> 16 & 255, o), fputc(px[i] >> 8 & 255, o), fputc(px[i] & 255, o);
        fclose(o);
    }
    return 0;
}
