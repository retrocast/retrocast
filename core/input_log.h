/* Input recordings, for replays and regression tests.
 * File, version 2: "RCIN", version byte 2, the system (4 bytes, zero
 * padded: "nes", "gb"), then 5 bytes per frame: pad 1 buttons, pad 2
 * buttons (16 bits each, little endian), flags (bit 0: reset before this
 * frame). Version 3 ("RCIN", 3; four-player games): the same with four
 * pads, 9 bytes per frame. Version 4 ("RCIN", 4; games that read a pad's
 * stick): four pads of 2 button bytes then the stick's x and y (signed),
 * then flags, 17 bytes per frame. Version 1 ("NESI", 1; NES only) had 1
 * byte per pad; all four load.
 * Any version: a frame whose flags have INPUT_SETTINGS is followed by a
 * count byte, then that many settings, each a length byte and "key=value"
 * (no NUL): live setting changes made before that frame.
 * The remaining flag bits may carry system-specific changes (e.g. Atari 2600
 * console switch positions). Emulation is deterministic from power-on. */
#ifndef CORE_INPUT_LOG_H
#define CORE_INPUT_LOG_H

#include <stdint.h>
#include <stdio.h>

/* Buttons as the frontend reports them, the same for every system; each
 * system reads the ones its pad has. The low byte is the NES controller's
 * shift-register order (and was all of a version 1 recording); X, Y, L and
 * R are the SNES-style rest (gamepad north, west, shoulders); the C
 * directions are the Nintendo 64's (a gamepad's right stick). */
enum {
    PAD_A = 0x01, PAD_B = 0x02, PAD_SELECT = 0x04, PAD_START = 0x08,
    PAD_UP = 0x10, PAD_DOWN = 0x20, PAD_LEFT = 0x40, PAD_RIGHT = 0x80,
    PAD_X = 0x100, PAD_Y = 0x200, PAD_L = 0x400, PAD_R = 0x800,
    PAD_C_UP = 0x1000, PAD_C_DOWN = 0x2000, PAD_C_LEFT = 0x4000, PAD_C_RIGHT = 0x8000,
    PAD_COUNT = 16
};
enum { INPUT_RESET = 0x01, INPUT_SETTINGS = 0x80 };

/* players 1-4: buttons, flags, and the left stick (-127..127 each way,
 * right and down positive; 0: centred, or the game doesn't read it) */
typedef struct { uint16_t pad[4]; uint8_t flags; int8_t stick[4][2]; } InputFrame;

enum { INPUT_SETTING_MAX = 64 };  /* "key=value" and its NUL */
typedef struct { long frame; char text[INPUT_SETTING_MAX]; } InputSetting;  /* before frame */

typedef struct {
    InputFrame *frames;
    long count;
    InputSetting *settings;  /* in frame order */
    long n_settings;
    char system[5];  /* who recorded it ("nes" for version 1) */
} InputLog;

/* pads: 2 (version 2) or 4 (version 3); analog: the sticks too (version 4).
 * input_log_write takes the same. */
FILE *input_log_create(const char *path, const char *system, int pads, int analog);  /* writes the header; NULL on error */
void input_log_write(FILE *f, InputFrame fr, int pads, int analog);
/* The same with the settings changed before this frame ("key=value" each, at most 255). */
void input_log_write_settings(FILE *f, InputFrame fr, int pads, int analog, const char *const *settings, int n);
/* Apply the log's settings for frame: setting(key, value) for each, in order. */
void input_log_settings(const InputLog *log, long frame, int (*setting)(const char *key, const char *value));
int input_log_load(const char *path, InputLog *log);  /* 0 ok, -1 error */
void input_log_free(InputLog *log);

/* Real pads cannot press left+right or up+down; keyboards and sticks can,
 * and some games misbehave. Drop both directions of such a pair. */
uint16_t input_clean(uint16_t buttons);

#endif
