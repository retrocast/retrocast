/* A libretro core without a window, for the reference harnesses
 * (tools/reference/genesis_blastem.py): runs a game from power-on with no
 * input and writes OUT/NNNNN.ram (the core's system RAM; --swap16 swaps each
 * 16-bit word's bytes, for cores that keep it as host-order words) and
 * OUT/NNNNN.ppm (the frame the core last showed) at the given frames; --press F
 * holds Start on pad 1 for 6 frames from frame F (as genesis_headless --press);
 * --replay FILE plays a retrocast --record file's pads instead;
 * --option KEY=VALUE sets one of the core's options. Use
 * --bench to discard the core's output and use OUT only for system files;
 * --pictures leaves the RAM out; --sound writes OUT/sound.raw, every sample (16-bit stereo at the core's rate).
 *   libretro_dump CORE.dll ROM FRAMES(a,b,...) OUT [--bench] [--pictures] [--sound] [--swap16] [--press F]... [--replay FILE] [--option KEY=VALUE]...
 * Built with gcc by the harness (a .dll on Windows, a .so elsewhere);
 * libretro.h's few definitions are below. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define OPEN(path) LoadLibraryA(path)
#define FIND(lib, name) (void *)GetProcAddress(lib, name)
typedef HMODULE Lib;
#else
#include <dlfcn.h>
#define OPEN(path) dlopen(path, RTLD_NOW)
#define FIND(lib, name) dlsym(lib, name)
typedef void *Lib;
#endif

struct game_info { const char *path; const void *data; size_t size; const char *meta; };
enum { ENV_GET_CAN_DUPE = 3, ENV_SET_PIXEL_FORMAT = 10, ENV_GET_VARIABLE = 15, ENV_GET_SYSTEM_DIRECTORY = 9, ENV_GET_SAVE_DIRECTORY = 31,
       ENV_GET_LOG_INTERFACE = 27, FMT_0RGB1555 = 0, FMT_XRGB8888 = 1, FMT_RGB565 = 2, MEMORY_SYSTEM_RAM = 2 };

static unsigned fmt = FMT_0RGB1555, fw, fh;
static uint32_t frame[1024 * 1024];
static const char *dir;
struct variable { const char *key, *value; };
static const char *option[16];  /* KEY=VALUE */
static int noption;

static void log_cb(int level, const char *f, ...) { (void)level; (void)f; }
static int env(unsigned cmd, void *data) {
    switch (cmd) {
    case ENV_SET_PIXEL_FORMAT: fmt = *(unsigned *)data; return 1;
    case ENV_GET_CAN_DUPE: *(int *)data = 1; return 1;
    case ENV_GET_SYSTEM_DIRECTORY: case ENV_GET_SAVE_DIRECTORY: *(const char **)data = dir; return 1;
    case ENV_GET_LOG_INTERFACE: *(void **)data = (void *)log_cb; return 1;
    case ENV_GET_VARIABLE: {
        struct variable *v = data;
        v->value = NULL;
        for (int k = 0; v->key && k < noption; k++) {
            size_t n = strlen(v->key);
            if (!strncmp(option[k], v->key, n) && option[k][n] == '=') v->value = option[k] + n + 1;
        }
        return v->value != NULL;
    }
    default: return 0;
    }
}
static void video(const void *px, unsigned w, unsigned h, size_t pitch) {
    if (!px || w * h > sizeof frame / 4) return;  /* a dupe: the last frame stays */
    fw = w, fh = h;
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            const uint8_t *row = (const uint8_t *)px + y * pitch;
            uint32_t c;
            if (fmt == FMT_XRGB8888) c = ((const uint32_t *)row)[x] & 0xFFFFFF;
            else {
                unsigned v = ((const uint16_t *)row)[x], r, g, b;
                if (fmt == FMT_RGB565) r = v >> 11, g = (v >> 5) & 63, b = v & 31, g = g << 2 | g >> 4;
                else r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31, g = g << 3 | g >> 2;
                c = (r << 3 | r >> 2) << 16 | g << 8 | (b << 3 | b >> 2);
            }
            frame[y * w + x] = c;
        }
}
static FILE *sound;
static void audio(int16_t l, int16_t r) { if (sound) fwrite((int16_t[]){l, r}, 2, 2, sound); }
static void discard_video(const void *px, unsigned w, unsigned h, size_t pitch) {
    (void)px; (void)w; (void)h; (void)pitch;
}
static size_t audio_batch(const int16_t *d, size_t n) { if (sound) fwrite(d, 4, n, sound); return n; }
static void poll(void) {}
static long now, press[64];
static int npress;
static uint16_t (*replay)[4];  /* --replay: each frame's pads, PAD_* bits (core/input_log.h) */
static long replay_n;
/* libretro's joypad ids (B, Y, Select, Start, Up, Down, Left, Right, A, X, L, R) as PAD_* bits */
static const uint16_t PAD_OF_ID[12] = {0x02, 0x200, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x01, 0x100, 0x400, 0x800};
static int16_t input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
    (void)dev; (void)idx;
    if (replay) return port < 4 && id < 12 && now < replay_n && (replay[now][port] & PAD_OF_ID[id]);
    if (port || id != 3) return 0;  /* RETRO_DEVICE_ID_JOYPAD_START */
    for (int k = 0; k < npress; k++)
        if (now >= press[k] && now < press[k] + 6) return 1;
    return 0;
}

