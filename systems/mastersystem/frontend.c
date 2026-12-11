/* The Master System and the Game Gear behind core/frontend/system.h: ROM
 * loading, cartridge RAM kept in ROM.sav next to the game, the region, and
 * the pads (button 1 = B, button 2 = A, Start = the Master System's Pause
 * button, the Game Gear's Start). A game runs in Game Gear mode when
 * sms_gg_mode says so, or always as gamegear_system (--system gg); the
 * window then shows the Game Gear's 160x144 LCD. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input_log.h"
#include "loader.h"
#include "recomp_rt.h"
#include "sms.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "mastersystem"
#endif

static const SettingOption SETTINGS[] = {
    {"region", "Region", "auto=From the file name|ntsc=NTSC|pal=PAL", "auto",
     "auto = PAL when the file name says Europe, else NTSC; or ntsc or pal.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};
static int region = -1;
static Sms machine;
static uint8_t *rom;
static size_t rom_size;
static char sav_path[1024], misses_path[1024];

static int sys_setting(const char *key, const char *value) {
    if (strcmp(key, "region")) return 0;
    if (!strcmp(value, "auto")) region = -1;
    else if (!strcmp(value, "ntsc")) region = 0;
    else if (!strcmp(value, "pal")) region = 1;
    else return 0;
    return 1;
}

static void save_sav(void) {
    if (machine.cart.ram_used && !file_save(sav_path, machine.cart.ram, sizeof machine.cart.ram))
        fprintf(stderr, "%s: %s\n", sav_path, strerror(errno));
}

static int open_game(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen, int gg) {
    const int embedded = !path && sms_recomp_program && sms_recomp_program->rom;
    if (!path && !embedded) { snprintf(err, errlen, "usage: %s game.sms", APP_NAME); return 1; }
    if (embedded) {  /* a recompiled game: saves and states next to the program, by the ROM's name */
        rom_size = sms_recomp_program->rom_size;
        if (!(rom = malloc(rom_size))) { snprintf(err, errlen, "out of memory"); return 1; }
        memcpy(rom, sms_recomp_program->rom, rom_size);
        const char *name = sms_recomp_program->rom_name;
        for (const char *p = name; *p; p++)
            if (*p == '/' || *p == '\\') name = p + 1;
        snprintf(sav_path, sizeof sav_path, "%s%s.sav", file_program_dir(), name);
        path = sms_recomp_program->rom_name;
    } else {
        if (sms_load_rom(path, &rom, &rom_size, err, errlen)) return 1;
        snprintf(sav_path, sizeof sav_path, "%s.sav", path);
    }
    int pal = region < 0 ? strstr(path, "(Europe)") != NULL : region;
    if (sms_init(&machine, rom, rom_size, pal, gg || sms_gg_mode(rom, rom_size, path))) {  /* else the last game's machine plays on */
        free(rom), rom = NULL;
        snprintf(err, errlen, "%s: not a Master System ROM", path);
        return 1;
    }
    pal = machine.pal;  /* the Game Gear is 60 Hz only */
    /* a recompiled game notes the ROM code it interpreted in <program>.misses (read by the next build) */
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (machine.recomp_on && settings->record_misses) machine.misses = calloc(sms_miss_slots(&machine), 1);
    size_t n = 0;
    uint8_t *sav = file_read(sav_path, &n);
    if (sav && n == sizeof machine.cart.ram) memcpy(machine.cart.ram, sav, n), machine.cart.ram_used = 1;
    free(sav);
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", pal ? "PAL" : "NTSC");
    snprintf(info->state_path, sizeof info->state_path, "%.*s.state.png", (int)(strlen(sav_path) - 4), sav_path);
    info->width = info->cols = machine.vdp.gg ? GG_WIDTH : SMS_WIDTH;
    info->height = machine.vdp.gg ? GG_HEIGHT : SMS_MAX_HEIGHT;
    info->lines = machine.vdp.gg ? GG_HEIGHT : SMS_HEIGHT;  /* the 224-line mode's middle 192 lines shown */
    info->fps = (double)(pal ? SMS_CLOCK_PAL : SMS_CLOCK_NTSC) / (sms_lines(&machine) * SMS_LINE_TSTATES);
    info->aspect = 8.0 / 7.0;  /* the NTSC pixel; close enough for PAL's */
    info->sample_rate = SMS_SAMPLE_RATE;
    info->channels = 2;
    return 0;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    return open_game(path, settings, info, err, errlen, 0);
}
static int gg_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    return open_game(path, settings, info, err, errlen, 1);
}

