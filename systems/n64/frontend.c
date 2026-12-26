/* The Nintendo 64 for the SDL3 frontend (core/frontend/system.h): loading,
 * the saves beside the ROM (ROM.sav: the cartridge's chip; ROM.pak: player
 * 1's Controller Pak), the pads, the picture and the sound. A recompiled
 * game (n64_recompile) plays the ROM it embeds, and what the interpreter
 * still ran goes to NAME.misses for the next build. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "file.h"
#include "n64.h"
#ifdef __EMSCRIPTEN__
#include "hle_web.h"
#include "rsp_web.h"
#endif
#include "system.h"
#ifdef N64_GPU
#include "n64_gpu.h"
#ifndef __EMSCRIPTEN__
#include "hle_gpu.h"
#endif
#endif

#ifndef APP_NAME
#define APP_NAME "n64"
#endif

static const SettingOption SETTINGS[] = {
    {"arrows", "Arrows and D-pad", "auto=As the game needs|stick=The stick|dpad=The D-pad", "auto",
     "What the arrow keys and a gamepad's or the screen's D-pad move: the\n"
     "Nintendo 64 pad's stick, which most games play with, or its D-pad. auto\n"
     "takes the D-pad for the games known not to use the stick, such as\n"
     "Kirby 64. A gamepad's left stick is always the stick.", 1},
    {"resolution", "Resolution", "1x=The console's|2x=Twice|4x=Four times", "1x",
     "More than the console's draws edges and distant things finer, for the\n"
     "window alone: the game runs the same. The graphics card does it; without\n"
     "one that can, the processor draws twice at most. Taken when the game is\n"
     "opened again.", 0},
#ifdef N64_GPU
    {"graphics", "Graphics", "accurate=Accurate|fast=Fast", "accurate",
     "Fast lets the graphics card draw a game's picture its own way: far less\n"
     "work for a phone or a slow computer, but details differ from the\n"
     "console's. For over 180 games whose pictures were compared, such as Kirby\n"
     "64 and Ocarina of Time; others are always drawn accurately. Taken when\n"
     "the game is opened again.", 0},
#endif
    {NULL, NULL, NULL, NULL, NULL, 0},
};

/* Games that answer the D-pad and not the stick, by the ID in the header; each tried with both,
 * in play and not in a menu alone: there some, such as Virtual Pro Wrestling 64, answer the stick too. */
static const char DPAD_GAMES[] = "NFG NFY NK4 NKA NN6 NPT NPY NT6";
static char arrows = 'a';   /* the setting's first letter: auto, stick, dpad */
static bool game_wants_dpad;
static unsigned times = 1, opened = 1;  /* the console's resolution: for the next sys_open, and since the last */
#ifdef N64_GPU
static bool fast;                       /* for the next sys_open */
static hle_card *card;                  /* n64.hle's, if it has one */
/* IDs checked beside the accurate machine. See the verification log
 * for comparisons and games still using accurate graphics. */
