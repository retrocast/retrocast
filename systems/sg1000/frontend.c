/* The SG-1000 and the ColecoVision behind core/frontend/system.h. The
 * SG-1000: button 1 = B, button 2 = A, Start = the Pause button. The
 * ColecoVision (colecovision_system, settings in retrocast.ini's
 * [colecovision]): its BIOS by the bios setting (a file name beside the
 * program or the game, or a full path), the left and right buttons on B and
 * A, the keypad's 1, 2, 3, 4, * and # on Start, Select, X, Y, L and R, and
 * every digit on the keyboard's. No cartridge keeps a save of its own. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "input_log.h"
#include "recomp_rt.h"
#include "sg1000.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "sg1000"
#endif

static const SettingOption SG_SETTINGS[] = {
    {"region", "Region", "auto=From the file name|ntsc=NTSC|pal=PAL", "auto",
     "auto = PAL when the file name says Europe, else NTSC; or ntsc or pal.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};
static const SettingOption CV_SETTINGS[] = {
    {"region", "Region", "auto=From the file name|ntsc=NTSC|pal=PAL", "auto",
     "auto = PAL when the file name says Europe, else NTSC; or ntsc or pal.", 0},
    {"bios", NULL, NULL, "coleco.rom",
     "The ColecoVision BIOS (8 KB): a file name next to the program or the\n"
     "game, or a full path.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};
enum { KEY_FRAMES = 6 };  /* a typed digit is held this long */

static int region = -1;
static char bios_name[512] = "coleco.rom";
static Sg machine;
static uint8_t *rom, *bios;
static int typed, typed_left;  /* a digit's keypad code: set by key, read by frame, never at the same time (system.h) */

static int sys_setting(const char *key, const char *value) {
    if (!strcmp(key, "bios")) return strlen(value) < sizeof bios_name && (strcpy(bios_name, value), 1);
    if (strcmp(key, "region")) return 0;
    if (!strcmp(value, "auto")) region = -1;
    else if (!strcmp(value, "ntsc")) region = 0;
    else if (!strcmp(value, "pal")) region = 1;
    else return 0;
    return 1;
}

static void sys_close(void) {
    free(rom), rom = NULL;
    free(bios), bios = NULL;
}

static int open_game(const char *path, SysInfo *info, char *err, size_t errlen, int coleco) {
    size_t size = 0, bios_size = 0;
    uint8_t *new_rom = NULL, *new_bios = NULL;
    if (!path && sg_recomp_program && sg_recomp_program->rom) {  /* a recompiled game's own ROM */
        size = sg_recomp_program->rom_size;
        if ((new_rom = malloc(size))) memcpy(new_rom, sg_recomp_program->rom, size);
        path = sg_recomp_program->rom_name;
    } else if (path) {
        new_rom = file_read(path, &size);
    } else {
        return snprintf(err, errlen, "usage: %s game.%s", APP_NAME, coleco ? "col" : "sg"), 2;
    }
    if (!new_rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
    int pal = region < 0 ? strstr(path, "(Europe") != NULL : region, failed;
    /* the inits check before they touch the machine: on failure the last game plays on */
    if (coleco) {
        new_bios = file_read_beside(bios_name, path, &bios_size);
        if (!new_bios || bios_size != 0x2000) {
            snprintf(err, errlen, "The ColecoVision needs its BIOS (8 KB): put it next to the program as %s,\n"
                                  "or set bios in retrocast.ini's [colecovision].", bios_name);
            failed = 1;
        } else if ((failed = sg_init_coleco(&machine, new_rom, size, new_bios, bios_size, pal)) != 0) {
            snprintf(err, errlen, "%s: not a ColecoVision cartridge (up to 32 KB)", path);
        }
    } else if ((failed = sg_init(&machine, new_rom, size, pal)) != 0) {
        snprintf(err, errlen, "%s: not an SG-1000 cartridge (up to 48 KB)", path);
    }
    if (failed) {
        free(new_rom), free(new_bios);
        return 1;
    }
    sys_close();
    rom = new_rom, bios = new_bios;
    typed = typed_left = 0;
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", pal ? "PAL" : "NTSC");
    snprintf(info->state_path, sizeof info->state_path, "%s.state.png", path);
    info->width = info->cols = TMS9918_WIDTH;
    info->height = info->lines = TMS9918_HEIGHT;
    info->fps = (double)(pal ? SG_CLOCK_PAL : SG_CLOCK_NTSC) / (sg_lines(&machine) * SG_LINE_TSTATES);
    info->aspect = 8.0 / 7.0;
    info->sample_rate = SG_SAMPLE_RATE;
    info->channels = 1;
    return 0;
}

static int sg_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    (void)settings;
    return open_game(path, info, err, errlen, 0);
}
static int cv_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    (void)settings;
    return open_game(path, info, err, errlen, 1);
}