static void sys_reset(void) { sms_reset(&machine); }


/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static void sys_play(InputFrame *in, long frame, unsigned seed) {
    (void)seed;
    long k = frame % 60;
    uint16_t pad = frame >= 60 && k < 4 ? PAD_B : 0;
    /* a Game Gear title screen waits for Start (on a Master System it is Pause) */
    if (machine.vdp.gg && frame >= 60 && frame <= 600 && k >= 30 && k < 34) pad |= PAD_START;
    if (frame > 600 && k >= 20) pad |= PAD_RIGHT;
    if (frame > 600 && k >= 40 && k < 44) pad |= PAD_A;
    in->pad[0] = pad;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    sms_frame(&machine, in->pad[0], in->pad[1]);
    if (machine.vdp.gg)
        for (unsigned y = 0; y < GG_HEIGHT; y++)
            for (unsigned x = 0; x < GG_WIDTH; x++)
                rgb[y * GG_WIDTH + x] = sms_pixel(&machine, (y + sms_gg_y(&machine)) * SMS_WIDTH + x + GG_X);
    else {  /* the active lines centred in SMS_MAX_HEIGHT, the backdrop around them */
        unsigned h = sms_height(&machine), top = (SMS_MAX_HEIGHT - h) / 2;
        uint32_t border = sms_color(&machine, 16 | (machine.vdp.reg[7] & 15));
        for (unsigned i = 0; i < SMS_WIDTH * SMS_MAX_HEIGHT; i++) {
            unsigned y = i / SMS_WIDTH;
            rgb[i] = y < top || y >= top + h ? border : sms_pixel(&machine, i - top * SMS_WIDTH);
        }
    }
    int n = (int)machine.n_samples < max ? (int)machine.n_samples : max;
    for (int i = 0; i < n; i++) samples[2 * i] = machine.samples[i], samples[2 * i + 1] = machine.samples_r[i];
    return n;
}

static const char *sys_halted(char *buf, size_t len) { (void)buf, (void)len; return NULL; }  /* a Z80 cannot jam */
static int sys_state_save(const char *path) { return sms_save(&machine, path); }
static int sys_state_load(const char *path, char *err, size_t len) { return sms_load(&machine, path, err, len) ? -1 : 0; }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }
static void sys_close(void) {
    save_sav();
    /* rewrite the misses file only when this session found new code, so the
     * next build does not rerun the recompiler for nothing */
    if (machine.misses && sms_misses_merge(&machine, misses_path)) {
        FILE *f = fopen(misses_path, "w");
        if (f) sms_misses_write(&machine, f), fclose(f);
        else fprintf(stderr, "%s: cannot write\n", misses_path);
    }
    free(machine.misses);
    machine.misses = NULL;
    free(rom);
    rom = NULL;
}

extern const SystemDetector sms_detector, gg_detector;
static const PadButton SMS_BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "1"}, {PAD_A, "2"}, {PAD_START, "Pause"}, {0, NULL}};
static const PadButton GG_BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "1"}, {PAD_A, "2"}, {PAD_START, "Start"}, {0, NULL}};
static const PadShape SMS_PAD[] = {{0, 0, 0, 100, 40, 3}, PAD_CROSS(20, 20, 9), PAD_PILL(PAD_START, 46, 30, 10, 4),
    PAD_ROUND(PAD_B, 72, 22, 12), PAD_ROUND(PAD_A, 87, 22, 12), {0}};
const System mastersystem_system = {&sms_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
                                    sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, SMS_BUTTONS, SMS_PAD, sys_play};
static const PadShape GG_PAD[] = {{0, 0, 0, 100, 50, 16}, {0, 30, 8, 40, 34, 2}, PAD_CROSS(14, 25, 7),
    PAD_ROUND(PAD_START, 80, 8, 5), PAD_ROUND(PAD_B, 81, 32, 10), PAD_ROUND(PAD_A, 92, 23, 10), {0}};
/* settings in retrocast.ini's [gamegear]; only in retrocast (a recompiled game has one system) */
const System gamegear_system = {&gg_detector, "gamegear", SETTINGS, sys_setting, gg_open, sys_reset, sys_frame,
                                sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, GG_BUTTONS, GG_PAD, sys_play};
