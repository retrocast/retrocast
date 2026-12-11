#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "atari.h"
#include "loader.h"
#include "palette.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "atari2600"
#endif

static const SettingOption SETTINGS[] = {
    {"region", "Region", "auto=From the ROM|ntsc=NTSC|pal=PAL", "auto",
     "The TV standard the game runs on: auto = from the game itself; ntsc or pal.", 0},
    {"mapper", "Mapper", "auto=From the ROM|2k|4k|f8|f6|f4|f8sc|f6sc|f4sc|fa|e0|e7|3f|fe|f0|ua|cv|dpc|3e|sc", "auto",
     "The cartridge's bank switching: auto = found from the ROM; set it for a\n"
     "game found wrong.", 0},
    {"controllers", "Controllers", "auto=Auto|joysticks=Joysticks|left-paddles=Left paddles|right-paddles=Right paddles|paddles=Both paddles",
     "auto", "Override cartridge controller detection on the next launch.", 0},
    {"left_difficulty", "Left difficulty", "auto=From the ROM|b=B (Amateur)|a=A (Pro)", "auto",
     "Set the left console switch. From the ROM restores the cartridge default.", 1},
    {"right_difficulty", "Right difficulty", "auto=From the ROM|b=B (Amateur)|a=A (Pro)", "auto",
     "Set the right console switch. From the ROM restores the cartridge default.", 1},
    {"tv_type", "TV type", "color=Color|bw=B&W", "color",
     "Set the console's TV-type switch. The cartridge chooses how to use it.", 1},
    {NULL, NULL, NULL, NULL, NULL, 0},
};
static int region = -1, controllers = -1;
static A26CartType mapper = A26_CART_AUTO;
static Atari2600 machine;
static uint8_t *rom;
static size_t rom_size;
static int selected_pal;
static unsigned configured_mask, configured_switches;
static unsigned pending_switches;
static int switches_pending;

static unsigned switch_mask(const char *key) {
    if (!strcmp(key, "left_difficulty")) return A26_SWITCH_LEFT;
    if (!strcmp(key, "right_difficulty")) return A26_SWITCH_RIGHT;
    if (!strcmp(key, "tv_type")) return A26_SWITCH_COLOR;
    return 0;
}

static unsigned current_switches(void) {
    return switches_pending ? pending_switches : machine.bus.riot.input_b & A26_SWITCH_MASK;
}

static int switch_setting(unsigned mask, const char *value) {
    int on;
    int automatic = mask != A26_SWITCH_COLOR && !strcmp(value, "auto");
    if (automatic) on = (machine.difficulty & mask) != 0;
    else if (!strcmp(value, mask == A26_SWITCH_COLOR ? "color" : "a")) on = 1;
    else if (!strcmp(value, mask == A26_SWITCH_COLOR ? "bw" : "b")) on = 0;
    else return 0;

    if (rom) {
        pending_switches = (current_switches() & ~mask) | (on ? mask : 0);
        switches_pending = 1;
    } else {
        configured_mask = (configured_mask & ~mask) | (automatic ? 0 : mask);
        configured_switches = (configured_switches & ~mask) | (on ? mask : 0);
    }
    return 1;
}

static const char *sys_setting_value(const char *key) {
    unsigned mask = switch_mask(key);
    if (!mask) return NULL;
    int on = (current_switches() & mask) != 0;
    if (mask == A26_SWITCH_COLOR) return on ? "color" : "bw";
    return on ? "a" : "b";
}

static void sys_prepare_input(InputFrame *in, int replaying) {
    if (!switches_pending) return;
    if (!replaying) {
        in->flags |= A26_INPUT_SWITCHES;
        if (pending_switches & A26_SWITCH_COLOR) in->flags |= A26_INPUT_COLOR;
        if (pending_switches & A26_SWITCH_LEFT) in->flags |= A26_INPUT_LEFT;
        if (pending_switches & A26_SWITCH_RIGHT) in->flags |= A26_INPUT_RIGHT;
    }
    switches_pending = 0;
}

