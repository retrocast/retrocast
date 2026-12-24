/* retrocast --headless: retrocast without a window, for every system it links
 * (core/frontend/system.h); sdl3_main.c's main hands over before SDL starts. It picks the system as retrocast does, runs the
 * game from power-on for a number of frames with no input, a recording's,
 * the system's scripted play (--play, as its own headless program's) or
 * buttons held (--press F:BITS: pad 1's PAD_* bits, hex, for 6 frames from F),
 * and writes the last picture and the sound. Settings are the defaults and
 * --set's; no .ini is read or written.
 *
 *   retrocast --headless GAME [--system ID] [--frames N] [--replay FILE]
 *       [--play [SEED]] [--press F:BITS]... [--ppm FILE] [--wav FILE] [--set KEY=VALUE]... [--load STATE] [--save STATE]
 *
 * It prints "system=ID frames=N colours=C" (C: the colours of the last
 * picture) and exits 1 when the game halted (the reason on
 * stderr), 2 on a usage error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "state_file.h"
#include "system.h"
#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_SAMPLES 8192  /* sample frames a frame: far above any system's */

static int usage(const char *msg) {
    fprintf(stderr, "%s\nusage: retrocast --headless GAME [--system ID] [--frames N] [--replay FILE] [--play [SEED]] "
                    "[--press F:BITS]... [--ppm FILE] "
                    "[--wav FILE] [--set KEY=VALUE]... [--load STATE] [--save STATE]\n", msg);
    return 2;
}

const System *system_pick(const char *path, const char *wanted, char *err, size_t errlen) {
    int n = 0;
    while (system_list[n]) n++;
    if (wanted) {
        for (int i = 0; i < n; i++)
            if (!strcmp(wanted, system_list[i]->detector->id) || !strcmp(wanted, system_list[i]->app))
                return system_list[i];
        snprintf(err, errlen, "--system %s: not a system of this program", wanted);
        return NULL;
    }
    FILE *f = fopen(path, "rb");
    if (!f) return snprintf(err, errlen, "%s: cannot open", path), NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = size > 0 ? malloc((size_t)size) : NULL;
    size_t got = data ? fread(data, 1, (size_t)size, f) : 0;
    fclose(f);
    if (!data || got != (size_t)size) return free(data), snprintf(err, errlen, "%s: cannot read", path), NULL;
    const SystemDetector *dets[SYSTEMS_MAX];
    for (int i = 0; i < n && i < SYSTEMS_MAX; i++) dets[i] = system_list[i]->detector;
    int k = detect_system(dets, n < SYSTEMS_MAX ? n : SYSTEMS_MAX, data, (size_t)size, path, err, errlen);
    free(data);
    return k < 0 ? NULL : system_list[k];
}

