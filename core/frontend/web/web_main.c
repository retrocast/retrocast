/* retrocast in a browser: the systems (core/frontend/system.h) behind a few functions for play.js, which has the
 * window, sound, input and pacing. No SDL and no threads. One game at a time; its files are in the page's memory,
 * and play.js keeps the saves and the settings file in the browser's storage. */
#include <emscripten.h>
#include <stdlib.h>

#include "file.h"
#include "pixel_grid.h"
#include "state_file.h"
#include "system.h"
#include "zip.h"

enum { MAX_SAMPLES = 8192, TEXT = 1024 };  /* sample frames a frame, as in headless_main.c */
#define FLUSH_STATE "/tmp/flush.state"
#define INI "/games/retrocast.ini"    /* the settings (settings.h), as the window's retrocast.ini; */
#define OPEN_INI "/tmp/open.ini"      /* and as the open game has them: without changes it takes only when opened again */

static const System *sys;  /* the open game's, or NULL */
static Settings cfg;
static SysInfo info;
static char game[1024];    /* its path, which the system may keep */
static char text[TEXT];    /* the last message */
static uint32_t *fb;       /* the system's frame buffer, */
static uint8_t *rgba;      /* its visible part as a canvas takes it, */
static int pic_w, pic_h;   /* that picture's size, */
static PixelGrid grid;     /* the game's pixels in it, for the shaders, */
static float samples[MAX_SAMPLES * 2], planes[2][MAX_SAMPLES];  /* and the sound: interleaved, then by channel */

/* Opens game; 1 on success, else 0 with why in text. */
static int open_game(void) {
    settings_load(&cfg, OPEN_INI, sys->app, sys->settings, sys->setting);
    info = (SysInfo){0};
    text[0] = 0;
    if (sys->open(game, &cfg, &info, text, sizeof text)) return sys = NULL, 0;
    return 1;
}

static void copy_ini(void) {
    size_t size;
    uint8_t *data = file_read(INI, &size);
    if (data) file_save(OPEN_INI, data, size);
    free(data);
}

