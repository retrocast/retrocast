/* The CPS-1 behind core/frontend/system.h: a game's zip matched to the game
 * table and loaded, the players' controls (buttons 1-3 = B, A, X; Start;
 * a coin on Select; players 3 and 4 on the boards that have them), the 384x224 picture on a 4:3 monitor, mono sound
 * (stereo on the Q-Sound board), save states, the EEPROM of the Q-Sound
 * board and Pang! 3 in GAME.eeprom next to the zip (MAME's nvram layout). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cps1.h"
#include "m68k_misses.h"
#include "system.h"

/* cpu_speed, then the loaded set's DIP switches (games.c) under a heading: built by sys_open. */
enum { MAX_DIPS = 21 };  /* the most a set has: 16 */
static SettingOption options[MAX_DIPS + 3] = {SETTING_CPU_SPEED};
static Cps1 machine;
static Cps1Rom rom;
static int loaded;
static char pending[32][64];  /* "key=value": the file's and --set's switches until a set is open */
static int n_pending;
static char misses_path[1024];  /* a recompiled game's NAME.misses, next to the program */
static char eeprom_path[1024];  /* GAME.eeprom, or "": the board has none */

static const Cps1Dip *dip_of(const char *key) {
    for (const Cps1Dip *d = loaded ? rom.game->dips : NULL; d && d->key; d++)
        if (!strcmp(key, d->key)) return d;
    return NULL;
}

static int sys_setting(const char *key, const char *value) {
    if (!strcmp(key, "cpu_speed")) return m68k_speed_parse(value, &cps1_cpu_speed);
    if (loaded) return cps1_dip_set(dip_of(key), rom.game->dip, machine.dip, value);
    /* before a set is open: kept, and taken by the set that has this switch */
    if (n_pending == 32 || !*value || snprintf(pending[n_pending], sizeof pending[0], "%s=%s", key, value) >= (int)sizeof pending[0]) return 0;
    n_pending++;
    return 1;
}

static const char *sys_choices(const char *key, char *buf, size_t size, char *why, size_t why_size) {
    (void)buf; (void)size; (void)why; (void)why_size;
    const Cps1Dip *d = dip_of(key);
    return d ? d->choices : NULL;
}

static int sys_open(const char *path, const Settings *settings, SysInfo *info, char *err, size_t errlen) {
    (void)settings;
    const Cps1RecompProgram *p = cps1_recomp_program;
    static char beside[1024];  /* a built-in game: its saves next to the program, named for it */
    if (!path && p && p->region[CPS1_R_MAIN]) {
        if (cps1_open_embedded(p, &rom, err, errlen)) return 1;
        snprintf(beside, sizeof beside, "%s%s.zip", file_program_dir(), p->game_id);
        path = beside;
    } else {
        if (!path && p)  /* built with --no-rom */
            return snprintf(err, errlen, "%s is recompiled; open its zip: drop %s.zip on the program, or give it as an argument",
                            p->game_id, p->game_id), 2;
        if (!path) return snprintf(err, errlen, "usage: retrocast game.zip"), 2;
        size_t size = 0;
        uint8_t *data = file_read(path, &size);
        if (!data) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), 1;
        int bad = cps1_open(path, data, size, &rom, err, errlen);
        free(data);
        if (bad) return 1;
    }
    const Cps1Game *g = rom.game;
    loaded = 1;
    cps1_init(&machine, &rom);
    int rows = 1;
    if (g->dips && g->dips->key) options[rows++] = (SettingOption)SETTING_CAPTION("DIP switches");
    for (const Cps1Dip *d = g->dips; d && d->key && rows <= MAX_DIPS + 1; d++)
        options[rows++] = (SettingOption){d->key, d->label, NULL, "default", "A DIP switch of this set, by MAME's name.", 1};
    options[rows] = (SettingOption){0};
    for (int i = 0; i < n_pending; i++) {
        char *eq = strchr(pending[i], '=');
        *eq = 0;
        const Cps1Dip *d = dip_of(pending[i]);  /* none: another set's switch, kept in the same section */
        if (d && !cps1_dip_set(d, g->dip, machine.dip, eq + 1))
            fprintf(stderr, "%s: ignored '%s=%s', not one of the choices: %s\n", g->id, pending[i], eq + 1, d->choices);
    }
    n_pending = 0;
#ifdef APP_NAME
    snprintf(misses_path, sizeof misses_path, "%s%s.misses", file_program_dir(), APP_NAME);
#endif
    if (machine.recomp_on && settings->record_misses) machine.misses = calloc(rom.size[CPS1_R_MAIN] / 2 + 1, 1);
    snprintf(info->name, sizeof info->name, "%s", g->title);
    snprintf(info->tag, sizeof info->tag, "%s", g->id);
    size_t n = strlen(path);
    int ext = n > 4 && !text_casecmp(path + n - 4, ".zip") ? 4 : 0;
    snprintf(info->state_path, sizeof info->state_path, "%.*s.state.png", (int)(n - (size_t)ext), path);
    eeprom_path[0] = 0;
    if (cps1_has_eeprom(g)) {  /* the settings the game keeps: read back if saved */
        snprintf(eeprom_path, sizeof eeprom_path, "%.*s.eeprom", (int)(n - (size_t)ext), path);
        size_t got = 0;
        void *saved = file_read(eeprom_path, &got);
        if (saved && got == sizeof machine.eeprom.data) memcpy(machine.eeprom.data, saved, got);
        free(saved);
    }
    int turned = g->rotate == 270;  /* a vertical monitor */
    info->width = info->cols = turned ? CPS1_HEIGHT : CPS1_WIDTH;
    info->height = info->lines = turned ? CPS1_WIDTH : CPS1_HEIGHT;
    info->fps = 8000000.0 / 512 / CPS1_LINES;  /* 59.64 */
    info->aspect = turned ? (3.0 / 4) / ((double)CPS1_HEIGHT / CPS1_WIDTH)  /* the picture fills a 4:3 monitor */
                          : (4.0 / 3) / ((double)CPS1_WIDTH / CPS1_HEIGHT);
    info->sample_rate = cps1_sample_rate(g);
    info->channels = cps1_channels(g);
    info->players = g->extra >= CPS1_EXTRA_P3 ? 4 : 2;  /* Captain Commando, Knights, Warriors of Fate: 3; Slam Masters: 4 */
    return 0;
}