int headless_main(int argc, char **argv) {
#ifdef _WIN32
    /* a window program has no console: print to the one it was started from, unless the output is redirected */
    int out = !GetStdHandle(STD_OUTPUT_HANDLE), errs = !GetStdHandle(STD_ERROR_HANDLE);
    if ((out || errs) && AttachConsole(ATTACH_PARENT_PROCESS)) {
        if (out) freopen("CONOUT$", "w", stdout);
        if (errs) freopen("CONOUT$", "w", stderr);
    }
#endif
    const char *path = NULL, *wanted = NULL, *replay = NULL, *ppm = NULL, *wav = NULL, *load = NULL, *save = NULL;
    const char *sets[64];
    int nsets = 0, play = 0, npress = 0;
    unsigned seed = 0, press_bits[64];
    long press_at[64];
    long frames = 60;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--headless")) continue;
        if (a[0] != '-' && !path) { path = a; continue; }
        if (!strcmp(a, "--play")) {  /* the seed is optional: the NES's script takes one */
            play = 1;
            if (v && *v && strspn(v, "0123456789") == strlen(v)) seed = (unsigned)strtoul(v, NULL, 10), i++;
            continue;
        }
        if (!v) return usage(a);
        if (!strcmp(a, "--system")) wanted = v;
        else if (!strcmp(a, "--frames")) frames = atol(v);
        else if (!strcmp(a, "--replay")) replay = v;
        else if (!strcmp(a, "--ppm")) ppm = v;
        else if (!strcmp(a, "--wav")) wav = v;
        else if (!strcmp(a, "--load")) load = v;
        else if (!strcmp(a, "--save")) save = v;
        else if (!strcmp(a, "--set") && nsets < 64) sets[nsets++] = v;
        else if (!strcmp(a, "--press") && npress < 64 && sscanf(v, "%ld:%x", &press_at[npress], &press_bits[npress]) == 2) npress++;
        else return usage(a);
        i++;
    }
    if (!path) return usage("no game");
    if (frames < 1) return usage("--frames must be positive");
    char err[1024];
    const System *sys = system_hardware_mode(system_pick(path, wanted, err, sizeof err), path);
    if (!sys) return fprintf(stderr, "%s\n", err), 2;
    if (play && !sys->play) return fprintf(stderr, "--play: %s has no scripted play\n", sys->detector->id), 2;

    Settings cfg;
    settings_load(&cfg, NULL, NULL, sys->settings, sys->setting);  /* NULL: the defaults, no file */
    for (int i = 0; i < nsets; i++) {
        char key[64];
        const char *eq = strchr(sets[i], '=');
        if (!eq || eq - sets[i] >= (long)sizeof key) return usage(sets[i]);
        snprintf(key, sizeof key, "%.*s", (int)(eq - sets[i]), sets[i]);
        if (!sys->setting || !sys->setting(key, eq + 1)) return fprintf(stderr, "--set %s: not a setting of %s\n", sets[i], sys->detector->id), 2;
    }
    SysInfo info = {0};
    int opened = sys->open(path, &cfg, &info, err, sizeof err);
    if (opened) return fprintf(stderr, "%s\n", err), opened == 2 ? 2 : 1;
    if (load && sys->state_load(load, err, sizeof err)) return fprintf(stderr, "%s: %s\n", load, err), 1;

    InputLog log = {0};
    if (replay && input_log_load(replay, &log)) return fprintf(stderr, "%s: not an input recording\n", replay), 1;
    if (replay && strcmp(log.system, sys->detector->id))
        return fprintf(stderr, "%s: recorded on %s, this is %s\n", replay, log.system, sys->detector->id), 1;

    uint32_t *rgb = calloc((size_t)info.width * info.height, sizeof *rgb);
    int channels = info.channels > 0 ? info.channels : 1;
    float *samples = malloc(sizeof *samples * MAX_SAMPLES * channels);
    int16_t *pcm = malloc(sizeof *pcm * MAX_SAMPLES * channels);
    FILE *wf = wav ? capture_wav_open(wav) : NULL;
    if (!rgb || !samples || !pcm || (wav && !wf)) return fprintf(stderr, "out of memory, or %s cannot be written\n", wav), 1;

    long done = 0;
    const char *why = NULL;
    char buf[1024];
    for (; done < frames; done++) {
        InputFrame in = {0};
        if (replay && done < log.count) in = log.frames[done], input_log_settings(&log, done, sys->setting);
        else if (play) sys->play(&in, done, seed);
        for (int k = 0; k < npress; k++)
            if (done >= press_at[k] && done < press_at[k] + 6) in.pad[0] |= (uint16_t)press_bits[k];
        if (in.flags & INPUT_RESET) sys->reset();
        int n = sys->frame(&in, rgb, samples, MAX_SAMPLES);
        if (wf) {
            for (int i = 0; i < n * channels; i++) {
                float s = samples[i] < -1 ? -1 : samples[i] > 1 ? 1 : samples[i];
                pcm[i] = (int16_t)(s * 32767);
            }
            capture_wav_samples(wf, pcm, (size_t)n * channels);
        }
        if (sys->halted && (why = sys->halted(buf, sizeof buf))) { done++; break; }
    }

    /* the whole frame buffer, as the systems' own headless programs write it (the window shows the cols x lines
       inside), one column per game pixel (info.dot: the PC Engine's buffer has 4 a pixel) */
    int dot = info.dot > 1 ? info.dot : 1, pw = info.width / dot, ph = info.height;
    for (int y = 0; y < ph; y++)
        for (int x = 0; x < pw; x++) rgb[(size_t)y * pw + x] = rgb[(size_t)y * info.width + (size_t)x * dot];
    const uint32_t *visible = rgb;
    int colours = 0;
    {   /* distinct colours of the picture, counted up to 256 */
        uint32_t seen[256];
        for (int y = 0; y < ph && colours < 256; y++)
            for (int x = 0; x < pw && colours < 256; x++) {
                uint32_t c = visible[(size_t)y * pw + x] & 0xffffff;
                int k = 0;
                while (k < colours && seen[k] != c) k++;
                if (k == colours) seen[colours++] = c;
            }
    }
    int status = 0;
    if (ppm && capture_ppm(ppm, visible, pw, ph, pw)) fprintf(stderr, "%s: cannot write\n", ppm), status = 1;
    if (wf && capture_wav_close(wf, (unsigned)info.sample_rate, (unsigned)channels)) fprintf(stderr, "%s: cannot write\n", wav), status = 1;
    state_file_picture(visible, pw, ph, info.cols / dot, info.lines, 1);
    if (save && sys->state_save(save)) fprintf(stderr, "%s: cannot save the state\n", save), status = 1;
    printf("system=%s frames=%ld colours=%d tag=%s\n", sys->detector->id, done, colours, info.tag);
    if (why) fprintf(stderr, "halted: %s\n", why), status = 1;
    /* no sys->close(): it writes the game's saves beside the game, and a headless run leaves no file behind */
    input_log_free(&log);
    free(rgb), free(samples), free(pcm);
    return status;
}
