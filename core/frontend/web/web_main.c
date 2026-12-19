/* retrocast in a browser: the systems (core/frontend/system.h) behind a few functions for play.js, which has the
 * window, sound, input and pacing. No SDL and no threads. One game at a time; its files are in the page's memory,
 * and play.js keeps the saves in the browser's storage. Settings are the defaults. */
#include <emscripten.h>
#include <stdlib.h>

#include "state_file.h"
#include "system.h"

enum { MAX_SAMPLES = 8192, TEXT = 1024 };  /* sample frames a frame, as in headless_main.c */
#define FLUSH_STATE "/tmp/flush.state"

static const System *sys;  /* the open game's, or NULL */
static Settings cfg;
static SysInfo info;
static char game[1024];    /* its path, which the system may keep */
static char text[TEXT];    /* the last message */
static uint32_t *fb;       /* the system's frame buffer, */
static uint8_t *rgba;      /* its visible part as a canvas takes it, */
static float samples[MAX_SAMPLES * 2], planes[2][MAX_SAMPLES];  /* and the sound: interleaved, then by channel */

/* Opens game; 1 on success, else 0 with why in text. */
static int open_game(void) {
    settings_load(&cfg, NULL, NULL, sys->settings, sys->setting);
    info = (SysInfo){0};
    text[0] = 0;
    if (sys->open(game, &cfg, &info, text, sizeof text)) return sys = NULL, 0;
    return 1;
}

/* system: an id, or "" to tell by the file's bytes. "" on success, else why not. */
EMSCRIPTEN_KEEPALIVE const char *web_open(const char *path, const char *system) {
    if (sys) sys->close(), sys = NULL;
    snprintf(game, sizeof game, "%s", path);
    sys = system_hardware_mode(system_pick(game, system[0] ? system : NULL, text, sizeof text), game);
    if (!sys || !open_game()) return text[0] ? text : "cannot open this file";
    free(fb), free(rgba);
    fb = calloc((size_t)info.width * info.height, sizeof *fb);
    rgba = malloc((size_t)info.cols * info.lines * 4);
    if (!fb || !rgba) return web_open("", ""), "out of memory";
    return "";
}

/* The systems linked, a line each: id, name, extensions (tabs between). */
EMSCRIPTEN_KEEPALIVE const char *web_systems(void) {
    static char list[2048];
    size_t n = 0;
    for (int i = 0; system_list[i] && n < sizeof list; i++) {
        const SystemDetector *d = system_list[i]->detector;
        n += (size_t)snprintf(list + n, sizeof list - n, "%s\t%s\t%s\n", d->id, d->name, d->exts);
    }
    return list;
}

/* 1 when the file's bytes fit no system, or several: the page asks which. */
EMSCRIPTEN_KEEPALIVE int web_unclear(const char *path) { return !system_pick(path, NULL, text, sizeof text); }

EMSCRIPTEN_KEEPALIVE const char *web_name(void) { return info.name; }
EMSCRIPTEN_KEEPALIVE const char *web_tag(void) { return info.tag; }
EMSCRIPTEN_KEEPALIVE const char *web_state_path(void) { return info.state_path; }
EMSCRIPTEN_KEEPALIVE int web_cols(void) { return info.cols; }
EMSCRIPTEN_KEEPALIVE int web_lines(void) { return info.lines; }
/* the picture's width in units of a line, as the window shows it (sdl3_main.c) */
EMSCRIPTEN_KEEPALIVE double web_width(void) { return !cfg.aspect_tv ? info.cols / (info.dot > 1 ? info.dot : 1) : info.cols * info.aspect; }
EMSCRIPTEN_KEEPALIVE double web_fps(void) { return info.fps; }
EMSCRIPTEN_KEEPALIVE int web_rate(void) { return info.sample_rate; }
EMSCRIPTEN_KEEPALIVE int web_channels(void) { return info.channels; }
EMSCRIPTEN_KEEPALIVE const uint8_t *web_picture(void) { return rgba; }
EMSCRIPTEN_KEEPALIVE const float *web_samples(int channel) { return planes[channel & 1]; }

/* One frame: each player's buttons (PAD_* bits), and sticks (x, y in -127..127, a byte each, player 1's the lowest
 * two, players 3 and 4 in sticks34). The sample frames made. */
EMSCRIPTEN_KEEPALIVE int web_frame(int p1, int p2, int p3, int p4, unsigned sticks12, unsigned sticks34) {
    InputFrame in = {.pad = {input_clean((uint16_t)p1), input_clean((uint16_t)p2), input_clean((uint16_t)p3), input_clean((uint16_t)p4)}};
    for (int p = 0; info.analog && p < 4; p++)
        for (int a = 0; a < 2; a++) in.stick[p][a] = (int8_t)((p < 2 ? sticks12 : sticks34) >> ((p % 2) * 16 + a * 8));
    const int n = sys->frame(&in, fb, samples, MAX_SAMPLES);
    for (int i = 0; i < n; i++)
        for (int c = 0; c < info.channels; c++) planes[c][i] = samples[i * info.channels + c];
    return n;
}

/* The last frame's visible part into web_picture. */
EMSCRIPTEN_KEEPALIVE void web_draw(void) {
    uint8_t *out = rgba;
    for (int y = 0; y < info.lines; y++) {
        const uint32_t *row = fb + (size_t)((info.height - info.lines) / 2 + y) * info.width + (info.width - info.cols) / 2;
        for (int x = 0; x < info.cols; x++, out += 4)
            out[0] = (uint8_t)(row[x] >> 16), out[1] = (uint8_t)(row[x] >> 8), out[2] = (uint8_t)row[x], out[3] = 255;
    }
}

/* Why the game stopped, or "". */
EMSCRIPTEN_KEEPALIVE const char *web_halted(void) {
    const char *why = sys->halted ? sys->halted(text, sizeof text) : NULL;
    return why ? why : "";
}

EMSCRIPTEN_KEEPALIVE void web_reset(void) { sys->reset(); }
/* a key the system handles itself (an SDL keycode): what it did, or "" */
EMSCRIPTEN_KEEPALIVE const char *web_key(int key) {
    const char *msg = sys->key ? sys->key(key, text, sizeof text) : NULL;
    return msg ? msg : "";
}

static int save_to(const char *path) {
    state_file_picture(fb, info.width, info.height, info.cols, info.lines, info.dot);
    return sys->state_save(path) == 0;
}
EMSCRIPTEN_KEEPALIVE const char *web_state_save(void) { return save_to(info.state_path) ? "state saved" : "could not save state"; }
EMSCRIPTEN_KEEPALIVE const char *web_state_load(void) {
    char err[128];
    if (sys->state_load(info.state_path, err, sizeof err) == 0) return "state loaded";
    snprintf(text, sizeof text, "no state loaded (%s)", err);
    return text;
}

/* The game's saves into its files while it goes on: systems write them only in close, and a closed tab gives no
 * chance for that. 1: written; 0: not (no state to be had just now), the game as it was; -1: written, but the game is lost. */
EMSCRIPTEN_KEEPALIVE int web_flush(void) {
    if (!sys || !save_to(FLUSH_STATE)) return 0;
    const System *was = sys;
    was->close();
    if (!open_game()) return -1;
    char err[128];
    const int back = was->state_load(FLUSH_STATE, err, sizeof err) == 0;
    remove(FLUSH_STATE);
    return back ? 1 : -1;
}

/* Ends the game, its saves written. */
EMSCRIPTEN_KEEPALIVE void web_close(void) {
    if (sys) sys->close(), sys = NULL;
}