static const char FAST_GAMES[] =
    "BPY CDZ CFZ CLB CP2 CPS CZL MGV N22 N2M N2P N2V N32 N3D N3H N3P N3T N64 N7I N8I N8M N8W N9B N9C N9F N9H N9M NA2 "
    "NAB NAC NAD NAF NAG NAH NAL NAM NAR NAS NAY NB2 NB3 NB4 NB6 NB7 NB8 NB9 NBA NBC NBD NBE NBF NBH NBI NBJ NBK NBL "
    "NBM NBN NBO NBP NBQ NBR NBS NBU NBV NBW NBX NBY NBZ NC2 NCB NCC NCD NCE NCF NCG NCH NCK NCL NCO NCR NCS NCT NCU "
    "NCW NCX NCY NCZ ND2 ND3 ND4 ND6 NDA NDC NDE NDF NDH NDL NDM NDN NDO NDP NDQ NDR NDS NDT NDU NDW NDZ NEA NEG NEL "
    "NEN NEP NER NET NEV NF2 NF9 NFB NFD NFF NFG NFH NFL NFO NFQ NFR NFS NFW NFX NFY NFZ NG2 NG5 NG6 NGA NGB NGC NGE "
    "NGL NGM NGN NGP NGR NGS NGT NGU NGV NH5 NH9 NHA NHB NHC NHF NHG NHK NHL NHN NHO NHP NHS NHT NHV NHW NHX NHY NIB "
    "NIC NIM NIR NIS NIV NJ2 NJ3 NJ5 NJA NJE NJG NJL NJM NJO NJP NJQ NK2 NK4 NKA NKE NKG NKI NKJ NKK NKM NKR NKT NL2 "
    "NLB NLC NLG NLR NM3 NM4 NM6 NM9 NMA NMB NMD NME NMF NMG NMH NMI NMJ NMK NMM NMO NMP NMQ NMR NMS NMT NMU NMV NMW "
    "NMX NMY NMZ NN2 NN6 NNB NNC NNL NNR NNS NNX NO2 NO7 NOB NOF NOH NOM NOS NOW NP2 NP3 NP4 NP6 NP9 NPA NPB NPC NPE "
    "NPF NPH NPK NPL NPM NPN NPO NPP NPQ NPR NPS NPT NPU NPW NPX NPY NPZ NQ2 NQ8 NQ9 NQB NQC NQK NR2 NR6 NR7 NRA NRC "
    "NRD NRG NRH NRI NRK NRO NRP NRR NRT NRU NRV NRW NRX NRZ NS2 NS3 NS4 NS6 NSA NSB NSC NSD NSF NSG NSI NSJ NSK NSL "
    "NSM NSN NSO NSP NSQ NSS NSU NSV NSW NSX NSY NSZ NT2 NT4 NT6 NT9 NTA NTB NTC NTD NTE NTF NTH NTI NTJ NTK NTM NTN "
    "NTP NTQ NTR NTS NTT NTU NTX NTY NUB NUM NUT NV2 NV3 NV8 NVB NVC NVG NVL NVP NVR NVY NW2 NW4 NW8 NWA NWB NWC NWD "
    "NWF NWG NWI NWL NWM NWN NWP NWQ NWR NWS NWT NWU NWV NWW NWX NWZ NX2 NX3 NXF NXG NXO NY2 NYK NYP NYS NYW NZL NZO "
    "NZS";
#endif

static int sys_setting(const char *key, const char *val) {
    if (!strcmp(key, "resolution") && (!strcmp(val, "1x") || !strcmp(val, "2x") || !strcmp(val, "4x"))) return times = (unsigned)(val[0] - '0'), 1;
#ifdef N64_GPU
    if (!strcmp(key, "graphics") && (!strcmp(val, "accurate") || !strcmp(val, "fast"))) return fast = val[0] == 'f', 1;
#endif
    if (strcmp(key, "arrows") || (strcmp(val, "auto") && strcmp(val, "stick") && strcmp(val, "dpad"))) return 0;
    arrows = val[0];
    return 1;
}

static N64 n64;
static char sav_path[1040], pak_path[1040], misses_path[1024];

/* What is written over an unlike file is what of it fits: a save from another program may be longer or shorter. */
static void load_save(const char *path, uint8_t *to, size_t size) {
    size_t n;
    uint8_t *data = size ? file_read(path, &n) : NULL;
    if (data) memcpy(to, data, n < size ? n : size);
    free(data);
}

/* At `wanted` times the console's resolution, on the graphics card or, twice at most, the processor. Returns what it is. */
static unsigned scale(unsigned wanted, const Settings *settings) {
#ifdef N64_GPU
    for (unsigned times = wanted; times > 1; times /= 2) {  /* a card may have too little memory for 4 */
        scaled_gpu *gpu = n64_gpu(times, strcmp(settings->gpu_driver, "auto") ? settings->gpu_driver : NULL);
        if (gpu && n64_scale_gpu(&n64, times, gpu)) return times;
    }
#endif
    (void)settings;
    if (wanted > 2) fprintf(stderr, "%s: no graphics card for four times the resolution: twice\n", APP_NAME), wanted = 2;
    if (wanted > 1 && !n64_scale(&n64, wanted)) fprintf(stderr, "%s: no memory for twice the resolution\n", APP_NAME), wanted = 1;
    return wanted;
}

