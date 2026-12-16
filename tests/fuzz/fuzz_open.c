/* libFuzzer target: one system's loader and its first frames, fed any bytes.
 * Built per system with FUZZ_SYSTEM=<sys>_system (CMakeLists.txt). A file a
 * player could have must be refused with a reason, never crash. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "system.h"

extern const System FUZZ_SYSTEM;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const System *sys = &FUZZ_SYSTEM;
    static char path[128];
    if (!path[0]) {  /* in run.sh's folder for this target, or our own: close() writes saves beside the game */
        const char *folder = getenv("FUZZ_FOLDER");  /* run.sh's: qsound.zip, 5200.rom, msx.rom, coleco.rom */
        if (folder) snprintf(path, sizeof path, "%s", folder);
        else snprintf(path, sizeof path, "/tmp/fuzz-%d", (int)getpid()), mkdir(path, 0700);
#ifdef FUZZ_FILE  /* an arcade set, found by name, or a game whose BIOS sits beside it (tests/fuzz/seeds.py) */
        snprintf(path + strlen(path), sizeof path - strlen(path), "/%s", FUZZ_FILE);
#else  /* the system's first extension: some loaders go by it */
        const char *ext = sys->detector->exts;
        snprintf(path + strlen(path), sizeof path - strlen(path), "/game%.*s", (int)strcspn(ext, " "), ext);
#endif
    }
    FILE *f = fopen(path, "wb");
    if (!f) abort();
    fwrite(data, 1, size, f);
    fclose(f);

    Settings cfg;
    settings_load(&cfg, NULL, NULL, sys->settings, sys->setting);
    SysInfo info = {0};
    char err[1024];
    if (sys->open(path, &cfg, &info, err, sizeof err) == 0) {
        /* sized as headless_main.c sizes them, so ASan sees a write past them */
        uint32_t *rgb = calloc((size_t)info.width * info.height, sizeof *rgb);
        float *samples = malloc(sizeof *samples * 8192 * (info.channels ? info.channels : 1));
        InputFrame in = {0};
        for (int i = 0; i < 2; i++) sys->frame(&in, rgb, samples, 8192);
        free(rgb);
        free(samples);
        sys->close();  /* else each game opened stays allocated: 4 GB within a nightly run (#272) */
    }
    remove(path);
    return 0;
}
