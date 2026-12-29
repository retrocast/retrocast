/* The PC Engine / TurboGrafx-16 behind core/frontend/system.h: a HuCard
 * image, or a CD's .cue sheet or .chd with a System Card, the backup RAM in ROM.sav next to it, up to four pads (A = I,
 * B = II, Start = Run; Street Fighter II' gets six-button pads: Y, L, X, R =
 * III-VI) and the picture as the TV shows it, whatever the game's dot clock.
 * A recompiled game plays its embedded ROM when started without one, and
 * notes the ROM code it had to interpret in NAME.misses for the next build. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include <string.h>

#include "pce.h"
#include "recomp_rt.h"
#include "system.h"

#ifndef APP_NAME
#define APP_NAME "pce"
#endif

static const SettingOption SETTINGS[] = {
    {"region", "Region", "us=TurboGrafx-16|japan=PC Engine", "us",
     "us = a TurboGrafx-16, which US games require and Japanese ones run on\n"
     "too; japan = a PC Engine.", 0},
    {"overscan", "Overscan", "0=Off, as a TV|1=On", "0",
     "0 = what a TV showed, as Mednafen does: 352 dots wide, its lines 4-235\n"
     "(games leave leftovers in the rest); 1 = everything: 376 dots, 240 lines.", 0},
    {"system_card", NULL, NULL, "syscard3.pce",
     "The System Card that CD games start from: your own dump, a full path or a\n"
     "file beside the game or the program. The Super System Card (3.0) runs both CD-ROM\xC2\xB2 and Super CD-ROM\xC2\xB2 games.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

static Pce m;
static int japan, overscan;
static char card_name[512] = "syscard3.pce";
static uint8_t bram[sizeof m.bram];  /* as ROM.sav has it */
static char sav_path[1024], misses_path[1024];

static int sys_setting(const char *key, const char *value) {
    if (!strcmp(key, "overscan")) return settings_bool(value, &overscan);
    if (!strcmp(key, "system_card")) return strlen(value) < sizeof card_name && (strcpy(card_name, value), 1);
    if (strcmp(key, "region")) return 0;
    if (strcmp(value, "us") && strcmp(value, "japan")) return 0;
    japan = value[0] == 'j';
    return 1;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    const PceRecompProgram *p = pce_recomp_program;
    const int embedded = !path && p && p->rom;
    if (!path && !embedded) return snprintf(err, errlen, "usage: %s game.pce [--frames N] [--record FILE] [--replay FILE]", APP_NAME), 2;
    size_t size;
    char base[1024];
    int bad;
    if (embedded) {  /* saves and states: the ROM's file name next to the program */
        bad = pce_load_card(&m, p->rom, p->rom_size, p->rom_name);
        snprintf(base, sizeof base, "%s%s", file_program_dir(), p->rom_name);
        path = p->rom_name;
    } else if (disc_named(path)) {
        Disc *disc = disc_open(path, err, errlen);
        if (!disc) return 1;
        uint8_t *card = file_read_beside(card_name, path, &size);
        const int is_card = card && size > 74 && !memcmp(card + size - 74, "PC Engine CD-ROM SYSTEM", 23);  /* all of them, 1.0 to 3.0 */
        bad = is_card ? pce_load_cd(&m, card, size, disc) : (disc_close(disc), 1);
        free(card);
        if (bad)
            return snprintf(err, errlen, "CD games need a System Card: put your dump of the Super System Card (3.0) beside the game or the "
                                         "program as %s, or set system_card in retrocast.ini's [pce].", card_name), 1;
        snprintf(base, sizeof base, "%s", path);
    } else {
        uint8_t *rom = file_read(path, &size);
        if (!rom) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
        bad = pce_load_card(&m, rom, size, path);
        free(rom);
        snprintf(base, sizeof base, "%s", path);
    }
    if (bad) return snprintf(err, errlen, "%s: not a HuCard image", path), 1;
    m.japan = japan;
    m.six = m.sf2 != 0;
    if (snprintf(sav_path, sizeof sav_path, "%s.sav", base) >= (int)sizeof sav_path)
        return snprintf(err, errlen, "%s: the path is too long", path), 1;
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
    if (m.recomp_on && settings->record_misses) m.misses = calloc(pce_code_index((unsigned)(m.rom_size / 0x2000), 0), 1);
    uint8_t *sav = file_read(sav_path, &size);
    if (sav && size == sizeof m.bram) memcpy(m.bram, sav, size);
    free(sav);
    memcpy(bram, m.bram, sizeof bram);
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", m.cd.disc ? "CD-ROM\xC2\xB2" : m.sgx.enabled ? "SuperGrafx" : japan ? "PC Engine" : "TurboGrafx-16");
    if (snprintf(info->state_path, sizeof info->state_path, "%s.state.png", base) >= (int)sizeof info->state_path)
        return snprintf(err, errlen, "%s: the path is too long", path), 1;
    info->width = PCE_VIDEO_CLOCKS;
    /* 352 dots at 7.16 MHz, MAME's widest; overscan: 376, the widest game known (Shougi Shoshinsha Muyou) */
    info->cols = (overscan ? 376 : 352) * 3;
    info->lines = overscan ? 240 : 232;  /* off: Mednafen's lines 4-235, placed by sys_frame */
    info->height = PCE_HEIGHT;
    info->fps = 21477272.0 / (PCE_LINE_CLOCKS * PCE_LINES);  /* 59.83 */
    info->aspect = 2.0 / 7;  /* a 5.37 MHz dot is 8:7, as the NES's */
    info->dot = 4;
    info->block[0] = 4;  /* a 5.37 MHz dot: 4 clocks; 7.16 MHz: 3; 10.7 MHz: 2 */
    info->sample_rate = PSG_RATE;
    info->channels = 2;
    info->players = 4;
    return 0;
}

