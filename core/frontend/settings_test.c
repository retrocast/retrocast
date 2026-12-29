/* settings_test [DIR]: the settings file from the tables (settings.h), and
 * settings_value and settings_set as the window's menu uses them, on a file
 * in DIR (default: the current one). Exit 1 on a failure. */
#include "settings.h"

#include <stdio.h>
#include <string.h>

static const SettingOption SYS[] = {
    {"region", "Region", "auto=From the ROM|ntsc=NTSC|pal=PAL", "auto", "The console to run as:\nauto = the ROM's.", 0},
    {"bios", NULL, NULL, "default", "A file name.", 0},
    {"bios_2", NULL, NULL, "second", NULL, 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

static int taken(const char *key, const char *value) { (void)key, (void)value; return 1; }

static int read_all(const char *path, char *text, size_t size) {
    FILE *f = fopen(path, "r");  /* text: CRLF on Windows */
    if (!f) return -1;
    size_t n = fread(text, 1, size - 1, f);
    text[n] = 0;
    return fclose(f);
}

int main(int argc, char **argv) {
    char path[1024], value[64], text[8192];
    snprintf(path, sizeof path, "%s/settings_test.ini", argc > 1 ? argv[1] : ".");
    remove(path);
    int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

    /* no file: the defaults, the frontend's and the system's */
    CHECK(settings_value(path, NULL, SYS, "scale", value, sizeof value) && !strcmp(value, "fit"));
    CHECK(settings_value(path, NULL, SYS, "region", value, sizeof value) && !strcmp(value, "auto"));
    CHECK(settings_value(path, NULL, SYS, "record_misses", value, sizeof value) && !strcmp(value, "1"));
    CHECK(!settings_value(path, NULL, SYS, "nothing", value, sizeof value));

    /* settings_load writes the file from the tables: help, values, default */
    Settings s;
    settings_load(&s, path, NULL, SYS, taken);
    CHECK(read_all(path, text, sizeof text) == 0);
    CHECK(strstr(text, "\n# region: The console to run as:\n# auto = the ROM's.\n# values: auto ntsc pal\nregion = auto\n"));
    CHECK(strstr(text, "\n# bios: A file name.\nbios = default\nbios_2 = second\n"));  /* free text: no values */
    CHECK(strstr(text, "\nscale = fit\n") && strstr(text, "\nrecord_misses = 1\n"));
    CHECK(strstr(text, "scale = fit") < strstr(text, "region = auto") &&
          strstr(text, "region = auto") < strstr(text, "record_misses = 1"));  /* the frontend's, the system's, the tail */

    /* set: the value replaced, the rest kept */
    CHECK(settings_set(path, NULL, SYS, "region", "pal") == 0);
    CHECK(settings_value(path, NULL, SYS, "region", value, sizeof value) && !strcmp(value, "pal"));
    CHECK(read_all(path, text, sizeof text) == 0 && strstr(text, "# values: auto ntsc pal\nregion = pal\n"));

    /* a comment after the value stays, with its spacing; a key the file lacks is added */
    FILE *f = fopen(path, "w");
    if (f) fputs("# old\nscale = integer\nregion = auto   # auto or pal\n", f), fclose(f);
    CHECK(settings_set(path, NULL, SYS, "region", "ntsc") == 0);
    CHECK(settings_set(path, NULL, SYS, "cpu_speed", "150") == 0);
    CHECK(read_all(path, text, sizeof text) == 0 &&
          !strcmp(text, "# old\nscale = integer\nregion = ntsc   # auto or pal\ncpu_speed = 150\n"));
    settings_load(&s, path, NULL, SYS, taken);
    CHECK(s.scale == SCALE_INTEGER);

    /* no file: set writes the defaults first */
    remove(path);
    CHECK(settings_set(path, NULL, SYS, "shader", "crt") == 0);
    CHECK(read_all(path, text, sizeof text) == 0 && strstr(text, "\nshader = crt\n") && strstr(text, "\nregion = auto\n"));

    /* sections (retrocast.ini): [retrocast] the frontend's for every system, a system's section its own and its
     * overrides of the frontend's; a key a section lacks goes at its end, before the next */
    f = fopen(path, "w");
    if (f) fputs("# head\n\n[retrocast]\nscale = integer\n\n[nes]\nregion = auto\n\n[gb]\nscale = stretch\n", f), fclose(f);
    CHECK(settings_value(path, "nes", SYS, "scale", value, sizeof value) && !strcmp(value, "integer"));  /* [retrocast]'s */
    CHECK(settings_value(path, "gb", SYS, "scale", value, sizeof value) && !strcmp(value, "stretch"));   /* gb's override */
    CHECK(settings_value(path, "gb", SYS, "region", value, sizeof value) && !strcmp(value, "auto"));     /* not set: the default */
    CHECK(settings_set(path, SETTINGS_GLOBAL, SYS, "scale", "fit") == 0);  /* the start screen's Settings: every system's */
    CHECK(settings_set(path, "gb", SYS, "scale", "integer") == 0);    /* gb's override changed, [retrocast] kept */
    CHECK(settings_set(path, "nes", SYS, "region", "pal") == 0);      /* the system's own: in its section */
    CHECK(read_all(path, text, sizeof text) == 0 &&
          !strcmp(text, "# head\n\n[retrocast]\nscale = fit\n\n[nes]\nregion = pal\n\n[gb]\nscale = integer\n"));
    CHECK(settings_value(path, "gb", SYS, "region", value, sizeof value) && !strcmp(value, "auto"));  /* nes's stays nes's */
    settings_load(&s, path, "nes", SYS, taken);
    CHECK(s.scale == SCALE_FIT);
    settings_load(&s, path, "gb", SYS, taken);
    CHECK(s.scale == SCALE_INTEGER);
    CHECK(settings_in(path, "gb", "scale", value, sizeof value) && !settings_in(path, "nes", "scale", value, sizeof value));
    CHECK(settings_set(path, "gb", SYS, "scale", NULL) == 0);  /* Global: the override dropped */
    CHECK(read_all(path, text, sizeof text) == 0 &&
          !strcmp(text, "# head\n\n[retrocast]\nscale = fit\n\n[nes]\nregion = pal\n\n[gb]\n"));
    settings_load(&s, path, "gb", SYS, taken);
    CHECK(s.scale == SCALE_FIT);
    CHECK(settings_set(path, "gb", SYS, "scale", "stretch") == 0 && settings_in(path, "gb", "scale", value, sizeof value) &&
          !strcmp(value, "stretch"));  /* an override again: in [gb] */

    /* a section the file lacks: added at the end with the system's own defaults only */
    settings_load(&s, path, "md", SYS, taken);
    CHECK(s.scale == SCALE_FIT);
    CHECK(read_all(path, text, sizeof text) == 0 && strstr(text, "\n[md]\n") && strstr(strstr(text, "[md]"), "region = auto") &&
          !strstr(strstr(text, "[md]"), "scale ="));

    /* no file: [retrocast] with the frontend's, then the system's section with its own */
    remove(path);
    settings_load(&s, path, "nes", SYS, taken);
    CHECK(read_all(path, text, sizeof text) == 0 && strstr(text, "[retrocast]") && strstr(text, "[nes]") &&
          strstr(text, "[retrocast]") < strstr(text, "scale = fit") && strstr(text, "scale = fit") < strstr(text, "[nes]") &&
          strstr(text, "[nes]") < strstr(text, "region = auto") && !strstr(text, "record_misses"));

    /* an older version's nes.ini: its keys into the section; frontend values only where they differ */
    char old[1100];
    snprintf(old, sizeof old, "%s.old", path);
    f = fopen(old, "w");
    if (f) fputs("# old\nscale = stretch\ntv_frame = 0\nregion = pal\nkey_a = X\nrecord_misses = 1\n", f), fclose(f);
    CHECK(settings_import(path, "a26", SYS, old) == 0);
    CHECK(read_all(path, text, sizeof text) == 0 && strstr(text, "[a26]"));
    const char *a26 = strstr(text, "[a26]");
    CHECK(a26 && strstr(a26, "\nscale = stretch\n") && strstr(a26, "\nregion = pal\n") && strstr(a26, "\nkey_a = X\n") &&
          !strstr(a26, "tv_frame") && !strstr(a26, "record_misses"));
    settings_load(&s, path, "a26", SYS, taken);
    CHECK(s.scale == SCALE_STRETCH);
    remove(old);

    remove(path);
    if (!failures) puts("settings: all checks passed");
    return failures != 0;
}