static void sys_reset(void) { sg_reset(&machine); }

/* --play (retrocast --headless): scripted input, as sg_headless --play gives it */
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
    if (typed) typed_left = KEY_FRAMES, machine.keypad_held = (uint8_t)typed, typed = 0;
    else if (typed_left && !--typed_left) machine.keypad_held = 0;
    sg_frame(&machine, in->pad[0], in->pad[1]);
    for (unsigned i = 0; i < TMS9918_WIDTH * TMS9918_HEIGHT; i++) rgb[i] = tms9918_rgb(machine.vdp.frame[i] & 15);
    int n = (int)machine.n_samples < max ? (int)machine.n_samples : max;
    memcpy(samples, machine.samples, (size_t)n * sizeof *samples);
    return n;
}

static const char *sys_halted(char *buf, size_t len) { (void)buf, (void)len; return NULL; }  /* a Z80 cannot jam */
/* shortcut: no save states yet (P6 of #70) */
static int sys_state_save(const char *path) { (void)path; errno = ENOSYS; return -1; }
static int sys_state_load(const char *path, char *err, size_t len) {
    (void)path;
    snprintf(err, len, "save states are not there yet for this system");
    return -1;
}

static const char *sg_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }
/* shortcut: a typed digit is not in recordings, as on the Atari 5200 (InputFrame has no room for it yet) */
static const char *cv_key(int key, char *buf, size_t len) {
    (void)buf, (void)len;
    static const uint8_t codes[10] = {0x0A, 0x0D, 0x07, 0x0C, 0x02, 0x03, 0x0E, 0x05, 0x01, 0x0B};  /* 0-9, MAME's coleco */
    if (key >= '0' && key <= '9') typed = codes[key - '0'];
    return NULL;
}

extern const SystemDetector sg_detector, coleco_detector;
static const PadButton SG_BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "1"}, {PAD_A, "2"}, {PAD_START, "Pause"}, {0, NULL}};
static const PadShape SG_PAD[] = {{0, 0, 0, 100, 40, 3}, PAD_CROSS(20, 20, 9), PAD_PILL(PAD_START, 46, 30, 10, 4),
    PAD_ROUND(PAD_B, 72, 22, 12), PAD_ROUND(PAD_A, 87, 22, 12), {0}};
const System sg1000_system = {&sg_detector, APP_NAME, SG_SETTINGS, sys_setting, sg_open, sys_reset, sys_frame,
                              sys_halted, sys_state_save, sys_state_load, sg_key, sys_close, NULL, SG_BUTTONS, SG_PAD, sys_play};
static const PadButton CV_BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "Left"}, {PAD_A, "Right"}, {PAD_START, "1"}, {PAD_SELECT, "2"},
    {PAD_X, "3"}, {PAD_Y, "4"}, {PAD_L, "*"}, {PAD_R, "#"}, {0, NULL}};
/* the controller: a stick, a side button each side, a 12-key keypad (the six on the pad marked) */
static const PadShape CV_PAD[] = {{0, 0, 0, 100, 64, 6}, PAD_STICK(24, 22, 30, 12), PAD_ROUND(PAD_B, 8, 50, 9), PAD_ROUND(PAD_A, 40, 50, 9),
    {PAD_START, 57.5, 8.5, 9, 7, 1.5f}, {PAD_SELECT, 70.5, 8.5, 9, 7, 1.5f}, {PAD_X, 83.5, 8.5, 9, 7, 1.5f},
    {PAD_Y, 57.5, 18.5, 9, 7, 1.5f}, {0, 70.5, 18.5, 9, 7, 1.5f}, {0, 83.5, 18.5, 9, 7, 1.5f},
    {0, 57.5, 28.5, 9, 7, 1.5f}, {0, 70.5, 28.5, 9, 7, 1.5f}, {0, 83.5, 28.5, 9, 7, 1.5f},
    {PAD_L, 57.5, 38.5, 9, 7, 1.5f}, {0, 70.5, 38.5, 9, 7, 1.5f}, {PAD_R, 83.5, 38.5, 9, 7, 1.5f}, {0}};
const System colecovision_system = {&coleco_detector, "colecovision", CV_SETTINGS, sys_setting, cv_open, sys_reset, sys_frame,
                                    sys_halted, sys_state_save, sys_state_load, cv_key, sys_close, NULL, CV_BUTTONS, CV_PAD, sys_play};