/* system: an id, or "" to tell by the file's bytes. "" on success, else why not. */
EMSCRIPTEN_KEEPALIVE const char *web_open(const char *path, const char *system) {
    if (sys) sys->close(), sys = NULL;
    snprintf(game, sizeof game, "%s", path);
    sys = system_hardware_mode(system_pick(game, system[0] ? system : NULL, text, sizeof text), game);
    if (sys) settings_load(&cfg, INI, sys->app, sys->settings, sys->setting);  /* makes the file, or the system's section */
    copy_ini();
    grid = (PixelGrid){{1, 1, 0, 0}, {1, 1}, {0, 0}};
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
EMSCRIPTEN_KEEPALIVE const char *web_id(void) { return sys->detector->id; }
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

/* The last frame's visible part into web_picture, web_pic_w x web_pic_h; for a shader (shader 1) one texel a game
 * pixel, as shaders_draw (shaders.c) shrinks it. */
EMSCRIPTEN_KEEPALIVE void web_draw(int shader) {
    const int x0 = (info.width - info.cols) / 2, y0 = (info.height - info.lines) / 2;
    const int shrink = shader && (info.block[0] > 1 || info.block[1] > 1);
    if (shrink) pixel_grid_follow(&grid, fb, info.width, x0, y0, info.cols, info.lines, info.block);
    const int *g = shrink ? grid.grid : (const int[4]){1, 1, 0, 0};
    pic_w = (info.cols - g[2]) / g[0], pic_h = (info.lines - g[3]) / g[1];
    uint8_t *out = rgba;
    for (int y = 0; y < pic_h; y++) {
        const uint32_t *row = fb + (size_t)(y0 + g[3] + y * g[1]) * info.width + x0 + g[2];
        for (int x = 0; x < pic_w; x++, out += 4) {
            const uint32_t c = row[x * g[0]];
            out[0] = (uint8_t)(c >> 16), out[1] = (uint8_t)(c >> 8), out[2] = (uint8_t)c, out[3] = 255;
        }
    }
}
EMSCRIPTEN_KEEPALIVE int web_pic_w(void) { return pic_w; }
EMSCRIPTEN_KEEPALIVE int web_pic_h(void) { return pic_h; }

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

/* ---- settings ---- */
static char list[32768];  /* rows for play.js: fields ended by \x1f, rows by \x1e */
static size_t used;
static void field(const char *s) { used += (size_t)snprintf(list + used, used < sizeof list ? sizeof list - used : 0, "%s\x1f", s); if (used >= sizeof list) used = sizeof list - 1; }
static void row_end(void) { if (used + 1 < sizeof list) list[used++] = '\x1e', list[used] = 0; }

static void rows(const SettingOption *o, const char *section, const char *const *only) {
    for (; o && o->key; o++) {
        int wanted = !only;
        for (int i = 0; only && only[i]; i++) wanted |= !strcmp(only[i], o->key);
        if (!wanted || !o->label) continue;
        char value[512] = "", now[1024], why[96] = "";
        const char *choices = NULL;
        if (!setting_is_caption(o)) {
            settings_value(INI, section, only ? NULL : sys->settings, o->key, value, sizeof value);
            if (!only && sys->choices_now) choices = sys->choices_now(o->key, now, sizeof now, why, sizeof why);
            if (!choices) choices = o->choices;
            if (!choices) continue;
        }
        field(section), field(o->key), field(o->label), field(choices ? choices : ""), field(value), field(o->live ? "1" : "");
        field(why), field(o->help ? o->help : ""), row_end();
    }
}
/* The settings the page offers: section, key, label, choices ("value=Name|..."), value, live, why it has one choice,
 * help; a caption has no key. The picture's, then the open system's. */
EMSCRIPTEN_KEEPALIVE const char *web_settings(void) {
    static const char *const PAGE[] = {"shader", "scale", "aspect", NULL};
    used = 0, list[0] = 0;
    rows(settings_options, SETTINGS_GLOBAL, PAGE);
    if (sys) rows(sys->settings, sys->app, NULL);
    return list;
}
/* A setting's value, from the file or its default ([retrocast]'s). */
EMSCRIPTEN_KEEPALIVE const char *web_value(const char *key) {
    return settings_value(INI, SETTINGS_GLOBAL, NULL, key, text, sizeof text) ? text : "";
}
/* Changes one: 1 when it has taken effect, 0 when the game has to be opened again. */
EMSCRIPTEN_KEEPALIVE int web_set(const char *section, const char *key, const char *value) {
    const int page = !strcmp(section, SETTINGS_GLOBAL);
    settings_set(INI, section, page ? NULL : sys->settings, key, value);
    if (page) return cfg.aspect_tv = strcmp(web_value("aspect"), "square") != 0, 1;
    for (const SettingOption *o = sys->settings; o && o->key; o++)
        if (!strcmp(o->key, key) && o->live) {
            settings_set(OPEN_INI, section, sys->settings, key, value);
            return sys->setting(key, value), 1;
        }
    return 0;
}

/* The pad's buttons: PAD_* bit, name, and where the drawn pad (System.pad) has it: x, y, width, height, or none. */
EMSCRIPTEN_KEEPALIVE const char *web_buttons(void) {
    static const PadButton ALL[] = {PAD_DIRECTIONS, {PAD_A, "A"}, {PAD_B, "B"}, {PAD_X, "X"}, {PAD_Y, "Y"},
        {PAD_L, "L"}, {PAD_R, "R"}, {PAD_SELECT, "Select"}, {PAD_START, "Start"}, {0, NULL}};
    used = 0, list[0] = 0;
    for (const PadButton *b = sys->buttons ? sys->buttons : ALL; b->label; b++) {
        char part[64];
        snprintf(part, sizeof part, "%d", b->bit);
        field(part), field(b->label);
        for (const PadShape *p = sys->pad; p && p->w > 0; p++)
            if (p->bits == b->bit) {
                snprintf(part, sizeof part, "%g %g %g %g", p->x, p->y, p->w, p->h);
                field(part);
                break;
            }
        row_end();
    }
    return list;
}

/* ---- zipped console games ---- */
static int console_ext(const ZipEntry *e) {
    char ext[12] = " ";
    size_t dot = e->name_len;
    while (dot && e->name[dot - 1] != '.' && e->name[dot - 1] != '/') dot--;
    if (!dot || e->name[dot - 1] != '.' || e->name_len - dot > 8) return 0;
    size_t n = 1;
    for (size_t i = dot - 1; i < e->name_len; i++) ext[n++] = (char)(e->name[i] >= 'A' && e->name[i] <= 'Z' ? e->name[i] + 32 : e->name[i]);
    ext[n] = ' ', ext[n + 1] = 0;
    if (!strcmp(ext, " .bin ") || !strcmp(ext, " .rom ") || !strcmp(ext, " .zip ")) return 0;  /* arcade chips' names too */
    for (int i = 0; system_list[i]; i++) {
        char exts[96];
        snprintf(exts, sizeof exts, " %s ", system_list[i]->detector->exts);
        if (strstr(exts, ext)) return 1;
    }
    return 0;
}
/* Unpacks a zip's console games beside it (any: its one file, whatever its name): their names, a line each, or "". */
EMSCRIPTEN_KEEPALIVE const char *web_unzip(const char *path, int any) {
    enum { MOST = 64 << 20 };  /* bytes: far above any cartridge */
    used = 0, list[0] = 0;
    size_t size;
    uint8_t *data = file_read(path, &size);
    Zip z;
    if (!data || zip_open(&z, data, size)) return free(data), list;
    for (int i = 0; i < z.count; i++) {
        const ZipEntry *e = &z.entries[i];
        if (!(any ? z.count == 1 : console_ext(e)) || !e->size || e->size > MOST) continue;
        const char *name = e->name;
        for (int k = 0; k < e->name_len; k++)
            if (e->name[k] == '/' || e->name[k] == '\\') name = e->name + k + 1;
        const int len = (int)(e->name + e->name_len - name);
        char out[512];
        uint8_t *rom = malloc(e->size);
        if (rom && len > 0 && len < 256 && !zip_read(&z, e, rom) && snprintf(out, sizeof out, "/games/%.*s", len, name) > 0 && file_save(out, rom, e->size))
            used += (size_t)snprintf(list + used, sizeof list - used, "%.*s\n", len, name);
        free(rom);
        if (used > sizeof list - 300) break;
    }
    zip_close(&z), free(data);
    return list;
}
