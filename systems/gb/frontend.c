/* The Game Boy for the SDL3 frontend (core/frontend/system.h): loading,
 * battery saves (ROM.sav: the cartridge RAM, then for MBC3 the clock and
 * when it was saved, so it moves on while the program is closed; then HuC3's
 * MCU memory, or TAMA5's clock pages and whether it runs), the
 * screen's palette, the sound. A recompiled game (gb_recompile) plays its
 * embedded ROM when started without one. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include <string.h>
#include <time.h>

#include "gb.h"
#include "recomp_rt.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "gb"
#endif

static const SettingOption SETTINGS[] = {
    {"palette", "Palette", "green=Green, as the screen|gray=Gray", "green",
     "The four shades: green = the original screen's tint, gray = neutral grays.", 1},
    {"model", "Model", "auto=From the ROM|dmg=Game Boy|cgb=Game Boy Color|cgb-e=Game Boy Color (CPU E)", "auto",
     "auto = the game's header decides; dmg = the original Game Boy; cgb and\n"
     "cgb-e colourise original Game Boy games.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

static int gray, model = GB_MODEL_AUTO;

static int sys_setting(const char *key, const char *val) {
    if (!strcmp(key, "model")) {
        if (!strcmp(val, "auto")) return model = GB_MODEL_AUTO, 1;
        if (!strcmp(val, "dmg")) return model = GB_MODEL_DMG, 1;
        if (!strcmp(val, "cgb")) return model = GB_MODEL_CGB, 1;
        if (!strcmp(val, "cgb-e")) return model = GB_MODEL_CGB_E, 1;
        return 0;
    }
    if (strcmp(key, "palette")) return 0;
    if (!strcmp(val, "green")) return gray = 0, 1;
    if (!strcmp(val, "gray")) return gray = 1, 1;
    return 0;
}

static Gb gb;
static uint8_t *rom;
static size_t rom_size;
static char sav_path[1024], misses_path[1024];
enum { RTC_BYTES = 5 + 5 + 8 };  /* the clock, as latched, the time of saving (seconds, little endian) */

/* After the clock: HuC3's MCU memory, or TAMA5's clock pages and its stopped flag. */
static uint8_t *extra(GbCart *c, size_t *n) {
    *n = c->mbc == MBC_HUC3 ? sizeof c->huc3.nvram : c->mbc == MBC_TAMA5 ? sizeof c->tama5.page + 1 : 0;
    return c->mbc == MBC_HUC3 ? c->huc3.nvram : c->tama5.page[0];
}

static void load_sav(void) {
    size_t size;
    uint8_t *d = file_read(sav_path, &size);
    GbCart *c = &gb.cart;
    size_t extra_bytes;
    uint8_t *more = extra(c, &extra_bytes);
    if (d && c->mbc == MBC_6 && size == c->ram_size + GB_MBC6_NV_SIZE) {
        memcpy(c->ram, d, c->ram_size);
        memcpy(gb_mbc6_flash(c), d + c->ram_size, GB_MBC6_NV_SIZE);
    } else if (d && (size == c->ram_size || (c->has_rtc && size == c->ram_size + RTC_BYTES + extra_bytes))) {
        memcpy(c->ram, d, c->ram_size);
        if (size > c->ram_size) {
            const uint8_t *r = d + c->ram_size;
            memcpy(c->rtc, r, 5);
            memcpy(c->rtc_latched, r + 5, 5);
            if (extra_bytes) memcpy(more, r + RTC_BYTES, extra_bytes);
            if (c->mbc == MBC_TAMA5) {
                c->tama5.stopped &= 1;
                for (int p = 0; p < 4; p++)
                    for (int i = 0; i < 16; i++) c->tama5.page[p][i] &= 15;  /* nibbles: a broken file can't overflow the clock */
            }
            uint64_t then = 0;
            for (int i = 7; i >= 0; i--) then = then << 8 | r[10 + i];
            uint64_t now = (uint64_t)time(NULL);
            if (now > then) gb_cart_rtc_advance(c, now - then);
        }
    }
    free(d);
}

