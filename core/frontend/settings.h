/* Frontend settings: an INI-style file, created with defaults and comments
 * when missing: a recompiled game's <program>.ini next to it; retrocast's
 * retrocast.ini (sdl3_main.c: where it is): [retrocast] for the frontend's
 * own settings (settings_options: one for every system), and a [section] per
 * system for its settings and keys, where a frontend setting written there
 * overrides [retrocast]'s for that system. Each function takes the system's
 * section, NULL for a file without sections. The settings are tables (SettingOption): the
 * frontend's own (settings_options) and each system's (System.settings);
 * one entry gives the file its comment and default and the window's menu
 * its line. Keys the frontend does not know go to the system
 * (system.h: System.setting). */
#ifndef CORE_SETTINGS_H
#define CORE_SETTINGS_H

#include <stddef.h>

enum { SCALE_FIT, SCALE_INTEGER, SCALE_STRETCH };

#define SETTINGS_GLOBAL "retrocast"  /* the frontend's section */

typedef struct {
    int fullscreen;    /* 0/1 */
    int osd;           /* 0/1: the on-screen stats (F10) */
    int scale;         /* SCALE_* */
    int shader;        /* SHADER_* (shaders.h) */
    char gpu_driver[16]; /* "auto", "direct3d12", "vulkan", "metal" */
    int window_scale;  /* starting window size, multiples of the content size */
    int record_misses; /* recompiled games: keep interpreted ROM code in <program>.misses */
    int aspect_tv;     /* 1: pixels as on a TV (the system's aspect); 0: square */
} Settings;

/* One setting. A list ends with a NULL key. */
typedef struct {
    const char *key;
    const char *label;    /* its name in the menu; NULL: only in the file */
    const char *choices;  /* the values as the file spells them, '|' between, each with
                           * an optional "=Name" the menu shows ("0=Off|1=On");
                           * NULL: free text, only in the file */
    const char *def;      /* the default, as the file spells it */
    const char *help;     /* what it does: the file's comment and the menu's description ('\n': a new line in the file);
                           * NULL: the option above says it (free text only) */
    int live;             /* the system's setting() takes it at once; else when the game is opened again */
} SettingOption;
/* A heading in the menu's list, grouping the rows under it: no key, nothing in the file. */
#define SETTING_CAPTION(label) {"", label, NULL, NULL, "", 0}
static inline int setting_is_caption(const SettingOption *o) { return o->key && !o->key[0]; }

/* The 68000 systems' cpu_speed (cpu/m68k/m68k_cpu.h: m68k_speed). */
#define SETTING_CPU_SPEED                                                                            \
    {"cpu_speed", "CPU speed", "100=100%|150=150%|200=200%|300=300%|400=400%", "100",                 \
     "The 68000's speed in percent of the real one (100 to 400). Above 100, busy\n"                    \
     "scenes slow down less; a game timed to the CPU may then run wrong.", 1}

/* The frontend's own, for the menu's Video tab. */
extern const SettingOption settings_options[];

/* Fills s with defaults, then the values found in path's section. Writes a
 * commented default file if path does not exist (a section the file lacks:
 * added at its end), with the system's own settings (sys) in it. Bad lines are reported on stderr. Every other key is passed to
 * sys_setting (1 = taken). */
void settings_load(Settings *s, const char *path, const char *section, const SettingOption *sys,
                   int (*sys_setting)(const char *key, const char *value));

/* "1"/"on"/"yes"/"true" or "0"/"off"/"no"/"false" into *out; 0 if neither. */
int settings_bool(const char *value, int *out);
/* a shader's name ("none", "sharp", "crt", ...) as SHADER_* (shaders.h), or -1 */
int settings_shader(const char *value);

/* A key's value: from the file (the section, then for a frontend setting [retrocast]), else its default
 * (sys: the system's). 1 if found. */
int settings_value(const char *path, const char *section, const SettingOption *sys, const char *key, char *out, size_t size);

/* Set a key in the file's section, keeping every other line and comment (a
 * key not in it is added at the section's end; no file or section: written
 * with the defaults first; value NULL: its line removed, as a system's override dropped). 0 on success. */
int settings_set(const char *path, const char *section, const SettingOption *sys, const char *key, const char *value);
/* key in the section itself (no default, no [retrocast]'s): 1 with its value in out. */
int settings_in(const char *path, const char *section, const char *key, char *out, size_t size);

/* 1 if key is one of the frontend's own settings (settings_options). */
int settings_is_global(const char *key);

/* An older version's file for one system (old: nes.ini, ...) into path's section: its keys, and its frontend
 * settings that differ from [retrocast]'s (overrides). 0 on success. */
int settings_import(const char *path, const char *section, const SettingOption *sys, const char *old);

#endif