#ifdef N64_GPU
/* Returns at how many times the console's resolution, or 0: no card can. */
static unsigned fast_open(const char *driver) {
    const unsigned lines = n64.pal ? 288 : 240;
    hle_open(&n64, NULL, false);
#ifdef __EMSCRIPTEN__
    (void)driver;
    return (card = hle_web(times, lines)) && hle_open(&n64, card, false) ? times : 0;
#else
    for (unsigned at = times; at; at /= 2)  /* a card may have too little memory for 4 */
        if ((card = hle_gpu(at, lines, strcmp(driver, "auto") ? driver : NULL))) return hle_open(&n64, card, false) ? at : 0;
    return 0;
#endif
}
#endif

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    const n64_rom_image *own = &n64_recomp_rom;
    if (!path && !own->data) return snprintf(err, errlen, "usage: %s ROM [--frames N] [--record FILE] [--replay FILE]", APP_NAME), 2;
    char msg[200], beside[1024];
    int bad;
    if (path) {
        size_t size;
        uint8_t *rom = file_read(path, &size);
        if (!rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
        bad = n64_load(&n64, rom, size, msg, sizeof msg);
        free(rom);
    } else {  /* saves and states: the ROM's file name next to the program */
        bad = n64_load(&n64, own->data, own->size, msg, sizeof msg);
        snprintf(beside, sizeof beside, "%s%s", file_program_dir(), own->name);
        path = beside;
    }
    if (bad) return snprintf(err, errlen, "%s: %s", path, msg), 1;
    const char id[4] = {(char)n64.rom[0x3b], (char)n64.rom[0x3c], (char)n64.rom[0x3d], 0};
    const bool has_id = strlen(id) == 3 && !strchr(id, ' ');
    game_wants_dpad = has_id && strstr(DPAD_GAMES, id);
    if (snprintf(info->state_path, sizeof info->state_path, "%s.state.png", path) >= (int)sizeof info->state_path) {
        n64_free(&n64);
        return snprintf(err, errlen, "%s: the path is too long", path), 1;
    }
    snprintf(sav_path, sizeof sav_path, "%s.sav", path);  /* shorter than the state's */
    snprintf(pak_path, sizeof pak_path, "%s.pak", path);
    load_save(sav_path, n64.save, n64.save_size);
    load_save(pak_path, n64.pak, sizeof n64.pak);
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (own->hash == n64.rom_hash && settings->record_misses && n64_use_code(&n64, true, true)) {
        FILE *old = fopen(misses_path, "r");  /* what earlier sessions found */
        if (old) fclose(old);
        if (old && !vr4300_regions_load(n64.cpu.code->record, misses_path)) {
            fprintf(stderr, "%s: not a list of misses: left as it is\n", misses_path);
            n64_use_code(&n64, true, false);
        } else {
            n64.cpu.code->record->changed = false;
        }
    }
#ifdef __EMSCRIPTEN__
    rsp_web_open(&n64);
#endif
    opened = 0;
#ifdef N64_GPU
    const bool known = has_id && strstr(FAST_GAMES, id);
    if (fast && !(known && (opened = fast_open(settings->gpu_driver))))
        fprintf(stderr, "%s: %s: accurate graphics\n", APP_NAME, known ? "no graphics card for fast ones" : "fast graphics are not for this game");
#endif
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%.255s", name);
    snprintf(info->tag, sizeof info->tag, "%s", n64.pal ? n64.hle ? "N64, PAL, fast" : "N64, PAL" : n64.hle ? "N64, fast" : "Nintendo 64");
#ifdef __EMSCRIPTEN__
    if (opened) opened = 1;  /* the card has its own picture */
#endif
    if (!opened) opened = scale(times, settings);
    info->width = info->cols = 640 * (int)opened;
    info->height = info->lines = (n64.pal ? 288 : 240) * (int)opened;
    info->fps = n64.pal ? 49656530.0 / (3178 * 313) : 48681818.0 / (3094 * 263);  /* 49.92, 59.83: the VI as libultra sets it */
    info->aspect = 4.0 / 3 * info->lines / info->cols;
    info->dot = 2;  /* most games draw 320 across */
    info->sample_rate = N64_SOUND_RATE;
    info->channels = 2;
    info->players = 4;
    info->analog = 1;
    return 0;
}

