/* What a console gives the SDL3 frontend (sdl3_main.c): one `System` table
 * per console, exported by its systems/<id>/frontend.c. A program lists the
 * systems it links (system_list, written by CMake: retrocast every system
 * in SYSTEMS, a recompiled game its own one); the frontend owns the window,
 * sound, input, pacing, settings file and state keys, the system everything
 * else. The frontend calls frame, reset, key and the state functions from
 * its emulator thread or under its lock, never at the same time. */
#ifndef CORE_SYSTEM_H
#define CORE_SYSTEM_H

/* The SDL keycodes the systems' key functions look at ('0'..'9' are themselves). */
#define KEY_F6 0x4000003F

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "detect.h"
#include "input_log.h"
#include "settings.h"

typedef struct {
    int width, height;        /* frame buffer, XRGB8888 */
    int cols, lines;          /* the visible part, centred in it */
    double fps;               /* frames per second the game runs at */
    double aspect;            /* shown pixel width / height (1 = square) */
    int dot;                  /* columns that make up one pixel of the game, for square pixels (0 is taken as 1) */
    int block[2];             /* the most texels across and down one game pixel can be drawn as, in a mode
                               * that doubles them (SNES 2 x 2): the shaders look for it each frame (0 is taken as 1) */
    int sample_rate;          /* float samples a second, per channel */
    int channels;             /* 1 = mono, 2 = stereo (samples interleaved, left first) */
    int players;              /* pads the game reads: 2 (0 is taken as 2) or 4 */
    int analog;               /* 1: it reads the pads' sticks too (InputFrame.stick) */
    char name[256];           /* the game, for the window title */
    char tag[16];             /* after it: "Game (NTSC)" */
    char state_path[1024];    /* F2 / F4 */
} SysInfo;

typedef struct { uint16_t bit; const char *label; } PadButton;  /* System.buttons */
#define PAD_DIRECTIONS {PAD_UP, "Up"}, {PAD_DOWN, "Down"}, {PAD_LEFT, "Left"}, {PAD_RIGHT, "Right"}

/* System.pad: the pad drawn from rounded rectangles (no pictures), in units
 * of a pad 100 wide. The first is the body (its h: the pad's height); the
 * other ones with no bits are recesses (a stick's base, a screen); the rest
 * show the buttons in bits (a D-pad arm: one; a stick: the four; the
 * player's pad: 1 << SDL_GamepadButton). Ends with w 0. */
typedef struct { uint32_t bits; float x, y, w, h, r; } PadShape;
#define PAD_PART 0x80000000u  /* in bits: drawn as a button, never one (a D-pad's middle) */
#define PAD_ROUND(bit, cx, cy, d) {bit, (cx) - (d) / 2.0f, (cy) - (d) / 2.0f, d, d, (d) / 2.0f}
#define PAD_PILL(bit, cx, cy, w, h) {bit, (cx) - (w) / 2.0f, (cy) - (h) / 2.0f, w, h, (h) / 2.0f}
/* four arms, each its own button, meeting at a middle square drawn over their inner ends */
#define PAD_CROSS_OF(up, down, left, right, cx, cy, t) \
    {up, (cx) - (t) / 2.0f, (cy) - 1.5f * (t), t, 1.25f * (t), (t) * 0.2f}, \
    {down, (cx) - (t) / 2.0f, (cy) + 0.25f * (t), t, 1.25f * (t), (t) * 0.2f}, \
    {left, (cx) - 1.5f * (t), (cy) - (t) / 2.0f, 1.25f * (t), t, (t) * 0.2f}, \
    {right, (cx) + 0.25f * (t), (cy) - (t) / 2.0f, 1.25f * (t), t, (t) * 0.2f}, \
    {PAD_PART, (cx) - (t) / 2.0f, (cy) - (t) / 2.0f, t, t, 0}
#define PAD_CROSS(cx, cy, t) PAD_CROSS_OF(PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, cx, cy, t)
#define PAD_STICK(cx, cy, base, ball) PAD_ROUND(0, cx, cy, base), PAD_ROUND(PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT, cx, cy, ball)

