/* The MSX1 behind core/frontend/system.h: a cartridge, the BIOS by the bios
 * setting (a file name beside the program or the game, or a full path: 32
 * KB, or C-BIOS's main and logo ROMs joined), the pads as the two joysticks
 * (pad 1 also the cursor keys, Space, M, Return, Esc, F1 and F5), and the
 * keyboard's letters, digits, Space, Return, Esc and Backspace typed on the
 * MSX's. Game Master II's battery SRAM is saved beside its cartridge. A
 * recompiled game plays its embedded ROM when started without one, and notes
 * the ROM code it had to interpret in NAME.misses for the next build. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "file.h"
#include "input_log.h"
#include "msx.h"
#include "recomp_rt.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "msx"
#endif

static const SettingOption SETTINGS[] = {
    {"region", "Region", "auto=From the file name|ntsc=NTSC|pal=PAL", "auto",
     "auto = PAL when the file name says Europe, else NTSC; or ntsc or pal.", 0},
    {"bios", NULL, NULL, "msx.rom",
     "The MSX BIOS (32 KB, or C-BIOS's main and logo ROMs joined: 48 KB): a\n"
     "file name next to the program or the game, or a full path.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};
enum { KEY_FRAMES = 6 };  /* a typed key is held this long */

static int region = -1;
static char bios_name[512] = "msx.rom";
static Msx machine;
static uint8_t *rom, *bios;
static int typed = -1, typed_left;  /* row * 8 + bit: set by key, read by frame, never at the same time (system.h) */

static int sys_setting(const char *key, const char *value) {
    if (!strcmp(key, "bios")) return strlen(value) < sizeof bios_name && (strcpy(bios_name, value), 1);
    if (strcmp(key, "region")) return 0;
    if (!strcmp(value, "auto")) region = -1;
    else if (!strcmp(value, "ntsc")) region = 0;
    else if (!strcmp(value, "pal")) region = 1;
    else return 0;
    return 1;
}

static char misses_path[1024], save_path[1024];
static uint8_t saved_sram[sizeof machine.sram];

/* a recompiled game: the ROM code it had to interpret, kept for the next build */
static void misses_flush(void) {
    if (machine.misses && msx_misses_save(&machine, misses_path)) fprintf(stderr, "%s: cannot write\n", misses_path);
    free(machine.misses), machine.misses = NULL;
}

static int save_battery(void) {
    if (!*save_path || !memcmp(machine.sram, saved_sram, sizeof saved_sram)) return 1;
    char temp[sizeof save_path + 32];
#ifdef _WIN32
    unsigned long process = (unsigned long)GetCurrentProcessId();
#else
    unsigned long process = (unsigned long)getpid();
#endif
    snprintf(temp, sizeof temp, "%s.%lu.tmp", save_path, process);
    int ok = file_save(temp, machine.sram, sizeof machine.sram);
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(temp, save_path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
        ok = rename(temp, save_path) == 0;
#endif
    }
    if (!ok) {
        remove(temp);
        return 0;
    }
    memcpy(saved_sram, machine.sram, sizeof saved_sram);
    return 1;
}

