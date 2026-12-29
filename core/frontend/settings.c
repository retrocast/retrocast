#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char HEAD[] =
    "# retrocast settings: changed by the menu (Esc) while playing, or edit\n"
    "# this file and restart the game.\n";

const SettingOption settings_options[] = {
    {"scale", "Scale", "fit=Fit|integer=Integer|stretch=Stretch", "fit",
     "How the picture fills the window or screen: fit = as large as possible,\n"
     "aspect ratio kept; integer = whole multiples only, sharpest pixels, may\n"
     "leave a border; stretch = fill everything, aspect ratio not kept.", 1},
    {"shader", "Shader",
     "none=None|sharp=Sharp|crt=CRT|lcd=LCD|crt_lottes=CRT (Lottes)|crt_geom=CRT (Geom)|zfast_crt=CRT (zfast)|omniscale=OmniScale", "none",
     "How the picture's pixels are drawn: none = square blocks, as they are;\n"
     "sharp = even blocks at any size, edges smoothed by one screen pixel;\n"
     "crt = a TV's scanlines and colour mask; lcd = a handheld's pixel grid;\n"
     "crt_lottes = an arcade monitor with bloom and a little curve; crt_geom =\n"
     "a curved tube with rounded corners; zfast_crt = a light, fast CRT;\n"
     "omniscale = edges smoothed into diagonals and curves (best on 8-bit and handhelds).\n"
     "Needs a graphics card the GPU renderer can use (Direct3D 12, Vulkan, Metal).\n"
     "crt_lottes, crt_geom and omniscale are the heavy ones: on very weak\n"
     "graphics, keep them to 1080p.", 1},
#if defined(_WIN32)
    {"gpu_driver", "GPU driver", "auto=Auto|direct3d12=Direct3D 12|vulkan=Vulkan", "auto",
#elif defined(__APPLE__)
    {"gpu_driver", "GPU driver", "auto=Auto|metal=Metal", "auto",
#else
    {"gpu_driver", "GPU driver", "auto=Auto|vulkan=Vulkan", "auto",
#endif
     "The graphics API the shaders run on: auto = SDL's choice. One that\n"
     "can't start falls back to auto. Taken when the game is opened again.", 0},
    {"osd", "On-screen stats", "0=Off|1=On", "0",
     "Frames per second, speed and the slowest frame's time in the last second,\n"
     "with the GPU driver, over the picture's top left (F10 while playing).\n"
     "Messages (state saved, ...) show there either way.", 1},
    {"fullscreen", "Fullscreen", "0=Off|1=On", "0",
     "Start in fullscreen, at the desktop's resolution (F11 or Alt+Enter while playing).", 1},
    {"aspect", "Pixel shape", "tv=As on a TV|square=Square", "tv",
     "tv = pixels the shape the console's screen gave them (NES: 8:7, PAL\n"
     "1.39:1; Game Boy: square); square = square pixels.", 0},
    {"window_scale", "Window size", "1=1x|2=2x|3=3x|4=4x|5=5x|6=6x|7=7x|8=8x", "3",
     "The window's starting size, in multiples of the picture.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

/* After the system's: only for recompiled games, so not in the menu. */
static const SettingOption TAIL[] = {
    {"record_misses", NULL, "0|1", "1",
     "1 = remember game code that ran in the interpreter because the recompiler\n"
     "had not found it, in <program>.misses next to the program; the next build\n"
     "of this game recompiles it (recompiled games only).", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

/* A list's options as the file has them: the help as comments, the values, the default. */
static void write_options(FILE *f, const SettingOption *o) {
    for (; o && o->key; o++) {
        if (setting_is_caption(o)) continue;
        if (o->help) fprintf(f, "\n# %s: ", o->key);
        for (const char *h = o->help ? o->help : ""; *h; h++)
            fputs(*h == '\n' ? "\n# " : (char[2]){*h, 0}, f);
        if (o->choices) {  /* the values as the file spells them */
            fputs("\n# values:", f);
            for (const char *c = o->choices; *c;) {
                size_t len = strcspn(c, "|"), eq = strcspn(c, "=");
                fprintf(f, " %.*s", (int)(eq < len ? eq : len), c);
                c += len + (c[len] == '|');
            }
        }
        fprintf(f, "%s%s = %s\n", o->help ? "\n" : "", o->key, o->def);
    }
}

/* The defaults with their comments: a new file (mode "w", the head first), or a section added at the end ("a").
 * section NULL: a file without sections, everything in it; GLOBAL: the frontend's; a system's: its own only. */
static int write_defaults(const char *path, const char *section, const SettingOption *sys, const char *mode) {
    FILE *f = fopen(path, mode);
    if (!f) return -1;
    if (*mode == 'w') fputs(HEAD, f);
    if (section) fprintf(f, "\n[%s]\n", section);
    if (!section || !strcmp(section, SETTINGS_GLOBAL)) write_options(f, settings_options);
    if (!section || strcmp(section, SETTINGS_GLOBAL)) write_options(f, sys);
    if (!section) write_options(f, TAIL);
    return fclose(f) ? -1 : 0;
}

/* A "key = value" line, comments cut: 1 with both filled, else 0. */
static int parse_line(const char *text, char key[32], char val[512]) {
    char line[1024];
    snprintf(line, sizeof line, "%s", text);
    char *hash = strchr(line, '#');
    if (hash) *hash = 0;
    if (sscanf(line, " %31[a-z_0-9] = %511[^\r\n]", key, val) != 2) return 0;
    for (size_t len = strlen(val); len && (val[len - 1] == ' ' || val[len - 1] == '\t');) val[--len] = 0;
    return 1;
}

/* A "[name]" line: 1 with name filled. */
static int section_line(const char *text, char name[32]) { return sscanf(text, " [%31[^]\r\n]]", name) == 1; }

/* The lines of section are the ones after its "[section]" line, until the next; NULL: every line. */
static int in_section(const char *section, const char *current) { return !section || !strcmp(section, current); }

static int has_section(const char *path, const char *section) {
    FILE *f = fopen(path, "r");
    char line[1024], name[32];
    int found = 0;
    while (f && !found && fgets(line, sizeof line, f)) found = section_line(line, name) && !strcmp(name, section);
    if (f) fclose(f);
    return found;
}

/* No file: written with the defaults; a section the file lacks (and, for a system's, the frontend's): added with
 * them. */
static int ensure(const char *path, const char *section, const SettingOption *sys) {
    FILE *f = fopen(path, "r");
    if (!f && write_defaults(path, section && strcmp(section, SETTINGS_GLOBAL) ? SETTINGS_GLOBAL : section, sys, "w"))
        return -1;
    if (f) fclose(f);
    if (section && !has_section(path, SETTINGS_GLOBAL) && write_defaults(path, SETTINGS_GLOBAL, sys, "a")) return -1;
    return section && !has_section(path, section) ? write_defaults(path, section, sys, "a") : 0;
}

static const char *default_of(const SettingOption *o, const char *key) {
    for (; o && o->key; o++)
        if (!strcmp(o->key, key)) return o->def;
    return NULL;
}

int settings_is_global(const char *key) { return default_of(settings_options, key) != NULL; }

/* key in section only (NULL: anywhere in the file): 1 with its value in out. */
int settings_in(const char *path, const char *section, const char *key, char *out, size_t size) {
    FILE *f = fopen(path, "r");
    char line[1024], k[32], v[512], current[32] = "";
    int found = 0;
    while (f && !found && fgets(line, sizeof line, f))
        if (section_line(line, current)) continue;
        else if (in_section(section, current) && parse_line(line, k, v) && !strcmp(k, key)) found = 1, snprintf(out, size, "%s", v);
    if (f) fclose(f);
    return found;
}

int settings_value(const char *path, const char *section, const SettingOption *sys, const char *key, char *out, size_t size) {
    if (settings_in(path, section, key, out, size)) return 1;
    if (section && settings_is_global(key) && settings_in(path, SETTINGS_GLOBAL, key, out, size)) return 1;
    const char *def = default_of(settings_options, key);
    if (!def) def = default_of(sys, key);
    if (!def) def = default_of(TAIL, key);
    return def ? (snprintf(out, size, "%s", def), 1) : 0;
}

/* key = value in section, as it stands: the line replaced, or added at the section's end. value NULL: the line dropped. */
static int set_in(const char *path, const char *section, const char *key, const char *value) {
    FILE *in = fopen(path, "r");
    if (!in) return -1;
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE *out = fopen(tmp, "w");
    if (!out) return fclose(in), -1;
    char line[1024], k[32], v[512], current[32] = "", name[32];
    int done = 0;
    while (fgets(line, sizeof line, in)) {
        const char *eq = strchr(line, '=');
        if (section_line(line, name)) {  /* the section ends here: a key it lacks goes at its end */
            if (!done && value && section && !strcmp(current, section)) fprintf(out, "%s = %s\n", key, value), done = 1;
            snprintf(current, sizeof current, "%s", name);
            fputs(line, out);
            continue;
        }
        if (done || !in_section(section, current) || !parse_line(line, k, v) || strcmp(k, key) || !eq) {
            fputs(line, out);
            continue;
        }
        done = 1;
        if (!value) continue;
        const char *hash = strchr(eq, '#');  /* a comment after the value stays, as spaced */
        if (hash) {
            const char *gap = hash;
            while (gap > eq + 1 && (gap[-1] == ' ' || gap[-1] == '\t')) gap--;
            fprintf(out, "%.*s %s%s", (int)(eq - line + 1), line, value, gap);
        } else {
            fprintf(out, "%.*s %s\n", (int)(eq - line + 1), line, value);
        }
    }
    if (!done && value) fprintf(out, "%s = %s\n", key, value);
    fclose(in);
    if (fclose(out)) return remove(tmp), -1;
    remove(path);  /* rename does not replace a file on Windows */
    return rename(tmp, path) ? -1 : 0;
}

int settings_set(const char *path, const char *section, const SettingOption *sys, const char *key, const char *value) {
    return ensure(path, section, sys) ? -1 : set_in(path, section, key, value);
}

int settings_import(const char *path, const char *section, const SettingOption *sys, const char *old) {
    FILE *f = fopen(old, "r");
    if (!f) return -1;
    int failed = ensure(path, section, sys);
    char line[1024], k[32], v[512], global[512];
    while (!failed && fgets(line, sizeof line, f)) {
        if (!parse_line(line, k, v) || default_of(TAIL, k) || !strcmp(k, "tv_frame"))
            continue;  /* TAIL: recompiled games' only; tv_frame: retired */
        if (settings_is_global(k) && settings_in(path, SETTINGS_GLOBAL, k, global, sizeof global) && !strcmp(v, global))
            continue;  /* as the frontend's: nothing to override */
        failed = set_in(path, section, k, v);
    }
    fclose(f);
    return failed;
}

int settings_shader(const char *v) {
    static const char *const NAMES[] = {"none", "sharp", "crt", "lcd", "crt_lottes", "crt_geom", "zfast_crt", "omniscale"};  /* shaders.h's SHADER_LIST */
    for (int i = 0; i < (int)(sizeof NAMES / sizeof NAMES[0]); i++)
        if (!strcmp(v, NAMES[i])) return i;
    return -1;
}

int settings_bool(const char *v, int *out) {
    if (!strcmp(v, "1") || !strcmp(v, "on") || !strcmp(v, "yes") || !strcmp(v, "true")) return *out = 1, 1;
    if (!strcmp(v, "0") || !strcmp(v, "off") || !strcmp(v, "no") || !strcmp(v, "false")) return *out = 0, 1;
    return 0;
}

/* section's lines into s (frontend keys) and sys_setting (the rest; only_global: the rest skipped) */
static void load_lines(Settings *s, const char *path, const char *section, int only_global,
                       int (*sys_setting)(const char *key, const char *value)) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[1024], current[32] = "";
    for (int n = 1; fgets(line, sizeof line, f); n++) {
        char key[32], val[512];
        if (section_line(line, current) || !in_section(section, current)) continue;
        if (!parse_line(line, key, val)) {
            char *hash = strchr(line, '#');
            if (hash) *hash = 0;
            if (strspn(line, " \t\r\n") != strlen(line)) fprintf(stderr, "%s:%d: not 'key = value'\n", path, n);
            continue;
        }
        int ok = 0;
        if (!strcmp(key, "fullscreen")) ok = settings_bool(val, &s->fullscreen);
        else if (!strcmp(key, "osd")) ok = settings_bool(val, &s->osd);
        else if (!strcmp(key, "gpu_driver")) {
            static const char *const NAMES[] = {"auto", "direct3d12", "vulkan", "metal"};
            for (int i = 0; i < 4; i++)
                if (!strcmp(val, NAMES[i])) snprintf(s->gpu_driver, sizeof s->gpu_driver, "%s", val), ok = 1;
        }
        else if (!strcmp(key, "shader")) {
            int k = settings_shader(val);
            if (k >= 0) s->shader = k, ok = 1;
        }
        else if (!strcmp(key, "record_misses")) ok = settings_bool(val, &s->record_misses);
        else if (!strcmp(key, "aspect")) {
            if (!strcmp(val, "tv")) s->aspect_tv = 1, ok = 1;
            else if (!strcmp(val, "square")) s->aspect_tv = 0, ok = 1;
        }
        else if (!strcmp(key, "scale")) {
            static const char *const NAMES[] = {"fit", "integer", "stretch"};
            for (int i = 0; i < 3; i++)
                if (!strcmp(val, NAMES[i])) s->scale = i, ok = 1;
        } else if (!strcmp(key, "window_scale")) {
            int k = atoi(val);
            if (k >= 1 && k <= 8) s->window_scale = k, ok = 1;
        } else if (only_global) {
            continue;  /* the frontend's section: a system's key there is not this system's */
        } else {
            ok = sys_setting(key, val);
        }
        if (!ok) fprintf(stderr, "%s:%d: ignored '%s = %s'\n", path, n, key, val);
    }
    fclose(f);
}

void settings_load(Settings *s, const char *path, const char *section, const SettingOption *sys,
                   int (*sys_setting)(const char *key, const char *value)) {
    *s = (Settings){.gpu_driver = "auto", .scale = SCALE_FIT, .window_scale = 3, .record_misses = 1, .aspect_tv = 1};
    if (!path) return;  /* the defaults, no file (retrocast --headless) */
    ensure(path, section, sys);
    if (section && strcmp(section, SETTINGS_GLOBAL)) load_lines(s, path, SETTINGS_GLOBAL, 1, sys_setting);
    load_lines(s, path, section, 0, sys_setting);  /* the system's: its own, and overrides of the frontend's */
}