static void sys_reset(void) { n64_reset(&n64); }

/* A pad as the joybus sends it. A real stick reaches about 80 of its 127,
 * and in a corner about 69 each way. */
static void pad_of(int p, uint16_t in, const int8_t stick[2]) {
    static const uint16_t MAP[][2] = {{PAD_B, 0x8000}, {PAD_Y, 0x4000}, {PAD_L, 0x2000}, {PAD_START, 0x1000}, {PAD_SELECT, 0x0020},
        {PAD_R, 0x0010}, {PAD_C_UP, 0x0008}, {PAD_C_DOWN, 0x0004}, {PAD_C_LEFT, 0x0002}, {PAD_C_RIGHT, 0x0001}};
    uint16_t held = 0;
    for (size_t i = 0; i < sizeof MAP / sizeof MAP[0]; i++)
        if (in & MAP[i][0]) held |= MAP[i][1];
    int x = stick[0] * 80 / 127, y = -stick[1] * 80 / 127;
    if (!stick[0] && !stick[1]) {  /* off centre, the stick has set the directions' bits too: it wins */
        const int right = !!(in & PAD_RIGHT) - !!(in & PAD_LEFT), up = !!(in & PAD_UP) - !!(in & PAD_DOWN);
        if (arrows == 's' || (arrows == 'a' && !game_wants_dpad)) {
            const int far = right && up ? 69 : 80;
            x = right * far, y = up * far;
        } else {
            held |= (uint16_t)((up > 0) << 11 | (up < 0) << 10 | (right < 0) << 9 | (right > 0) << 8);
        }
    }
    n64.pad[p] = held;
    n64.stick[p][0] = (int8_t)x;
    n64.stick[p][1] = (int8_t)y;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    struct timespec until;  /* a late scaled picture shows a field later: the game does not wait for it */
    timespec_get(&until, TIME_UTC);
    until.tv_nsec += 10000000;  /* of the 16.7 or 20 ms a field has; Windows may wait 5 more */
    if (until.tv_nsec >= 1000000000) until.tv_nsec -= 1000000000, until.tv_sec++;
    for (int p = 0; p < 4; p++) pad_of(p, in->pad[p], in->stick[p]);
#ifdef __EMSCRIPTEN__
    const bool failed = n64.hle && hle_web_back() && !fast_open("");
#elif defined N64_GPU
    const bool failed = n64.hle && hle_gpu_failed(card) && hle_open(&n64, NULL, false);
#else
    const bool failed = false;
#endif
    if (failed) fprintf(stderr, "%s: the graphics card failed: accurate graphics until the game is opened again\n", APP_NAME);
    n64_run_frame(&n64);
#ifdef __EMSCRIPTEN__
    rsp_web_field();
#endif
    const unsigned lines = n64.pal ? 288 : 240;
    size_t shown = (size_t)(640 * opened) * (lines * opened);
#ifdef __EMSCRIPTEN__
    if (n64.hle) shown = 0;  /* the card has its own picture */
#elif defined N64_GPU
    if (n64.hle && hle_gpu_picture(card, rgb)) shown = 0;
#endif
    memset(rgb, 0, shown * sizeof *rgb);  /* a game of one region may set the VI up as the other's */
    unsigned width, height;
    if (n64_scaled_failed(&n64)) {
        fprintf(stderr, "%s: the graphics card failed: the console's resolution until the game is opened again\n", APP_NAME);
        n64_scale(&n64, 0);
    }
    if (n64.scaled.on && !(n64.scaled.gpu && n64.scaled.gpu->shows)) n64_scaled_picture(&n64, rgb, shown, &width, &height, &until);
    else for (unsigned y = 0; shown && y < (n64.height < lines ? n64.height : lines) * opened; y++) {
        uint32_t *row = rgb + y * 640 * opened;
        if (y % opened) memcpy(row, row - 640 * opened, 640 * opened * sizeof *row);
        else for (unsigned x = 0; x < 640 * opened; x++) row[x] = n64.picture[y / opened * 640 + x / opened];
    }
    /* the first field holds all of IPL3's 97 ms, silent: queued whole, the sound would lag */
    if (n64.sound_length / 2 > N64_SOUND_RATE / 12) n64.sound_length = N64_SOUND_RATE / 60 * 2;
    size_t take = n64.sound_length / 2 < (size_t)max ? n64.sound_length : (size_t)max * 2;
    for (size_t i = 0; i < take; i++) samples[i] = n64.sound[i] / 32768.0f;
    n64.sound_length -= take;
    memmove(n64.sound, n64.sound + take, n64.sound_length * sizeof *n64.sound);
    return (int)(take / 2);
}