#define SYM(T, name) __typeof__(T) name = (T)FIND(core, #name); if (!name) { fprintf(stderr, "no %s\n", #name); return 2; }

/* A retrocast --record file, versions 2-4: the pads of each frame; resets and settings skipped. */
static int load_replay(const char *path) {
    FILE *f = fopen(path, "rb");
    unsigned char h[9];
    if (!f || fread(h, 1, 9, f) != 9 || memcmp(h, "RCIN", 4) || h[4] < 2 || h[4] > 4) {
        fprintf(stderr, "%s: not a version 2-4 recording\n", path);
        if (f) fclose(f);
        return 1;
    }
    int pads = h[4] == 2 ? 2 : 4, stick = h[4] == 4;
    long cap = 0;
    for (;;) {
        unsigned char b[4 * 4];
        uint16_t pad[4] = {0};
        int ok = 1;
        for (int p = 0; p < pads && ok; p++) {
            ok = fread(b, 1, stick ? 4 : 2, f) == (size_t)(stick ? 4 : 2);
            pad[p] = (uint16_t)(b[0] | b[1] << 8);
        }
        int flags = ok ? fgetc(f) : EOF;
        if (flags == EOF) break;
        if (flags & 0x80) {  /* INPUT_SETTINGS: a count, then length-prefixed strings */
            int n = fgetc(f);
            for (int k = 0; k < n; k++) {
                int len = fgetc(f);
                if (len == EOF) break;
                fseek(f, len, SEEK_CUR);
            }
        }
        if (replay_n == cap) {
            cap = cap ? cap * 2 : 4096;
            void *grown = realloc(replay, (size_t)cap * sizeof *replay);
            if (!grown) { fclose(f); return 1; }
            replay = grown;
        }
        memcpy(replay[replay_n++], pad, sizeof pad);
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: libretro_dump CORE ROM FRAMES OUT [--bench] [--pictures] [--swap16]\n"); return 2; }
    int swap = 0, bench = 0, pictures = 0;
    for (int i = 5; i < argc; i++)
        if (!strcmp(argv[i], "--swap16")) swap = 1;
        else if (!strcmp(argv[i], "--bench")) bench = 1;
        else if (!strcmp(argv[i], "--pictures")) pictures = 1;
        else if (!strcmp(argv[i], "--sound")) {
            char path[1024];
            snprintf(path, sizeof path, "%s/sound.raw", argv[4]);
            if (!(sound = fopen(path, "wb"))) { perror(path); return 2; }
        } else if (!strcmp(argv[i], "--press") && i + 1 < argc && npress < 64) press[npress++] = strtol(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--option") && i + 1 < argc && noption < 16) option[noption++] = argv[++i];
        else if (!strcmp(argv[i], "--replay") && i + 1 < argc && load_replay(argv[++i])) return 2;
    dir = argv[4];
    Lib core = OPEN(argv[1]);
    if (!core) { fprintf(stderr, "cannot load %s\n", argv[1]); return 2; }
    SYM(void (*)(int (*)(unsigned, void *)), retro_set_environment)
    SYM(void (*)(void (*)(const void *, unsigned, unsigned, size_t)), retro_set_video_refresh)
    SYM(void (*)(void (*)(int16_t, int16_t)), retro_set_audio_sample)
    SYM(void (*)(size_t (*)(const int16_t *, size_t)), retro_set_audio_sample_batch)
    SYM(void (*)(void (*)(void)), retro_set_input_poll)
    SYM(void (*)(int16_t (*)(unsigned, unsigned, unsigned, unsigned)), retro_set_input_state)
    SYM(void (*)(void), retro_init)
    SYM(int (*)(const struct game_info *), retro_load_game)
    SYM(void (*)(void), retro_run)
    SYM(void *(*)(unsigned), retro_get_memory_data)
    SYM(size_t (*)(unsigned), retro_get_memory_size)
    retro_set_environment(env);
    retro_init();
    retro_set_video_refresh(bench ? discard_video : video);
    retro_set_audio_sample(audio), retro_set_audio_sample_batch(audio_batch);
    retro_set_input_poll(poll), retro_set_input_state(input);
    FILE *f = fopen(argv[2], "rb");
    if (!f) { perror(argv[2]); return 2; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    void *rom = malloc((size_t)size);
    if (fread(rom, 1, (size_t)size, f) != (size_t)size) { perror(argv[2]); return 2; }
    fclose(f);
    struct game_info gi = {argv[2], rom, (size_t)size, NULL};
    if (!retro_load_game(&gi)) { fprintf(stderr, "the core refused %s\n", argv[2]); return 1; }
    /* Some cores (Beetle PCE) read no pad until the frontend plugs one in. */
    void (*port_device)(unsigned, unsigned) = (void (*)(unsigned, unsigned))FIND(core, "retro_set_controller_port_device");
    for (unsigned p = 0; port_device && p < 4; p++) port_device(p, 1);  /* RETRO_DEVICE_JOYPAD */
    long last = 0;
    for (char *p = argv[3]; *p; p++)
        if ((p == argv[3] || p[-1] == ',') && strtol(p, NULL, 10) > last) last = strtol(p, NULL, 10);
    char path[1024];
    for (long n = 1; n <= last; n++) {
        now = n - 1;  /* frames before this one, as genesis_headless counts */
        retro_run();
        if (bench) continue;
        int hit = 0;
        for (char *p = argv[3]; *p; p++)
            if ((p == argv[3] || p[-1] == ',') && strtol(p, NULL, 10) == n) hit = 1;
        if (!hit) continue;
        FILE *o;
        if (!pictures) {
            size_t rs = retro_get_memory_size(MEMORY_SYSTEM_RAM);
            uint8_t *ram = retro_get_memory_data(MEMORY_SYSTEM_RAM);
            snprintf(path, sizeof path, "%s/%05ld.ram", argv[4], n);
            if (!(o = fopen(path, "wb"))) { perror(path); return 2; }
            for (size_t i = 0; ram && i < rs; i++) fputc(ram[swap ? i ^ 1 : i], o);
            fclose(o);
        }
        snprintf(path, sizeof path, "%s/%05ld.ppm", argv[4], n);
        if (!(o = fopen(path, "wb"))) { perror(path); return 2; }
        fprintf(o, "P6\n%u %u\n255\n", fw, fh);
        for (unsigned i = 0; i < fw * fh; i++) fputc(frame[i] >> 16 & 255, o), fputc(frame[i] >> 8 & 255, o), fputc(frame[i] & 255, o);
        fclose(o);
    }
    if (sound) fclose(sound);
    return 0;  /* no retro_deinit: the process ends */
}
