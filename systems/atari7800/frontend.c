/* The Atari 7800 behind core/frontend/system.h: an A78 cartridge (or one
 * without a header), started without the BIOS, and two Proline joysticks. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"

#include "a78_palette.h"
#include "image.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "atari7800"
#endif

static const SettingOption SETTINGS[] = {
    {"region", "Region", "auto=From the ROM|ntsc=NTSC|pal=PAL", "auto",
     "The TV standard the game runs on: auto = from the game itself (its header,\n"
     "else \"(Europe)\" in the file name); ntsc or pal.", 0},
    {"left_difficulty", "Left difficulty", "a=A|b=B", "b", "The console's left difficulty switch.", 1},
    {"right_difficulty", "Right difficulty", "a=A|b=B", "b", "The console's right difficulty switch.", 1},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

static A78Machine m;
static char misses_path[1024];
static Cpu6502Trace *misses;  /* a recompiled game: the code interpreted, for the next build */

#ifdef ATARI_RECOMPILED
/* The recompiled program, if the file loaded is the one it was made from. */
static const Cpu6502Program *program_of(const uint8_t *image, size_t size) {
    return size == cpu6502_program.size && cpu6502_rom_hash(image, size) == cpu6502_program.hash ? &cpu6502_program : NULL;
}
#endif

/* Links the recompiled code, after every init: that clears the machine. */
static void link_program(const uint8_t *image, size_t size) {
#ifdef ATARI_RECOMPILED
    m.recomp.program = program_of(image, size);
#else
    (void)image, (void)size;
#endif
    m.recomp.trace = misses;
}

static A78Image game;
static uint8_t *rom;
static size_t rom_size;
static int region = -1, pal;
static uint8_t difficulty;

static int sys_setting(const char *key, const char *value) {
    if (!strcmp(key, "region")) {
        if (!strcmp(value, "auto")) region = -1;
        else if (!strcmp(value, "ntsc")) region = 0;
        else if (!strcmp(value, "pal")) region = 1;
        else return 0;
        return 1;
    }
    uint8_t bit = !strcmp(key, "left_difficulty") ? A78_LEFT_A : !strcmp(key, "right_difficulty") ? A78_RIGHT_A : 0;
    if (!bit || (strcmp(value, "a") && strcmp(value, "b"))) return 0;
    difficulty = (uint8_t)((difficulty & ~bit) | (value[0] == 'a' ? bit : 0));
    return 1;
}

static int start(void) {
    int bad = a78_init_with_pokey(&m, game.rom, game.size, game.type, NULL, 0, pal, game.pokey, game.ram_mask);
    link_program(rom, rom_size);
    return bad;
}

/* The file at *path, or the game built in when there is none (then *path is
 * its name and beside where its saves go). NULL if it cannot be read. */