static const char *sys_halted(char *buf, size_t len) { (void)buf, (void)len; return NULL; }
static int sys_state_save(const char *path) { return n64_state_save(&n64, path); }
static int sys_state_load(const char *path, char *err, size_t errlen) { return n64_state_load(&n64, path, err, errlen); }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }

static void write_save(const char *path, const uint8_t *data, size_t size, bool written) {
    if (written && !file_save(path, data, size)) fprintf(stderr, "%s: %s\n", path, strerror(errno));
}

static void sys_close(void) {
    write_save(sav_path, n64.save, n64.save_size, n64.save_written);
    write_save(pak_path, n64.pak, sizeof n64.pak, n64.pak_written);
    const vr4300_regions *misses = n64.cpu.code ? n64.cpu.code->record : NULL;
    if (misses && misses->changed && !vr4300_regions_save(misses, misses_path)) fprintf(stderr, "%s: cannot write\n", misses_path);
    n64_free(&n64);
}

/* As n64_headless --play: Start and A now and then, the stick held up */
static void sys_play(InputFrame *in, long f, unsigned seed) {
    (void)seed;
    if (f >= 200 && f % 60 < 6) in->pad[0] |= f / 60 % 2 ? PAD_START : PAD_B;
    if (f % 400 > 250) in->stick[0][1] = -112;
}

extern const SystemDetector n64_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "A"}, {PAD_Y, "B"}, {PAD_L, "Z"}, {PAD_SELECT, "L"}, {PAD_R, "R"},
    {PAD_START, "Start"}, {PAD_C_UP, "C Up"}, {PAD_C_DOWN, "C Down"}, {PAD_C_LEFT, "C Left"}, {PAD_C_RIGHT, "C Right"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 4, 100, 56, 22}, PAD_PILL(PAD_SELECT, 14, 4, 18, 5), PAD_PILL(PAD_R, 90, 4, 18, 5),
    PAD_PILL(PAD_L, 45, 4, 14, 5), PAD_CROSS(17, 26, 7), PAD_STICK(45, 45, 17, 9), PAD_ROUND(PAD_START, 45, 24, 7),
    PAD_ROUND(PAD_Y, 61, 39, 9), PAD_ROUND(PAD_B, 68, 49, 9), PAD_ROUND(PAD_C_UP, 78, 12, 7), PAD_ROUND(PAD_C_DOWN, 78, 34, 7),
    PAD_ROUND(PAD_C_LEFT, 69, 23, 7), PAD_ROUND(PAD_C_RIGHT, 87, 23, 7), {0}};
const System n64_system = {&n64_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
    sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