static void save_sav(void) {
    GbCart *c = &gb.cart;
    if (!c->battery || !c->ram_size) return;
    if (c->mbc == MBC_6) {
        size_t size = c->ram_size + GB_MBC6_NV_SIZE;
        uint8_t *data = malloc(size);
        if (!data) {
            fprintf(stderr, "%s: out of memory\n", sav_path);
            return;
        }
        memcpy(data, c->ram, c->ram_size);
        memcpy(data + c->ram_size, gb_mbc6_flash(c), GB_MBC6_NV_SIZE);
        if (!file_save(sav_path, data, size)) fprintf(stderr, "%s: %s\n", sav_path, strerror(errno));
        free(data);
        return;
    }
    uint8_t d[sizeof c->ram + RTC_BYTES + sizeof c->huc3.nvram + sizeof c->tama5.page + 1];
    size_t n = c->ram_size;
    memcpy(d, c->ram, n);
    if (c->has_rtc) {
        memcpy(d + n, c->rtc, 5);
        memcpy(d + n + 5, c->rtc_latched, 5);
        uint64_t now = (uint64_t)time(NULL);
        for (int i = 0; i < 8; i++) d[n + 10 + i] = (uint8_t)(now >> (8 * i));
        n += RTC_BYTES;
        size_t extra_bytes;
        const uint8_t *more = extra(c, &extra_bytes);
        memcpy(d + n, more, extra_bytes);
        n += extra_bytes;
    }
    if (!file_save(sav_path, d, n)) fprintf(stderr, "%s: %s\n", sav_path, strerror(errno));
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    const int embedded = !path && gb_recomp_program && gb_recomp_program->rom;
    if (!path && !embedded) return snprintf(err, errlen, "usage: %s ROM [--frames N] [--record FILE] [--replay FILE]", APP_NAME), 2;
    if (embedded) {  /* saves and states: the ROM's file name next to the program */
        rom_size = gb_recomp_program->rom_size;
        rom = malloc(rom_size);
        if (!rom) return snprintf(err, errlen, "out of memory"), 1;
        memcpy(rom, gb_recomp_program->rom, rom_size);
        snprintf(sav_path, sizeof sav_path, "%s%s", file_program_dir(), gb_recomp_program->rom_name);
        path = gb_recomp_program->rom_name;
    } else {
        rom = file_read(path, &rom_size);
        if (!rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
        snprintf(sav_path, sizeof sav_path, "%s", path);
    }
    char msg[128];
    if (gb_load_model(&gb, rom, rom_size, model, msg, sizeof msg) != 0) return snprintf(err, errlen, "%s: %s", path, msg), 1;
    if (snprintf(info->state_path, sizeof info->state_path, "%s.state.png", sav_path) >= (int)sizeof info->state_path)
        return snprintf(err, errlen, "%s: the path is too long", path), 1;
    if (snprintf(sav_path + strlen(sav_path), sizeof sav_path - strlen(sav_path), ".sav") >= (int)(sizeof sav_path - strlen(sav_path)))
        return snprintf(err, errlen, "%s: the path is too long", path), 1;
    if (gb.cart.battery) load_sav();
    /* recompiled game: note the ROM code interpreted, in <program>.misses (read by the next build) */
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (gb.recomp_on && settings->record_misses) gb.misses = calloc(gb_miss_slots(&gb), 1);
    const char *name = path;  /* the settings' palette is for DMG games on a DMG; CGB games bring their own colours */
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", gb.cgb ? "Game Boy Color" : "Game Boy");
    info->width = info->cols = 160;
    info->height = info->lines = 144;
    info->fps = 4194304.0 / 70224;  /* 59.73 Hz */
    info->aspect = 1.0;
    info->sample_rate = GB_SAMPLE_RATE;
    info->channels = 2;  /* NR51 pans each channel left, right or both */
    return 0;
}

/* The power button keeps cartridge storage and resets the board registers. */
static void sys_reset(void) {
    static Gb next;
    char err[128];
    if (gb_load_model(&next, rom, rom_size, model, err, sizeof err)) return;
    next.misses = gb.misses;
    memcpy(next.cart.ram, gb.cart.ram, sizeof next.cart.ram);
    memcpy(next.cart.rtc, gb.cart.rtc, sizeof next.cart.rtc);
    if (next.cart.mbc == MBC_HUC3)
        memcpy(next.cart.huc3.nvram, gb.cart.huc3.nvram, sizeof next.cart.huc3.nvram);
    if (next.cart.mbc == MBC_6)
        memcpy(gb_mbc6_flash(&next.cart), gb_mbc6_flash(&gb.cart), GB_MBC6_NV_SIZE);
    gb_free(&gb);
    gb = next;
    gb.cpu.bus = &gb;
    next.cart.rom = NULL;
}

/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static void sys_play(InputFrame *in, long i, unsigned seed) {
    (void)seed;
    long k = i % 90;  /* Start and A taps to get past menus, then some walking right */
    in->pad[0] = k < 5 ? PAD_START : k >= 45 && k < 48 ? PAD_A : i > 900 && k >= 60 ? PAD_RIGHT : 0;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    static const uint32_t GREEN[4] = {0xE0F8D0, 0x88C070, 0x346856, 0x081820};
    static const uint32_t GRAY[4] = {0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000};
    const uint32_t *pal = gray ? GRAY : GREEN;
    gb_set_pad(&gb, (uint8_t)in->pad[0]);  /* the Game Boy's buttons: the low byte */
    gb_run_frame(&gb);
    if (gb.cgb)  /* RGB555; 5 bits to 8 as (c << 3) | (c >> 2) */
        for (int i = 0; i < 160 * 144; i++) {
            uint32_t c = gb.frame[i], r = c & 31, gr = c >> 5 & 31, b = c >> 10 & 31;
            rgb[i] = (r << 3 | r >> 2) << 16 | (gr << 3 | gr >> 2) << 8 | (b << 3 | b >> 2);
        }
    else
        for (int i = 0; i < 160 * 144; i++) rgb[i] = pal[gb.frame[i] & 3];
    return gb_apu_take_samples(&gb, samples, max);
}

static const char *sys_halted(char *buf, size_t len) {
    if (!gb.cpu.jammed) return NULL;
    snprintf(buf, len, "CPU locked up at $%04X\nF5 reset, F4 load state", (uint16_t)(gb.cpu.pc - 1));
    return buf;
}

static int sys_state_save(const char *path) { return gb_state_save(&gb, path); }
static int sys_state_load(const char *path, char *err, size_t errlen) { return gb_state_load(&gb, path, err, errlen); }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }

static void sys_close(void) {
    save_sav();
    /* rewrite the misses file only when this session found new ROM code, so
     * the next build does not rerun the recompiler for nothing */
    if (gb.misses && gb_misses_merge(&gb, misses_path) != 0) {
        FILE *f = fopen(misses_path, "w");
        if (f) gb_misses_write(&gb, f), fclose(f);
        else fprintf(stderr, "%s: cannot write\n", misses_path);
    }
    free(gb.misses);
    gb_free(&gb);
    free(rom);
}

extern const SystemDetector gb_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_A, "A"}, {PAD_B, "B"}, {PAD_SELECT, "Select"}, {PAD_START, "Start"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 56, 8}, PAD_CROSS(22, 24, 9), PAD_ROUND(PAD_B, 70, 30, 13), PAD_ROUND(PAD_A, 86, 20, 13),
    PAD_PILL(PAD_SELECT, 40, 44, 10, 4), PAD_PILL(PAD_START, 56, 44, 10, 4), {0}};
const System gb_system = {&gb_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
    sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