static uint8_t *load_rom(const char **path, size_t *size, char *beside, size_t length, const Settings *settings) {
    *beside = 0;
#ifdef ATARI_RECOMPILED
    if (settings->record_misses) misses = calloc(1, sizeof *misses);
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (!*path && cpu6502_program.image) {
        *path = cpu6502_program.name;
        snprintf(beside, length, "%s%s", file_program_dir(), *path);
        *size = cpu6502_program.size;
        uint8_t *copy = malloc(*size);
        return copy ? memcpy(copy, cpu6502_program.image, *size) : NULL;
    }
#else
    (void)length, (void)settings;
#endif
    return *path ? file_read(*path, size) : NULL;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    char beside[1024];
    rom = load_rom(&path, &rom_size, beside, sizeof beside, settings);
    const char *base = *beside ? beside : path;
    if (!path) return snprintf(err, errlen, "usage: %s game.a78 [--frames N] [--record FILE] [--replay FILE]", APP_NAME), 2;
    if (!rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
    int bad = a78_image_parse(&game, rom, rom_size);
    pal = region < 0 ? game.pal || strstr(path, "(Europe)") != NULL : region;
    if (bad || start()) {
        free(rom), rom = NULL;
        return snprintf(err, errlen, "%s: not an Atari 7800 cartridge this version plays", path), 1;
    }
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", pal ? "PAL" : "NTSC");
    snprintf(info->state_path, sizeof info->state_path, "%s.state.png", base);
    info->width = info->cols = A78_WIDTH;
    /* the lines MAME shows, centred in a few more */
    info->height = pal ? 276 : 240;
    info->block[0] = 2;  /* the 160-wide modes, drawn 2 wide in the 320 buffer */
    info->lines = pal ? 260 : 224;
    info->fps = pal ? 7093788.0 / (454 * 313) : 7159090.0 / (454 * 263);
    info->aspect = pal ? 26.0 / 25 : 6.0 / 7;
    info->sample_rate = 44100;
    info->channels = 1;
    return 0;
}

static void sys_reset(void) { (void)start(); }

static uint8_t pad_bits(uint16_t in) {
    return (uint8_t)((in & PAD_RIGHT ? A78_RIGHT : 0) | (in & PAD_LEFT ? A78_LEFT : 0) |
                     (in & PAD_DOWN ? A78_DOWN : 0) | (in & PAD_UP ? A78_UP : 0) |
                     (in & PAD_B ? A78_BUTTON1 : 0) | (in & PAD_A ? A78_BUTTON2 : 0));
}


/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static long play_at = -1;  /* the frame sys_play was given, for sys_frame; -1: none */

static void sys_play(InputFrame *in, long frame, unsigned seed) {
    (void)in, (void)seed;
    play_at = frame;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    unsigned pads = in->pad[0] | in->pad[1];
    if (play_at >= 0) {  /* Reset now and then, the joystick around, both buttons */
        static const uint8_t way[] = {A78_RIGHT, A78_DOWN, A78_LEFT, A78_UP, 0};
        unsigned long frame = (unsigned long)play_at, at = frame % 600;
        uint8_t pad = way[frame / 40 % 5];
        if (frame % 16 < 6) pad |= A78_BUTTON1;
        if (frame % 48 > 38) pad |= A78_BUTTON2;
        a78_input(&m, pad, pad, (uint8_t)(difficulty | (at >= 200 && at < 206 ? A78_RESET : at >= 100 && at < 106 ? A78_SELECT : 0)));
        play_at = -1;
    } else
        a78_input(&m, pad_bits(in->pad[0]), pad_bits(in->pad[1]),
                  (uint8_t)(difficulty | (pads & PAD_START ? A78_RESET : 0) | (pads & PAD_SELECT ? A78_SELECT : 0) |
                            (pads & (PAD_X | PAD_Y) ? A78_PAUSE : 0)));
    a78_frame(&m);
    const uint8_t *src = m.maria.pixels + (pal ? 11 : 3) * A78_WIDTH;
    for (int i = 0; i < A78_WIDTH * (pal ? 276 : 240); i++) {
        /* the last of NTSC's 240 lines is past its 242 */
        rgb[i] = !pal && i >= (A78_NTSC_LINES - 3) * A78_WIDTH ? 0 : a78_palette_color(src[i], pal);
    }
    return a26_tia_samples(&m.tia, samples, max);
}

static const char *sys_halted(char *buf, size_t len) {
    if (!m.cpu.jammed) return NULL;
    snprintf(buf, len, "CPU halted at $%04X", m.cpu.pc);
    return buf;
}

static int sys_state_save(const char *path) { return a78_state_save(&m, path); }
static int sys_state_load(const char *path, char *err, size_t len) { return a78_state_load(&m, path, err, len); }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }
static void sys_close(void) {
    if (misses && m.recomp.program && cpu6502_trace_merge(misses_path, misses, m.recomp.program->hash))
        fprintf(stderr, "%s: cannot write\n", misses_path);
    free(misses), misses = NULL;
    free(rom), rom = NULL;
}

extern const SystemDetector a78_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "Button 1"}, {PAD_A, "Button 2"}, {PAD_SELECT, "Select"}, {PAD_START, "Reset"}, {PAD_X, "Pause"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 60, 6}, PAD_STICK(30, 30, 40, 16), PAD_ROUND(PAD_B, 70, 18, 13), PAD_ROUND(PAD_A, 86, 18, 13),
    PAD_PILL(PAD_SELECT, 62, 44, 9, 4), PAD_PILL(PAD_START, 77, 44, 9, 4), PAD_PILL(PAD_X, 92, 44, 9, 4), {0}};
const System atari7800_system = {&a78_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
                                 sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