typedef struct {
    /* the id (as recordings name the system: core/input_log.h), the file
     * extensions and the detector over the file's bytes (core/detect.h) */
    const SystemDetector *detector;
    const char *app;          /* the settings file is <app>.ini next to the program */
    /* The system's own settings (settings.h): written in the default
     * settings file and shown in the menu's system tab. setting() is offered
     * every key the frontend does not know (1 = taken), and every change the
     * menu makes while the game runs: a live one takes effect at once, the
     * others when the game is opened again (open reads them). */
    const SettingOption *settings;
    int (*setting)(const char *key, const char *value);
    /* Load the game: `path` from the command line, or NULL for the one the
     * program embeds. Called after the settings are loaded. 0 on success,
     * else a message in err (2: a usage message). */
    int (*open)(const char *path, const Settings *cfg, SysInfo *info, char *err, size_t errlen);
    void (*reset)(void);
    /* One frame with this input (InputFrame: the PAD_* buttons; the system
     * reads the ones its pad has): the picture into rgb (width * height),
     * the sound into samples, at most max sample frames (a frame: one float
     * per channel). Returns the number of sample frames. */
    int (*frame)(const InputFrame *in, uint32_t *rgb, float *samples, int max);
    /* Why the game stopped (a crashed CPU), as lines for the picture, or NULL. */
    const char *(*halted)(char *buf, size_t len);
    int (*state_save)(const char *path);
    int (*state_load)(const char *path, char *err, size_t errlen);
    /* A key the system handles itself (an SDL keycode): a message for the
     * title bar, or NULL. */
    const char *(*key)(int key, char *buf, size_t len);
    /* Quitting: write saves and whatever else the game keeps. */
    void (*close)(void);
    /* Optional (NULL: the tables' values): the values a setting can take for
     * this game and the files beside it, as SettingOption.choices, into buf;
     * NULL for the table's. One value or none: the menu shows the setting
     * dimmed, with why. */
    const char *(*choices_now)(const char *key, char *buf, size_t size, char *why, size_t why_size);
    /* Optional (NULL: all twelve, by the PAD_* names): its pad's buttons as
     * the menu's Controls tab lists them, each a PAD_* bit and the pad's
     * name for it; ends with a NULL label. */
    const PadButton *buttons;
    /* Optional (NULL: none drawn): its pad, for the Controls tab (PadShape). */
    const PadShape *pad;
    /* Optional (NULL: none): scripted input for frame `frame` of a run
     * (retrocast --headless --play [SEED]), as the system's own headless
     * program's --play gives it, into *in; called before frame. */
    void (*play)(InputFrame *in, long frame, unsigned seed);
} System;

/* The systems this program links, NULL-terminated (generated by CMake). */
extern const System *const system_list[];
enum { SYSTEMS_MAX = 32 };  /* tests/state_hashes.py opens a game of each */
/* The Mega Drive plays a Master System cartridge in its Mark III mode (Phantasy
 * Star Fukkokuban: a Master System game on a Mega Drive cartridge). `sys`, or
 * the Master System when sys is the Mega Drive and path holds no Mega Drive
 * header but a Master System one; for --system md, which skips detection. */
static inline const System *system_hardware_mode(const System *sys, const char *path) {
    const System *sms = NULL;
    for (int i = 0; system_list[i]; i++)
        if (!strcmp(system_list[i]->detector->id, "sms")) sms = system_list[i];
    if (!sys || !sms || !path || strcmp(sys->detector->id, "md")) return sys;
    static uint8_t head[0x8000];  /* the Master System header is at $7FF0 at the latest */
    FILE *f = fopen(path, "rb");
    if (!f) return sys;
    size_t n = fread(head, 1, sizeof head, f);
    fclose(f);
    return sys->detector->score(head, n) == 0 && sms->detector->score(head, n) >= DETECT_SURE ? sms : sys;
}

/* retrocast --headless (headless_main.c): runs a game without a window; returns the exit status */
int headless_main(int argc, char **argv);
/* The system for the file at path (its bytes: core/detect.h), or the one named (its id or app); NULL with why in err */
const System *system_pick(const char *path, const char *wanted, char *err, size_t errlen);

#endif