static void sys_reset(void) { pce_reset(&m); }

static uint16_t pad_bits(uint16_t in) {
    static const struct { uint16_t from, to; } map[] = {
        {PAD_A, PCE_PAD_I}, {PAD_B, PCE_PAD_II}, {PAD_SELECT, PCE_PAD_SELECT}, {PAD_START, PCE_PAD_RUN},
        {PAD_UP, PCE_PAD_UP}, {PAD_RIGHT, PCE_PAD_RIGHT}, {PAD_DOWN, PCE_PAD_DOWN}, {PAD_LEFT, PCE_PAD_LEFT},
        {PAD_Y, PCE_PAD_III}, {PAD_L, PCE_PAD_IV}, {PAD_X, PCE_PAD_V}, {PAD_R, PCE_PAD_VI},
    };
    uint16_t pad = 0;
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (in & map[i].from) pad |= map[i].to;
    return pad;
}


/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static void sys_play(InputFrame *in, long f, unsigned seed) {
    (void)seed;
    long k = f % 60;
    uint16_t pad = 0;
    if (f >= 60 && f <= 600 && k < 4) pad |= PAD_START;  /* Run */
    if (f >= 60 && k >= 30 && k < 34) pad |= PAD_A;  /* I */
    if (f > 600) pad |= PAD_RIGHT;
    in->pad[0] = pad;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    for (int i = 1; i < 4; i++) m.pads[i] = pad_bits(in->pad[i]);
    pce_frame(&m, pad_bits(in->pad[0]));
    if (overscan) {
        pce_video_copy(&m.video, rgb, PCE_VIDEO_CLOCKS, 1);
    } else {
        /* Mednafen's frame starts 5 lines above ours, so its lines 4-235 are our rows -1 to
         * 230; moved down 6 rows, the frontend's centred 232 lines (rows 5-236) are them. */
        enum { SHIFT = 6 };
        static uint32_t full[PCE_VIDEO_CLOCKS * PCE_HEIGHT];
        pce_video_copy(&m.video, full, PCE_VIDEO_CLOCKS, 1);
        for (int i = 0; i < SHIFT * PCE_VIDEO_CLOCKS; i++) rgb[i] = m.video.row[0].border;
        memcpy(rgb + SHIFT * PCE_VIDEO_CLOCKS, full, sizeof full - SHIFT * PCE_VIDEO_CLOCKS * sizeof full[0]);
    }
    static int16_t sound[2 * PCE_AUDIO_MAX];
    int n = (int)pce_take_audio(&m, sound, (unsigned)(max < PCE_AUDIO_MAX ? max : PCE_AUDIO_MAX));
    for (int i = 0; i < n * 2; i++) samples[i] = (float)sound[i] / 32768.0f;
    return n;
}

static const char *sys_halted(char *buf, size_t len) { (void)buf, (void)len; return NULL; }  /* a HuC6280 cannot jam */
static int sys_state_save(const char *path) { return pce_state_save(&m, path); }
static int sys_state_load(const char *path, char *err, size_t len) { return pce_state_load(&m, path, err, len); }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }

static void sys_close(void) {
    /* most games never write it: no file for those */
    if (memcmp(bram, m.bram, sizeof bram) && !file_save(sav_path, m.bram, sizeof m.bram))
        fprintf(stderr, "%s: %s\n", sav_path, strerror(errno));
    if (m.misses && pce_misses_save(&m, misses_path)) fprintf(stderr, "%s: cannot write\n", misses_path);
    free(m.misses);
    m.misses = NULL;
    pce_free(&m);
}

extern const SystemDetector pce_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_A, "I"}, {PAD_B, "II"}, {PAD_Y, "III"}, {PAD_L, "IV"}, {PAD_X, "V"}, {PAD_R, "VI"},
    {PAD_SELECT, "Select"}, {PAD_START, "Run"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 44, 6}, PAD_CROSS(20, 22, 9), PAD_PILL(PAD_SELECT, 40, 32, 9, 4), PAD_PILL(PAD_START, 54, 32, 9, 4),
    PAD_ROUND(PAD_Y, 62, 30, 10), PAD_ROUND(PAD_B, 75, 28, 10), PAD_ROUND(PAD_A, 88, 26, 10),
    PAD_ROUND(PAD_L, 62, 15, 10), PAD_ROUND(PAD_X, 75, 13, 10), PAD_ROUND(PAD_R, 88, 11, 10), {0}};
const System pce_system = {&pce_detector, APP_NAME, SETTINGS, sys_setting, sys_open, sys_reset, sys_frame,
                           sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, NULL, BUTTONS, PAD, sys_play};