static void sys_reset(void) {
    static uint8_t eeprom[sizeof machine.eeprom.data];
    uint8_t *misses = machine.misses;  /* the session's, kept */
    uint8_t switches[sizeof machine.dip];
    memcpy(switches, machine.dip, sizeof switches);
    memcpy(eeprom, machine.eeprom.data, sizeof eeprom);  /* not erased by a reset */
    cps1_init(&machine, &rom);
    memcpy(machine.dip, switches, sizeof switches);
    machine.misses = misses;
    if (*eeprom_path) memcpy(machine.eeprom.data, eeprom, sizeof eeprom);
}


/* --play (retrocast --headless): scripted input, as the system's own headless program plays */
static void sys_play(InputFrame *in, long frame, unsigned seed) {
    (void)seed;
    long k = frame % 60;
    uint16_t pad = 0;
    if (frame >= 300 && frame < 304) pad = PAD_SELECT;  /* a coin, once the game has booted */
    else if (frame >= 1300 && frame < 1304) pad = PAD_START;  /* on the title screen */
    else {
        if (frame > 1500 && k >= 20) pad |= PAD_RIGHT;
        if (frame > 1500 && k < 4) pad |= PAD_B;
    }
    in->pad[0] = pad;
}

static int sys_frame(const InputFrame *in, uint32_t *rgb, float *samples, int max) {
    static int16_t snd[CPS1_SND_BUF];
    cps1_set_input(&machine, 0, in->pad[0]);
    cps1_set_input(&machine, 1, in->pad[1]);
    cps1_set_input(&machine, 2, in->pad[2]);
    cps1_set_input(&machine, 3, in->pad[3]);
    cps1_frame(&machine);
    int w, h;
    cps1_picture(&machine, rgb, &w, &h);
    int ch = cps1_channels(rom.game), n = cps1_take_sound(&machine, snd, max * ch < CPS1_SND_BUF ? max * ch : CPS1_SND_BUF);
    for (int i = 0; i < n; i++) samples[i] = snd[i] / 32768.0f;
    return n / ch;  /* sample frames */
}

static const char *sys_halted(char *buf, size_t len) {
    if (!machine.cpu.halted) return NULL;
    snprintf(buf, len, "the 68000 stopped (a double bus fault)\nat $%06X", (unsigned)machine.cpu.pc);
    return buf;
}
static int sys_state_save(const char *path) { return cps1_state_save(&machine, path); }
static int sys_state_load(const char *path, char *err, size_t len) { return cps1_state_load(&machine, path, err, len) ? -1 : 0; }
static const char *sys_key(int key, char *buf, size_t len) { (void)key, (void)buf, (void)len; return NULL; }
static void sys_close(void) {
    if (loaded && *eeprom_path && !file_save(eeprom_path, machine.eeprom.data, sizeof machine.eeprom.data))
        fprintf(stderr, "%s: %s\n", eeprom_path, strerror(errno));
    if (machine.misses && *misses_path && m68k_misses_save(misses_path, machine.misses, rom.size[CPS1_R_MAIN] / 2))
        fprintf(stderr, "%s: cannot write\n", misses_path);
    free(machine.misses);
    machine.misses = NULL;
    if (loaded) cps1_unload(&rom), loaded = 0;
    options[1] = (SettingOption){0};  /* cpu_speed alone until the next set */
}

extern const SystemDetector cps1_detector;
static const PadButton BUTTONS[] = {PAD_DIRECTIONS, {PAD_B, "Button 1"}, {PAD_A, "Button 2"}, {PAD_X, "Button 3"}, {PAD_Y, "Button 4"},
    {PAD_L, "Button 5"}, {PAD_R, "Button 6"}, {PAD_SELECT, "Coin"}, {PAD_START, "Start"}, {0, NULL}};
static const PadShape PAD[] = {{0, 0, 0, 100, 46, 3}, PAD_STICK(20, 23, 28, 12),
    PAD_ROUND(PAD_B, 48, 17, 11), PAD_ROUND(PAD_A, 62, 15, 11), PAD_ROUND(PAD_X, 76, 15, 11),
    PAD_ROUND(PAD_Y, 48, 32, 11), PAD_ROUND(PAD_L, 62, 30, 11), PAD_ROUND(PAD_R, 76, 30, 11),
    PAD_ROUND(PAD_SELECT, 92, 10, 6), PAD_ROUND(PAD_START, 92, 28, 6), {0}};
const System cps1_system = {&cps1_detector, "cps1", options, sys_setting, sys_open, sys_reset, sys_frame,
                            sys_halted, sys_state_save, sys_state_load, sys_key, sys_close, sys_choices, BUTTONS, PAD, sys_play};