static int sys_setting(const char *key, const char *value) {
    unsigned mask = switch_mask(key);
    if (mask) return switch_setting(mask, value);
    if (!strcmp(key, "region")) {
        if (!strcmp(value, "auto")) region = -1;
        else if (!strcmp(value, "ntsc")) region = 0;
        else if (!strcmp(value, "pal")) region = 1;
        else return 0;
        return 1;
    }
    if (!strcmp(key, "controllers")) {
        int mode = a26_controller_mode(value);
        if (mode == -2) return 0;
        controllers = mode;
        return 1;
    }
    if (!strcmp(key, "mapper")) {
        static const char *const names[] = {"auto", "2k", "4k", "f8", "f6", "f4", "f8sc", "f6sc", "f4sc", "fa", "e0", "e7", "3f", "fe", "f0", "ua", "cv", "dpc", "3e", "sc"};
        for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
            if (!strcmp(value, names[i])) { mapper = (A26CartType)i; return 1; }
        }
    }
    return 0;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    (void)settings;
    int embedded = !path && a26_recomp_program.code && a26_recomp_program.code->image;
    if (!path && !embedded) { snprintf(err, errlen, "usage: atari2600 ROM [--frames N]"); return 1; }
    if (embedded) {
        path = a26_recomp_program.code->name;
        rom_size = a26_recomp_program.code->size;
        rom = malloc(rom_size);
        if (!rom) { snprintf(err, errlen, "out of memory"); return 1; }
        memcpy(rom, a26_recomp_program.code->image, rom_size);
    } else if (a26_load_rom(path, &rom, &rom_size, err, errlen)) return 1;
    selected_pal = region < 0 && a26_recomp_program.code ? a26_recomp_program.pal : region;
    if (mapper == A26_CART_AUTO && a26_recomp_program.code) mapper = (A26CartType)a26_recomp_program.mapper;
    if (a26_init(&machine, rom, rom_size, mapper, selected_pal)) {
        snprintf(err, errlen, "unsupported ROM size for selected mapper");
        free(rom); rom = NULL; return 1;
    }
    selected_pal = machine.pal;
    if (controllers >= 0) machine.paddle_ports = (unsigned)controllers;
    if (a26_recomp_program.code && !machine.program) {
        snprintf(err, errlen, "ROM or hardware configuration does not match compiled code");
        free(rom); rom = NULL; return 1;
    }
    const char *name = path;
    for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", selected_pal ? "PAL" : "NTSC");
    if (embedded) snprintf(info->state_path, sizeof info->state_path, "%s%s.state.png", file_program_dir(), name);
    else snprintf(info->state_path, sizeof info->state_path, "%s.state.png", path);
    info->width = info->cols = A26_WIDTH;
    info->height = info->lines = selected_pal ? 274 : 228; // Stella 7.0's window (FrameManager.hxx)
    info->fps = selected_pal ? 50.0 : 60.0;
    info->aspect = 2.0 * info->height / 240;  // Stella's correct_aspect: the window fills 320x240 (4:3)
    info->analog = machine.paddle_ports != 0;
    info->players = 2 + (int)(machine.paddle_ports & 1) + (int)(machine.paddle_ports >> 1);
    info->sample_rate = 44100;
    info->channels = 1;
    info->prepare_input = sys_prepare_input;
    info->setting_value = sys_setting_value;
    pending_switches = (machine.bus.riot.input_b & A26_SWITCH_MASK & ~configured_mask) |
                       (configured_switches & configured_mask);
    switches_pending = configured_mask != 0;
    configured_mask = configured_switches = 0;
    return 0;
}

static void sys_reset(void) { (void)a26_reset(&machine); }

/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static void sys_play(InputFrame *in, long frame, unsigned seed) {
    (void)seed;
    static const uint16_t directions[] = {PAD_RIGHT, PAD_UP, PAD_LEFT, PAD_DOWN};
    *in = (InputFrame){0};
    if (frame >= 30 && frame < 35) in->pad[0] |= PAD_START;
    if (frame >= 60 && frame % 20 < 10) in->pad[0] |= PAD_A;
    if (frame >= 75) in->pad[0] |= directions[(frame / 25) % 4];
}

static int sys_frame(const InputFrame *input, uint32_t *rgb, float *samples, int max) {
    a26_frame(&machine, input);
    unsigned top = selected_pal ? 32 : 23;
    unsigned lines = selected_pal ? 274 : 228;
    for (unsigned i = 0; i < A26_WIDTH * lines; i++) {
        uint8_t pixel = machine.tia.frame[top * A26_WIDTH + i];
        rgb[i] = a26_palette_color((pixel & 1) ? 0 : pixel, selected_pal);
    }
    return a26_tia_samples(&machine.tia, samples, max);
}

static const char *sys_halted(char *buf, size_t len) {
    if (!machine.bus.cpu.jammed) return NULL;
    snprintf(buf, len, "CPU halted at $%04X", machine.bus.cpu.pc);
    return buf;
}
static int sys_state_save(const char *path) { return a26_save(&machine, path); }
static int sys_state_load(const char *path, char *err, size_t len) {
    if (!a26_load(&machine, path)) {
        switches_pending = 0;
        return 0;
    }
    snprintf(err, len, "Could not load Atari 2600 state"); return -1;
}
static const char *sys_key(int key, char *buf, size_t len) { (void)key; (void)buf; (void)len; return NULL; }
static void sys_close(void) { free(rom); rom = NULL; }

extern const SystemDetector a26_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_A, "Fire"}, {PAD_SELECT, "Select"}, {PAD_START, "Reset"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 60, 6}, PAD_STICK(34, 32, 40, 16), PAD_ROUND(PAD_A, 80, 16, 14),
    PAD_PILL(PAD_SELECT, 72, 46, 10, 4), PAD_PILL(PAD_START, 88, 46, 10, 4), {0}};
const System atari2600_system = {&a26_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
    sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