static void sys_close(void) {
    if (!save_battery()) fprintf(stderr, "%s: cannot write battery SRAM\n", save_path);
    save_path[0] = 0;
    misses_flush();
    free(rom), rom = NULL;
    free(bios), bios = NULL;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    const int record_misses = settings->record_misses;
    size_t size = 0, bios_size = 0;
    uint8_t *new_rom = NULL, *new_bios = NULL;
    const int embedded = !path && msx_recomp_program && msx_recomp_program->rom;
    if (embedded) {  /* a recompiled game's own ROM */
        size = msx_recomp_program->rom_size;
        if ((new_rom = malloc(size))) memcpy(new_rom, msx_recomp_program->rom, size);
        path = msx_recomp_program->rom_name;
    } else if (path) {
        new_rom = file_read(path, &size);
    } else {
        return snprintf(err, errlen, "usage: %s game.rom", APP_NAME), 2;
    }
    if (!new_rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
    int pal = region < 0 ? strstr(path, "(Europe") != NULL : region;
    misses_flush();  /* msx_init clears the machine; shortcut: a failed open leaves the last game playing unrecorded */
    /* msx_init checks before it touches the machine: on failure the last game plays on */
    if (!(new_bios = file_read_beside(bios_name, path, &bios_size)) || (bios_size != 0x8000 && bios_size != 0xC000)) {
        free(new_rom), free(new_bios);
        return snprintf(err, errlen, "The MSX needs a BIOS (32 KB, or C-BIOS's main and logo joined): put it next to\n"
                                     "the program as %s, or set bios in retrocast.ini's [msx].", bios_name), 1;
    }
    char next_save[sizeof save_path] = "";
    if (msx_special_mapper(new_rom, size) == MSX_GAMEMASTER2 &&
        snprintf(next_save, sizeof next_save, "%s%s.sav", embedded ? file_program_dir() : "", path) >= (int)sizeof next_save) {
        free(new_rom), free(new_bios);
        return snprintf(err, errlen, "%s: the battery save path is too long", path), 1;
    }
    if (!save_battery()) {
        free(new_rom), free(new_bios);
        return snprintf(err, errlen, "%s: cannot write battery SRAM", save_path), 1;
    }
    if (msx_init(&machine, new_rom, size, new_bios, bios_size, pal)) {
        free(new_rom), free(new_bios);
        return snprintf(err, errlen, "%s: not an MSX cartridge (up to 4 MB)", path), 1;
    }
    free(rom), free(bios);
    rom = new_rom, bios = new_bios;
    strcpy(save_path, next_save);
    long long saved_length = *save_path ? file_size(save_path) : -1;
    if (saved_length >= 0) {
        size_t saved_size = 0;
        uint8_t *saved = saved_length == (long long)sizeof machine.sram ? file_read(save_path, &saved_size) : NULL;
        if (saved && saved_size == sizeof machine.sram) {
            memcpy(machine.sram, saved, saved_size);
        } else {
            fprintf(stderr, "%s: cannot read 8 KB of battery SRAM\n", save_path);
            save_path[0] = 0;
        }
        free(saved);
    }
    memcpy(saved_sram, machine.sram, sizeof saved_sram);
    typed = -1, typed_left = 0;
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", pal ? "PAL" : "NTSC");
    /* a recompiled game's own ROM: its states next to the program */
    snprintf(info->state_path, sizeof info->state_path, "%s%s.state.png", embedded ? file_program_dir() : "", path);
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (machine.recomp_on && record_misses && (machine.misses = calloc(msx_miss_slots(&machine), 1)) == NULL) fprintf(stderr, "out of memory: no misses kept\n");
    info->width = info->cols = TMS9918_WIDTH;
    info->height = info->lines = TMS9918_HEIGHT;
    info->fps = (double)(pal ? MSX_CLOCK_PAL : MSX_CLOCK_NTSC) / (msx_lines(&machine) * MSX_LINE_TSTATES);
    info->aspect = 8.0 / 7.0;
    info->sample_rate = MSX_SAMPLE_RATE;
    info->channels = 1;
    return 0;
}

static void sys_reset(void) { msx_reset(&machine); }

/* --play (retrocast --headless): scripted input, as msx_headless --play gives it */
static void sys_play(InputFrame *in, long frame, unsigned seed) {
    (void)seed;
    long k = frame % 60;
    uint16_t pad = frame >= 60 && k < 4 ? PAD_B : 0;
    if (frame >= 600 && frame < 900 && k >= 30 && k < 34) pad |= PAD_START;
    if (frame > 600 && k >= 20) pad |= PAD_RIGHT;
    if (frame > 600 && k >= 40 && k < 44) pad |= PAD_A;
    in->pad[0] = pad;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    if (typed >= 0) {
        memset(machine.typed, 0, sizeof machine.typed);
        machine.typed[typed >> 3] = (uint8_t)(1 << (typed & 7));
        typed_left = KEY_FRAMES, typed = -1;
    } else if (typed_left && !--typed_left) {
        memset(machine.typed, 0, sizeof machine.typed);
    }
    msx_frame(&machine, in->pad[0], in->pad[1]);
    for (unsigned i = 0; i < TMS9918_WIDTH * TMS9918_HEIGHT; i++) rgb[i] = tms9918_rgb(machine.vdp.frame[i] & 15);
    int n = (int)machine.n_samples < max ? (int)machine.n_samples : max;
    memcpy(samples, machine.samples, (size_t)n * sizeof *samples);
    return n;
}

static const char *sys_halted(char *buf, size_t len) { (void)buf, (void)len; return NULL; }  /* a Z80 cannot jam */
static int sys_state_save(const char *path) { return msx_save(&machine, path); }
static int sys_state_load(const char *path, char *err, size_t len) { return msx_load(&machine, path, err, len) ? -1 : 0; }

/* A key on the MSX's matrix (the international layout: the MSX2 Technical
 * Handbook), row * 8 + bit, or -1. shortcut: letters, digits and a few
 * keys, one at a time, not in recordings; Shift, Ctrl and the symbols wait
 * for a keyboard of their own (P5's follow-up). */
static int matrix_key(int key) {
    if (key >= '0' && key <= '7') return key - '0';
    if (key == '8' || key == '9') return 8 + key - '8';
    if (key >= 'a' && key <= 'z') {
        int i = key - 'a' + 6;  /* A is row 2, bit 6 */
        return (2 + i / 8) * 8 + i % 8;
    }
    switch (key) {
    case ' ': return 8 * 8 + 0;
    case '\r': return 7 * 8 + 7;  /* Return */
    case 0x1B: return 7 * 8 + 2;  /* Esc */
    case '\b': return 7 * 8 + 5;  /* Backspace */
    case '-': return 1 * 8 + 2;
    case ',': return 2 * 8 + 2;
    case '.': return 2 * 8 + 3;
    default: return -1;
    }
}

static const char *sys_key(int key, char *buf, size_t len) {
    (void)buf, (void)len;
    int k = matrix_key(key);
    if (k >= 0) typed = k;
    return NULL;
}

extern const SystemDetector msx_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "Trigger A / Space"}, {PAD_A, "Trigger B / M"}, {PAD_START, "F1"},
    {PAD_SELECT, "F5"}, {PAD_X, "Return"}, {PAD_Y, "Esc"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 40, 3}, PAD_CROSS(20, 20, 9), PAD_PILL(PAD_SELECT, 40, 30, 9, 4), PAD_PILL(PAD_START, 52, 30, 9, 4),
    PAD_ROUND(PAD_Y, 72, 10, 8), PAD_ROUND(PAD_X, 86, 10, 8), PAD_ROUND(PAD_B, 72, 26, 12), PAD_ROUND(PAD_A, 87, 26, 12), {0}};
const System msx_system = {&msx_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
                           sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
