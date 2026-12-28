/* SDL3 frontend: runs a game on one of the systems the program links
 * (system.h: retrocast every system built, a recompiled game its own one),
 * recompiled code where linked, else interpreted.
 * Usage: PROGRAM ROM [--system ID] [--frames N] [--record FILE] [--replay FILE]
 *   --headless   no window, sound or SDL: headless_main.c, with its options
 *   ROM may be left out in recompiled builds: the ROM they embed is used. Left out in retrocast
 *   (double-clicked): the start screen, Open game... (the system's file dialog) or a game dropped on it.
 *   --system ID  the system (nes, gb, md, a26) when the file's bytes do not
 *                tell it (core/detect.h)
 *   --frames N   quit after N frames (smoke tests)
 *   --record     save the input of every frame (core/input_log.h)
 *   --replay     play a recording back; live input resumes when it ends
 * Keyboard (player 1): arrows, X = A, Z = B, S = X, A = Y, Q = L, W = R,
 * Enter = Start, Right Shift = Select (each system reads the buttons its
 * pad has; other keys in the menu's Controls tab), F5 = reset, Esc = the menu (menu.h: the game pauses; resume,
 * states, reset, quit, settings; on a gamepad Select+Start, then the D-pad,
 * A, B or Start = back, L/R = tabs). F2 = save state, F4 = load state,
 * F10 = on-screen stats on/off, F11 or Alt+Enter = fullscreen on/off; other keys
 * go to the system (NES: F6 = next disk side).
 * Settings (settings.c): a recompiled game's <program>.ini next to it; retrocast's retrocast.ini, a section per
 * system ([nes], [gb], ...), next to it while portable.txt is there, else in the user's folder (settings_dir).
 * Gamepads: in the order connected, players 1-4 (3 and 4 where the game
 * has them: SysInfo.players); hot-plug works.
 * D-pad or left stick; East = A, South = B (NES layout: B left of A),
 * North = X, West = Y, shoulders = L and R, Back = Select, Start = Start. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "input_log.h"
#include "menu.h"
#include "settings.h"
#include "state_file.h"
#include "system.h"
#include "shaders.h"

#ifndef APP_NAME
#define APP_NAME "retrocast"  /* CMake sets the program's name */
#endif

enum { MAX_W = 2560, MAX_H = 1152, MAX_FRAMES = 8192, STICK_DEADZONE = 16000 };  /* MAX_FRAMES: sample frames */

static SysInfo info;
static const System *sys;

static SDL_Gamepad *gamepads[4];

/* Player 1's key for each PAD_* bit, by its index; key_<button> in the settings file, the menu's Controls tab */
static SDL_Scancode keymap[PAD_COUNT] = {
    SDL_SCANCODE_X,  SDL_SCANCODE_Z,    SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RETURN,  /* A B Select Start */
    SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,   SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_S,  SDL_SCANCODE_A,    SDL_SCANCODE_Q,      SDL_SCANCODE_W,       /* X Y L R */
    SDL_SCANCODE_I,  SDL_SCANCODE_K,    SDL_SCANCODE_J,      SDL_SCANCODE_L,       /* C up, down, left, right */
};
/* player 2's keys (key2_<button>): none until set */
static SDL_Scancode keymap2[PAD_COUNT];
/* by player: the GUID of the pad that was theirs (playerN), so it comes back there */
static char remembered[4][40];
/* and its gamepad button by position (pad_<button>), every pad's */
static SDL_GamepadButton padmap[PAD_COUNT] = {
    SDL_GAMEPAD_BUTTON_EAST,    SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_BACK,          SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
    SDL_GAMEPAD_BUTTON_NORTH,   SDL_GAMEPAD_BUTTON_WEST,      SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_INVALID,   SDL_GAMEPAD_BUTTON_INVALID,       SDL_GAMEPAD_BUTTON_INVALID,  /* C: the right stick */
};
/* a system that does not name its pad's buttons (System.buttons): all of them */
static const PadButton ALL_BUTTONS[] = {PAD_DIRECTIONS, {PAD_A, "A"}, {PAD_B, "B"}, {PAD_X, "X"}, {PAD_Y, "Y"},
    {PAD_L, "L"}, {PAD_R, "R"}, {PAD_SELECT, "Select"}, {PAD_START, "Start"}, {0, NULL}};

static uint16_t keyboard_buttons(const SDL_Scancode *map) {
    const bool *k = SDL_GetKeyboardState(NULL);
    const int alt = (SDL_GetModState() & SDL_KMOD_ALT) != 0;
    uint16_t b = 0;
    for (int i = 0; i < PAD_COUNT; i++)
        if (map[i] && k[map[i]] && !(alt && map[i] == SDL_SCANCODE_RETURN)) b |= (uint16_t)(1 << i);  /* Alt+Enter: fullscreen */
    return b;
}

/* A setting from the file: a button's key (key_<button>), else the system's. */
static int setting(const char *key, const char *value) {
    char name[32];
    if (!strncmp(key, "player", 6) && key[6] >= '1' && key[6] <= '4' && !key[7]) {
        SDL_strlcpy(remembered[key[6] - '1'], value, sizeof remembered[0]);
        return 1;
    }
    for (const PadButton *b = sys->buttons ? sys->buttons : ALL_BUTTONS; b->label; b++) {
        menu_pad_setting(b, name, sizeof name);
        if (!strcmp(key, name)) {
            SDL_GamepadButton p = menu_pad_from_name(value);
            if (p == SDL_GAMEPAD_BUTTON_INVALID && SDL_strcasecmp(value, "none")) return 0;
            padmap[SDL_MostSignificantBitIndex32(b->bit)] = p;
            return 1;
        }
        menu_setting_name("key2_", b, name, sizeof name);
        if (!strcmp(key, name)) {
            SDL_Scancode s = SDL_GetScancodeFromName(value);
            if (s == SDL_SCANCODE_UNKNOWN) return 0;
            keymap2[SDL_MostSignificantBitIndex32(b->bit)] = s;
            return 1;
        }
        menu_key_setting(b, name, sizeof name);
        if (strcmp(key, name)) continue;
        SDL_Scancode s = SDL_GetScancodeFromName(value);
        if (s == SDL_SCANCODE_UNKNOWN) return 0;
        keymap[SDL_MostSignificantBitIndex32(b->bit)] = s;
        return 1;
    }
    return sys->setting(key, value);
}

static uint16_t gamepad_buttons(SDL_Gamepad *g) {
    if (!g) return 0;
    uint16_t b = 0;
    for (int i = 0; i < PAD_COUNT; i++)
        if (menu_pad_held(g, padmap[i])) b |= (uint16_t)(1 << i);
    int x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);
    int y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
    if (x < -STICK_DEADZONE) b |= PAD_LEFT;
    if (x > STICK_DEADZONE) b |= PAD_RIGHT;
    if (y < -STICK_DEADZONE) b |= PAD_UP;
    if (y > STICK_DEADZONE) b |= PAD_DOWN;
    x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX);
    y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY);
    if (x < -STICK_DEADZONE) b |= PAD_C_LEFT;
    if (x > STICK_DEADZONE) b |= PAD_C_RIGHT;
    if (y < -STICK_DEADZONE) b |= PAD_C_UP;
    if (y > STICK_DEADZONE) b |= PAD_C_DOWN;
    return b;
}

/* A pad's left stick, -127..127 a way, 0 inside a small dead zone (a
 * centred stick drifts a little): x, y in the low and the next byte. */
static unsigned gamepad_stick(SDL_Gamepad *g) {
    unsigned out = 0;
    for (int a = 0; g && a < 2; a++) {
        int v = SDL_GetGamepadAxis(g, a ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_LEFTX) / 256;
        v = SDL_abs(v) < 12 ? 0 : SDL_clamp(v, -127, 127);
        out |= (unsigned)(uint8_t)(int8_t)v << (a * 8);
    }
    return out;
}

static void gamepad_event(const SDL_Event *e) {
    if (e->type == SDL_EVENT_GAMEPAD_ADDED) {
        for (int i = 0; i < 4; i++)
            if (gamepads[i] && SDL_GetGamepadID(gamepads[i]) == e->gdevice.which) return;
        /* the player it was last (playerN), when free; else the first free one */
        char guid[40];
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(e->gdevice.which), guid, sizeof guid);
        int at = -1;
        for (int i = 0; i < 4 && at < 0; i++)
            if (!gamepads[i] && !strcmp(remembered[i], guid)) at = i;
        for (int i = 0; i < 4 && at < 0; i++)
            if (!gamepads[i]) at = i;
        if (at < 0) return;
        gamepads[at] = SDL_OpenGamepad(e->gdevice.which);
        if (gamepads[at]) SDL_Log("player %d: %s", at + 1, SDL_GetGamepadName(gamepads[at]));
    } else if (e->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int i = 0; i < 4; i++) {
            if (gamepads[i] && SDL_GetGamepadID(gamepads[i]) == e->gdevice.which) {
                SDL_Log("player %d: gamepad disconnected", i + 1);
                SDL_CloseGamepad(gamepads[i]);
                gamepads[i] = NULL;
            }
        }
    }
}

/* Draw the picture's visible columns and lines (info.cols x info.lines,
 * centred in the frame buffer), `width` units wide (the columns times the
 * pixel aspect: NES 256 square pixels, 293 for 8:7, 355 for PAL), scaled
 * into the output. Integer scaling applies to the
 * lines; with 8:7 pixels the width follows (the pixel-art scale mode keeps
 * the uneven columns sharp). banner: NULL-terminated lines of text (the
 * on-screen stats, a message, a halt) drawn over the picture (menu_lines).
 * The caller presents it (the menu goes over it first). */
static void present(SDL_Renderer *ren, SDL_Texture *pic, int scale, int shader, const int grid[4], int width, int cols,
                    int lines, const char *const *banner) {
    int W, H;
    SDL_GetCurrentRenderOutputSize(ren, &W, &H);
    float cw = (float)width, ch = (float)lines;  /* the picture, in units */
    float sx = W / cw, sy = H / ch;
    if (scale != SCALE_STRETCH) {
        sx = sy = SDL_min(sx, sy);
        if (scale == SCALE_INTEGER && sx >= 1) sx = sy = SDL_floorf(sx);
    }
    SDL_FRect picture = {SDL_floorf((W - cw * sx) / 2), SDL_floorf((H - ch * sy) / 2), cw * sx, ch * sy};
    SDL_FRect src = {(info.width - cols) / 2.0f, (info.height - lines) / 2.0f, (float)cols, (float)lines};
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    shaders_draw(ren, shader, pic, &src, &picture, grid);
    if (banner) menu_lines(ren, &picture, banner);
}

/* The emulator runs on its own thread, paced to the game's frame rate and
 * feeding the audio. The main thread only handles the window, events and
 * input: when Windows holds it (a gamepad being plugged in) the picture stops
 * for a moment but the game and its sound go on; while the window is dragged,
 * poll_event() keeps drawing. */
typedef struct {
    SDL_Mutex *lock;          /* the system, fb, fb_new, halt */
    uint32_t fb[MAX_W * MAX_H];
    int fb_new;
    char halt[256];           /* why the game stopped (System.halted), or "" */
    SDL_AtomicInt pads, pads34, reset, quit, done, paused, replaying;
    SDL_AtomicInt sticks, sticks34;  /* InputFrame.stick: x, y bytes of player 1, 2 (3, 4) */  /* pads: player 1 | player 2 << 16; pads34: players 3 and 4 */
    SDL_AudioStream *audio;
    double fps;
    long max_frames;
    InputLog *replay;
    FILE *record;
    char changed[16][INPUT_SETTING_MAX];  /* live settings the menu changed since the last frame, for the recording */
    int n_changed;
} Emu;

static int emu_thread(void *arg) {
    Emu *u = arg;
    static float samples[MAX_FRAMES * 2];  /* interleaved when stereo */
    const double frame_ns = 1e9 / u->fps;
    uint64_t next = SDL_GetTicksNS();
    for (long frame = 0; !SDL_GetAtomicInt(&u->quit) && (u->max_frames <= 0 || frame < u->max_frames); frame++) {
        if (SDL_GetAtomicInt(&u->paused)) {  /* the menu is open: no frame, and the pace starts again after */
            SDL_Delay(5);
            next = SDL_GetTicksNS();
            frame--;
            continue;
        }
        InputFrame in;
        int reset = SDL_SetAtomicInt(&u->reset, 0);
        SDL_SetAtomicInt(&u->replaying, frame + 1 < u->replay->count);  /* the menu refuses live settings until the last frame */
        if (frame < u->replay->count) {
            in = u->replay->frames[frame];
        } else {
            int pads = SDL_GetAtomicInt(&u->pads);
            int pads34 = SDL_GetAtomicInt(&u->pads34);
            in.pad[0] = (uint16_t)pads, in.pad[1] = (uint16_t)((unsigned)pads >> 16);
            in.pad[2] = (uint16_t)pads34, in.pad[3] = (uint16_t)((unsigned)pads34 >> 16);
            const unsigned s12 = (unsigned)SDL_GetAtomicInt(&u->sticks), s34 = (unsigned)SDL_GetAtomicInt(&u->sticks34);
            for (int p = 0; p < 4; p++)
                for (int a = 0; a < 2; a++) in.stick[p][a] = (int8_t)((p < 2 ? s12 : s34) >> ((p % 2) * 16 + a * 8));
            in.flags = reset ? INPUT_RESET : 0;
        }
        SDL_LockMutex(u->lock);
        /* live setting changes before this frame: a replay's, then the menu's (already applied) */
        const char *changes[16 + 64];
        int n = 0;
        if (frame < u->replay->count) {
            input_log_settings(u->replay, frame, sys->setting);
            for (long i = 0; i < u->replay->n_settings && n < 64; i++)
                if (u->replay->settings[i].frame == frame) changes[n++] = u->replay->settings[i].text;
        }
        for (int i = 0; i < u->n_changed; i++) changes[n++] = u->changed[i];
        if (u->record) input_log_write_settings(u->record, in, info.players, info.analog, changes, n);
        u->n_changed = 0;
        if (in.flags & INPUT_RESET) sys->reset();
        int ns = sys->frame(&in, u->fb, samples, MAX_FRAMES);  /* sample frames */
        u->fb_new = 1;
        char halt[256];
        const char *h = sys->halted(halt, sizeof halt);
        SDL_strlcpy(u->halt, h ? h : "", sizeof u->halt);
        SDL_UnlockMutex(u->lock);

        if (u->audio) {
            const int frame_bytes = info.channels * (int)sizeof(float);
            SDL_PutAudioStreamData(u->audio, samples, ns * frame_bytes);
            const float target = 3.0f * info.sample_rate / (float)u->fps;
            float queued = (float)SDL_GetAudioStreamQueued(u->audio) / (float)frame_bytes;
            float ratio = 1.0f + 0.005f * (queued - target) / target;
            SDL_SetAudioStreamFrequencyRatio(u->audio, ratio < 0.995f ? 0.995f : ratio > 1.005f ? 1.005f : ratio);
        }
        next += (uint64_t)frame_ns;  /* pace to the game's rate regardless of monitor rate */
        uint64_t now = SDL_GetTicksNS();
        if (next > now) SDL_DelayPrecise(next - now);
        else {  /* fell behind: don't try to catch up */
            if (now - next > 3 * (uint64_t)frame_ns)  /* the audio queue ran dry */
                SDL_Log("frame %ld: %.0f ms late", frame, (now - next) / 1e6);
            next = now;
        }
    }
    SDL_SetAtomicInt(&u->done, 1);
    return 0;
}

/* What the window shows: a game with the menu over it, or (emu NULL) the menu alone. */
typedef struct {
    SDL_Renderer *ren;
    Menu *menu;
    Emu *emu;  /* from here on, the game's only */
    SDL_Window *win;
    SDL_Texture *tex;
    const Settings *cfg;
    const char *heading, *gpu;
    int width, cols, lines;
    uint64_t message_until;  /* a short message in the title bar and over the picture */
    char message[160];
    char stats[64];  /* the on-screen stats: the last second's frames, speed and slowest frame */
    uint64_t second_start, last_frame, slowest;
    int frames_in_second;
    PixelGrid grid;
    bool drawn;  /* the menu is on the screen as it is: draw again after an event only */
} Screen;

/* Draw it and present it; 0 when there was nothing new to draw. */
static int draw(Screen *s) {
    SDL_Renderer *ren = s->ren;
    if (!s->emu) {
        if (s->drawn) return 0;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        menu_draw(s->menu, ren);
        s->drawn = SDL_RenderPresent(ren);
        return 1;
    }
    if (s->message_until && SDL_GetTicks() > s->message_until) {
        SDL_SetWindowTitle(s->win, s->heading);
        s->message_until = 0;
        s->drawn = false;
    }
    static uint32_t fb[MAX_W * MAX_H];
    SDL_LockMutex(s->emu->lock);
    const int fresh = s->emu->fb_new;
    char halt[256];
    SDL_strlcpy(halt, s->emu->halt, sizeof halt);
    if (fresh) SDL_memcpy(fb, s->emu->fb, (size_t)info.width * info.height * sizeof fb[0]), s->emu->fb_new = 0;
    SDL_UnlockMutex(s->emu->lock);
    if (!fresh && (!s->menu->open || s->drawn)) return 0;
    if (fresh) {  /* the stats, once a second */
        const uint64_t now = SDL_GetTicksNS();
        if (s->last_frame) s->slowest = SDL_max(s->slowest, now - s->last_frame);
        s->last_frame = now, s->frames_in_second++;
        if (now - s->second_start >= SDL_NS_PER_SECOND) {
            const double fps = s->frames_in_second * 1e9 / (double)(now - s->second_start);
            SDL_snprintf(s->stats, sizeof s->stats, "%.1f fps %d%% %.0f ms", fps, (int)(fps * 100 / info.fps + 0.5), s->slowest / 1e6);
            s->second_start = now, s->frames_in_second = 0, s->slowest = 0;
        }
    }
    const char *banner[10] = {NULL};  /* the stats, a message, the halt message: a line each */
    int n = 0;
    if (s->cfg->osd) banner[n++] = s->stats[0] ? s->stats : "...", banner[n++] = s->gpu;
    if (s->message_until) banner[n++] = s->message;
    char *p = halt;
    for (; *p && n < 9; n++) {
        banner[n] = p;
        char *nl = SDL_strchr(p, '\n');
        if (!nl) break;
        *nl = 0, p = nl + 1;
    }
    if (fresh) SDL_UpdateTexture(s->tex, NULL, fb, info.width * sizeof fb[0]);
    if (fresh && s->cfg->shader && (info.block[0] > 1 || info.block[1] > 1))  /* the game's pixel size for the shader */
        pixel_grid_follow(&s->grid, fb, info.width, (info.width - s->cols) / 2, (info.height - s->lines) / 2, s->cols, s->lines, info.block);
    present(ren, s->tex, s->cfg->scale, s->cfg->shader, s->grid.grid, s->width, s->cols, s->lines, n || halt[0] ? banner : NULL);
    if (s->menu->open) menu_draw(s->menu, ren);
    s->drawn = SDL_RenderPresent(ren);
    return 1;
}

/* SDL_PollEvent does not return while the window is dragged or resized on
 * Windows (resized on macOS): SDL sends this event on a timer instead, for
 * the program to draw in. */
static bool draw_live(void *screen, SDL_Event *e) {
    if (e->type == SDL_EVENT_WINDOW_EXPOSED && e->window.data1) ((Screen *)screen)->drawn = false, draw(screen);
    return true;
}
static bool poll_event(SDL_Event *e, Screen *s) {
    SDL_AddEventWatch(draw_live, s);
    const bool got = SDL_PollEvent(e);
    SDL_RemoveEventWatch(draw_live, s);
    /* anything may change the menu, but for what a pad sends all the time: a stick at rest, its sensors, the end of an update */
    const bool idle = got && ((e->type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && e->type <= SDL_EVENT_JOYSTICK_UPDATE_COMPLETE) ||
                              (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e->gaxis.value <= MENU_TRIGGER_HELD) ||
                              e->type == SDL_EVENT_GAMEPAD_SENSOR_UPDATE || e->type == SDL_EVENT_GAMEPAD_UPDATE_COMPLETE);
    if (got && !idle) s->drawn = false;
    return got;
}

/* A start-up error: logged, and shown in a box (the program has no console
 * when started from a file manager). Returns the exit code. */
static int fail(const char *fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    SDL_Log("%s", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, APP_NAME, msg, NULL);
    return 1;
}

/* The system to run: --system, the only one linked, or the one the file's
 * bytes name (core/detect.h). NULL with a message in err; when the bytes did not tell, the systems it could be
 * in cands (the ones tied at the best score, else every one; system_list's indices) and how many in *ncands. */
static const System *pick_system(const char *rom_path, const char *wanted, char *err, size_t errlen, int *cands, int *ncands) {
    *ncands = 0;
    int n = 0;
    while (system_list[n]) n++;
    if (wanted) {
        for (int i = 0; i < n; i++)
            if (!strcmp(wanted, system_list[i]->detector->id) || !strcmp(wanted, system_list[i]->app))
                return system_list[i];
        SDL_snprintf(err, errlen, "--system %s: not one of", wanted);
        for (int i = 0; i < n; i++) SDL_strlcat(err, i ? ", " : " ", errlen), SDL_strlcat(err, system_list[i]->detector->id, errlen);
        return NULL;
    }
    if (n == 1) return system_list[0];
    if (!rom_path) return SDL_snprintf(err, errlen, "usage: %s ROM [--system ID] [--frames N] [--record FILE] [--replay FILE]", APP_NAME), NULL;
    size_t size;
    void *data = SDL_LoadFile(rom_path, &size);
    if (!data) return SDL_snprintf(err, errlen, "%s: %s", rom_path, SDL_GetError()), NULL;
    const SystemDetector *dets[SYSTEMS_MAX];
    for (int i = 0; i < n && i < SYSTEMS_MAX; i++) dets[i] = system_list[i]->detector;
    int k = detect_system(dets, n < SYSTEMS_MAX ? n : SYSTEMS_MAX, data, size, rom_path, err, errlen);
    if (k < 0) {
        int scores[SYSTEMS_MAX], top = 0;
        detect_scores(dets, n < SYSTEMS_MAX ? n : SYSTEMS_MAX, data, size, rom_path, scores);
        for (int i = 0; i < n && i < SYSTEMS_MAX; i++) top = SDL_max(top, scores[i]);
        for (int i = 0; i < n && i < SYSTEMS_MAX; i++)
            if (top >= DETECT_MIN && scores[i] == top) cands[(*ncands)++] = i;
        if (*ncands < 2)  /* nothing fits: any of them */
            for (*ncands = 0; *ncands < n && *ncands < SYSTEMS_MAX; (*ncands)++) cands[*ncands] = *ncands;
    }
    SDL_free(data);
    if (k < 0) return NULL;
    SDL_Log("%s: %s (--system %s)", rom_path, system_list[k]->detector->name, system_list[k]->detector->id);
    return system_list[k];
}

/* A gamepad button as the menu's key (0: none). Closed, Select+Start opens
 * it; open: the D-pad moves, A changes or does, B or Start goes back, L and R
 * switch tabs. A and B as the pad labels them (Xbox: A South; Nintendo: A
 * East; PlayStation: Cross, Circle); a pad SDL does not know: South, East. */
static SDL_Keycode pad_menu_key(const SDL_GamepadButtonEvent *b, int open) {
    SDL_Gamepad *g = SDL_GetGamepadFromID(b->which);
    if (!open)
        return g && ((b->button == SDL_GAMEPAD_BUTTON_START && SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_BACK)) ||
                     (b->button == SDL_GAMEPAD_BUTTON_BACK && SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_START)))
                   ? SDLK_ESCAPE : 0;
    switch (g ? SDL_GetGamepadButtonLabel(g, (SDL_GamepadButton)b->button) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return SDLK_RETURN;
    case SDL_GAMEPAD_BUTTON_LABEL_B: case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return SDLK_ESCAPE;
    default: break;
    }
    switch (b->button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return SDLK_UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return SDLK_DOWN;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return SDLK_LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return SDLK_RIGHT;
    case SDL_GAMEPAD_BUTTON_SOUTH: return SDLK_RETURN;
    case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_START: return SDLK_ESCAPE;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return SDLK_Q;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return SDLK_E;
    default: return 0;
    }
}

/* Save or load the state (F2, F4, the menu): what happened, in text. */
static const char *state(Emu *u, int load, char *text, size_t size) {
    char err[128];
    const char *msg = text;
    SDL_LockMutex(u->lock);
    state_file_picture(u->fb, info.width, info.height, info.cols, info.lines, info.dot);  /* the frame just made */
    if (!load) msg = sys->state_save(info.state_path) == 0 ? "state saved" : "could not save state";
    else if (sys->state_load(info.state_path, err, sizeof err) == 0) msg = "state loaded";
    else SDL_snprintf(text, size, "no state loaded (%s)", err);
    SDL_UnlockMutex(u->lock);
    return msg;
}

/* The title bar's and taskbar's icon (core/frontend/icon, embedded by CMakeLists.txt). */
static void set_icon(SDL_Window *win) {
    extern const unsigned char window_icon[];
    extern const unsigned window_icon_size;
    SDL_Surface *icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(window_icon, window_icon_size), true);
    if (icon) {
        SDL_SetWindowIcon(win, icon);
        SDL_DestroySurface(icon);
    }
}

/* The mouse wheel in the menu: a row up or down (Up, Down), or 0 (sideways, or less than a notch); the way the
 * system scrolls (natural scrolling stays natural). */
static SDL_Keycode wheel_key(const SDL_MouseWheelEvent *w) { return w->integer_y > 0 ? SDLK_UP : w->integer_y < 0 ? SDLK_DOWN : 0; }

/* The file dialog's answer: 1 a game in picked, 2 none (cancelled or no dialog). Its thread or ours sets it. */
static SDL_AtomicInt pick_state;
static char picked[1024];
static void on_pick(void *user, const char *const *files, int filter) {
    (void)user, (void)filter;
    if (files && files[0]) SDL_strlcpy(picked, files[0], sizeof picked);
    else if (!files) SDL_Log("file dialog: %s", SDL_GetError());
    SDL_SetAtomicInt(&pick_state, files && files[0] ? 1 : 2);
}

/* Open game...: the system's file dialog over win, its Games filter the systems' extensions; on_pick answers. */
static void open_dialog(SDL_Window *win) {
    static char exts[256];  /* "nes;fds;gb;...", made once */
    static int made;
    for (int i = 0; !made && system_list[i]; i++) {
        char list[64];
        SDL_snprintf(list, sizeof list, "%s%s", system_list[i]->detector->exts,
                     !strcmp(system_list[i]->detector->id, "sms") ? " .gg" : "");  /* the Game Gear: a mode of the Master System's */
        char *save;
        for (char *e = SDL_strtok_r(list, " .", &save); e; e = SDL_strtok_r(NULL, " .", &save)) {
            char token[16], have[260];  /* each once: CPS-1, CPS-2 and Neo Geo are all .zip */
            SDL_snprintf(token, sizeof token, ";%s;", e);
            SDL_snprintf(have, sizeof have, ";%s;", exts);
            if (!SDL_strstr(have, token)) SDL_snprintf(exts + strlen(exts), sizeof exts - strlen(exts), "%s%s", exts[0] ? ";" : "", e);
        }
    }
    made = 1;
    static const SDL_DialogFileFilter filters[] = {{"Games", exts}, {"All files", "*"}};
    SDL_SetAtomicInt(&pick_state, 0);
    SDL_ShowOpenFileDialog(on_pick, NULL, win, filters, 2, NULL, false);
}

/* Which system a game is, when its bytes do not tell: the menu, in the window, with the systems it could be and Cancel.
 * The one picked (system_list's index), or -1. */
static int ask_system(SDL_Renderer *ren, const char *path, const int *cands, int n) {
    const char *names[SYSTEMS_MAX];
    for (int i = 0; i < n; i++) names[i] = system_list[cands[i]]->detector->name;
    const char *base = SDL_strrchr(path, '/'), *bs = SDL_strrchr(path, '\\');
    if (bs && (!base || bs > base)) base = bs;
    char heading[300];
    SDL_snprintf(heading, sizeof heading, "%s", base ? base + 1 : path);
    Menu m = {.heading = heading, .choices = names, .nchoices = n};
    menu_show(&m);
    Screen screen = {.ren = ren, .menu = &m};
    for (;;) {
        SDL_Event e;
        while (poll_event(&e, &screen)) {
            SDL_ConvertEventToRenderCoordinates(ren, &e);
            if (e.type == SDL_EVENT_QUIT) return SDL_PushEvent(&e), -1;  /* the window closed: the caller quits too */
            if (e.type == SDL_EVENT_MOUSE_MOTION) menu_click(&m, e.motion.x, e.motion.y, 0);
            const SDL_Keycode code = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT
                                         ? menu_click(&m, e.button.x, e.button.y, 1)
                                   : e.type == SDL_EVENT_MOUSE_WHEEL ? wheel_key(&e.wheel)
                                   : e.type == SDL_EVENT_KEY_DOWN ? e.key.key
                                   : e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? pad_menu_key(&e.gbutton, 1) : 0;
            if (code == SDLK_ESCAPE) return -1;  /* as Cancel */
            if (code && menu_key(&m, code) == MENU_PICK) return m.picked < 0 ? -1 : cands[m.picked];
        }
        if (!draw(&screen)) SDL_Delay(10);
    }
}

/* Where retrocast keeps retrocast.ini and recent.txt, with its separator at the end: beside the program when
 * portable.txt is there (the release ships it) and the folder can be written, else the user's folder for programs'
 * files (%APPDATA%/retrocast, ~/Library/Application Support/retrocast, ~/.local/share/retrocast). */
static const char *settings_dir(void) {
    static char dir[1024];
    if (dir[0]) return dir;
    const char *base = SDL_GetBasePath();
    char probe[1100];
    SDL_snprintf(probe, sizeof probe, "%sportable.txt", base ? base : "");
    if (base && SDL_GetPathInfo(probe, NULL)) {
        SDL_snprintf(probe, sizeof probe, "%sretrocast.probe", base);  /* can it be written (not Program Files)? */
        SDL_IOStream *io = SDL_IOFromFile(probe, "w");
        if (io) {
            SDL_CloseIO(io), SDL_RemovePath(probe);
            return SDL_strlcpy(dir, base, sizeof dir), dir;
        }
    }
    char *pref = SDL_GetPrefPath("", "retrocast");
    SDL_strlcpy(dir, pref ? pref : base ? base : "", sizeof dir);
    SDL_free(pref);
    return dir;
}

/* retrocast.ini (path) when there is none yet, from the per-system files earlier versions kept beside the program
 * (nes.ini, gb.ini, ...), so no setting is lost: each frontend setting the value most of them had, into
 * [retrocast]; each file's own settings and keys, and the frontend values it had otherwise, into its section.
 * Those files are left as they are. */
static void settings_move(const char *path) {
    if (SDL_GetPathInfo(path, NULL)) return;
    char old[SYSTEMS_MAX][1100];
    const System *from[SYSTEMS_MAX];
    int n = 0;
    for (int i = 0; system_list[i] && n < SYSTEMS_MAX; i++) {
        SDL_snprintf(old[n], sizeof old[n], "%s%s.ini", SDL_GetBasePath(), system_list[i]->app);
        if (SDL_GetPathInfo(old[n], NULL)) from[n++] = system_list[i];
    }
    for (const SettingOption *o = settings_options; n && o->key; o++) {
        char values[SYSTEMS_MAX][MENU_VALUE];
        int best = 0, most = 0;
        for (int i = 0; i < n; i++) settings_value(old[i], NULL, from[i]->settings, o->key, values[i], sizeof values[i]);
        for (int i = 0; i < n; i++) {  /* the most common; a tie: the first of them */
            int count = 0;
            for (int j = 0; j < n; j++) count += !strcmp(values[i], values[j]);
            if (count > most) best = i, most = count;
        }
        settings_set(path, SETTINGS_GLOBAL, NULL, o->key, values[best]);
    }
    for (int i = 0; i < n; i++) settings_import(path, from[i]->app, from[i]->settings, old[i]);
}

/* The recent games (recent.txt beside retrocast.ini: a path a line, the last played first), up to RECENT. */
enum { RECENT = 8 };
static char recent[RECENT][1024];
static int recent_load(void) {
    char path[1100];
    SDL_snprintf(path, sizeof path, "%srecent.txt", settings_dir());
    char *text = SDL_LoadFile(path, NULL), *save = NULL;
    int n = 0;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &save) : NULL; line && n < RECENT; line = SDL_strtok_r(NULL, "\r\n", &save))
        SDL_strlcpy(recent[n++], line, sizeof recent[0]);
    SDL_free(text);
    return n;
}
/* game first, once; as a full path (the command line's may be relative to a folder it will not be run from again) */
static void recent_add(const char *game) {
    char list[RECENT][1024];
    int n = recent_load(), k = 0;
#ifdef _WIN32
    if (!_fullpath(list[k], game, sizeof list[0])) return;
#else
    if (!realpath(game, list[k])) return;  /* list[k]: 1024 >= PATH_MAX on the systems built for */
#endif
    game = list[k++];
    for (int i = 0; i < n && k < RECENT; i++)
#ifdef _WIN32
        if (SDL_strcasecmp(recent[i], game))  /* Windows' paths: any case ("c:\" and "C:\" one folder) */
#else
        if (SDL_strcmp(recent[i], game))
#endif
            SDL_strlcpy(list[k++], recent[i], sizeof list[0]);
    char path[1100];
    SDL_snprintf(path, sizeof path, "%srecent.txt", settings_dir());
    SDL_IOStream *out = SDL_IOFromFile(path, "w");
    for (int i = 0; out && i < k; i++) SDL_IOprintf(out, "%s\n", list[i]);
    if (out) SDL_CloseIO(out);
}

/* Started without a game (several systems linked: double-clicked), or a game that failed: the menu's Open game...,
 * the recent games and Quit on an empty window, by keyboard, gamepad or mouse; a game dropped on the window opens
 * too. The game, or NULL to quit. */
static const char *start_screen(SDL_Window *win, SDL_Renderer *ren) {
    const char *names[RECENT];  /* the recent games by their file's name */
    const int nrecent = recent_load();
    for (int i = 0; i < nrecent; i++) {
        const char *slash = SDL_strrchr(recent[i], '/'), *bs = SDL_strrchr(recent[i], '\\');
        if (bs && (!slash || bs > slash)) slash = bs;
        names[i] = slash ? slash + 1 : recent[i];
    }
    static char ini[1100];  /* Settings: [retrocast], after the old files moved in (else a first change would skip them) */
    SDL_snprintf(ini, sizeof ini, "%sretrocast.ini", settings_dir());
    settings_move(ini);
    Menu m = {.heading = "retrocast", .start = 1, .recent = names, .nrecent = nrecent, .ini = ini, .section = SETTINGS_GLOBAL};
    SDL_SetWindowTitle(win, "retrocast");
    menu_show(&m);
    SDL_Event added[8];  /* the pads plugged in: given back to the game's loop, which assigns them */
    int nadded = 0, dialog = 0;
    const char *game = NULL;
    SDL_SetRenderVSync(ren, 1);
    Screen screen = {.ren = ren, .menu = &m};
    while (!game) {
        SDL_Event e;
        while (poll_event(&e, &screen)) {
            SDL_ConvertEventToRenderCoordinates(ren, &e);
            if (e.type == SDL_EVENT_QUIT) return NULL;
            if (e.type == SDL_EVENT_GAMEPAD_ADDED && nadded < 8) SDL_OpenGamepad(e.gdevice.which), added[nadded++] = e;
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) SDL_strlcpy(picked, e.drop.data, sizeof picked), game = picked;
            if (dialog) continue;  /* one at a time */
            if (e.type == SDL_EVENT_MOUSE_MOTION) menu_click(&m, e.motion.x, e.motion.y, 0);  /* the row under it lit */
            const SDL_Keycode code = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT
                                         ? menu_click(&m, e.button.x, e.button.y, 1)
                                   : e.type == SDL_EVENT_MOUSE_WHEEL ? wheel_key(&e.wheel)
                                   : e.type == SDL_EVENT_KEY_DOWN ? e.key.key
                                   : e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? pad_menu_key(&e.gbutton, 1) : 0;
            const MenuAction act = code && code != SDLK_ESCAPE ? menu_key(&m, code) : MENU_NONE;  /* Esc: nothing to go back to */
            if (act == MENU_QUIT) return NULL;
            if (act == MENU_PICK) SDL_strlcpy(picked, recent[m.picked], sizeof picked), game = picked;
            int on;  /* the others take effect with the game */
            if (act == MENU_SET && !SDL_strcmp(m.changed->key, "fullscreen") && settings_bool(m.changed_value, &on))
                SDL_SetWindowFullscreen(win, on);
            if (act == MENU_OPEN) {
                dialog = 1, m.status[0] = 0;
                open_dialog(win);
            }
        }
        if (dialog && SDL_GetAtomicInt(&pick_state) == 1) game = picked;
        if (dialog && SDL_GetAtomicInt(&pick_state) == 2) dialog = 0;
        if (!draw(&screen)) SDL_Delay(10);
    }
    for (int i = 0; i < nadded; i++) SDL_PushEvent(&added[i]);
    return game;
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--headless")) return headless_main(argc, argv);
    const char *rom_path = NULL; /* the first argument that isn't an option or its value, before or after them */
    long max_frames = 0;
    const char *record = NULL, *replay = NULL, *wanted = NULL;
    for (int i = 1; i < argc; i++) {
        int value = i + 1 < argc;
        if (value && !strcmp(argv[i], "--frames")) max_frames = atol(argv[++i]);
        else if (value && !strcmp(argv[i], "--record")) record = argv[++i];
        else if (value && !strcmp(argv[i], "--replay")) replay = argv[++i];
        else if (value && !strcmp(argv[i], "--system")) wanted = argv[++i];
        else if (!rom_path && argv[i][0] != '-') rom_path = argv[i];
    }
    char err[1024], ini_path[1024];
    Settings cfg;
    SDL_Window *win = NULL;  /* the start screen's, kept for the game, and from game to game */
    SDL_Renderer *ren = NULL;
    char driver[16] = "auto";  /* the gpu_driver ren was made with */
    const int several = system_list[0] && system_list[1];  /* retrocast: games can be opened from the window */
    int start = !rom_path && !wanted && several;  /* no game: the start screen; a game that fails goes back to it */
    static char next[1024];  /* the game to open next: dropped on the window, or Open game... in the menu */
    static char current[1024];  /* the open game's path, which the system may keep: no other buffer reuses it */
    SDL_Scancode keys0[PAD_COUNT], keys20[PAD_COUNT];  /* the keys and pad buttons before any settings file: each game starts from them */
    SDL_GamepadButton pads0[PAD_COUNT];
    SDL_memcpy(keys0, keymap, sizeof keys0), SDL_memcpy(keys20, keymap2, sizeof keys20), SDL_memcpy(pads0, padmap, sizeof pads0);
next_game:
    for (;;) {
        if (start && !rom_path) {
            if (!win) {
                /* no game's settings yet: [retrocast]'s */
                SDL_snprintf(ini_path, sizeof ini_path, "%sretrocast.ini", settings_dir());
                settings_value(ini_path, SETTINGS_GLOBAL, NULL, "gpu_driver", driver, sizeof driver);
                if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD) ||
                    !(win = SDL_CreateWindow("retrocast", 960, 720, SDL_WINDOW_RESIZABLE)) || !(ren = shaders_renderer(win, driver)))
                    return fail("window: %s", SDL_GetError());
                set_icon(win);
            }
            if (!(rom_path = start_screen(win, ren))) return 0;
        }
        /* a game that does not open: why, then the start screen again; from the command line, quit */
        int opened = 1;
        if (rom_path && rom_path != current) SDL_strlcpy(current, rom_path, sizeof current), rom_path = current;
        int cands[SYSTEMS_MAX], ncands;
        sys = system_hardware_mode(pick_system(rom_path, wanted, err, sizeof err, cands, &ncands), rom_path);
        if (!sys && start && ncands) {  /* the bytes do not tell: ask; Cancel, the start screen again */
            const int k = ask_system(ren, rom_path, cands, ncands);
            if (k < 0) {
                rom_path = NULL;
                continue;
            }
            sys = system_list[k];
        }
        if (sys) {
            SDL_memcpy(keymap, keys0, sizeof keys0), SDL_memcpy(keymap2, keys20, sizeof keys20), SDL_memcpy(padmap, pads0, sizeof pads0);
            SDL_memset(remembered, 0, sizeof remembered);
            if (several) {  /* retrocast: retrocast.ini, a section per system */
                SDL_snprintf(ini_path, sizeof ini_path, "%sretrocast.ini", settings_dir());
                settings_move(ini_path);
            } else {  /* a recompiled game: its own file beside it */
                SDL_snprintf(ini_path, sizeof ini_path, "%s%s.ini", SDL_GetBasePath(), sys->app);
            }
            settings_load(&cfg, ini_path, several ? sys->app : NULL, sys->settings, setting);
            opened = sys->open(rom_path, &cfg, &info, err, sizeof err);
            if (opened == 2 && !start) return SDL_Log("%s", err), 2;  /* usage */
            if (!opened && (info.width > MAX_W || info.height > MAX_H))
                opened = 1, SDL_snprintf(err, sizeof err, "picture too large: %dx%d", info.width, info.height);
        } else if (!rom_path) return SDL_Log("%s", err), 2;  /* usage */
        if (!opened) {
            if (several) recent_add(rom_path);
            break;
        }
        if (!start) return fail("%s", err);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, APP_NAME, err, win);
        rom_path = NULL;
    }

    InputLog replay_log = {0};
    if (replay && input_log_load(replay, &replay_log) != 0) {
        SDL_Log("%s: not an input recording", replay);
        return 1;
    }
    if (replay && strcmp(replay_log.system, sys->detector->id)) {
        SDL_Log("%s: recorded on another system (%s), this is %s", replay, replay_log.system, sys->detector->id);
        return 1;
    }
    FILE *record_file = NULL;
    if (record && !(record_file = input_log_create(record, sys->detector->id, info.players, info.analog))) {
        SDL_Log("%s: cannot create", record);
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    /* starting size: window_scale x the content, smaller if the screen is */
    const int lines = info.lines, cols = info.cols;
    const int width = !cfg.aspect_tv ? cols / SDL_max(info.dot, 1) : (int)(cols * info.aspect + 0.5);  /* NES 8:7: 256 -> 292.6, rounded */
    int k = cfg.window_scale, cw = width, ch = lines;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable))
        while (k > 1 && (cw * k > usable.w || ch * k > usable.h - 40)) k--;
    /* the title: the game and the console it runs as, e.g. "Game (PAL)" */
    char heading[300], title[512];
    SDL_snprintf(heading, sizeof heading, "%s (%s)", info.name, info.tag);
    SDL_snprintf(title, sizeof title, "%s", heading);
    int fullscreen = cfg.fullscreen;
    if (win && strcmp(driver, cfg.gpu_driver)) {  /* this game's section names another driver: a new window, as one API's can't always go to another */
        fullscreen |= (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != 0;
        menu_free(), shaders_quit(ren);
        SDL_DestroyRenderer(ren), SDL_DestroyWindow(win);
        ren = NULL, win = NULL;
    }
    if (win) SDL_SetWindowTitle(win, title), SDL_SetWindowSize(win, cw * k, ch * k);  /* the start screen's, or the last game's */
    else if (!(win = SDL_CreateWindow(title, cw * k, ch * k, SDL_WINDOW_RESIZABLE)) || !(ren = shaders_renderer(win, cfg.gpu_driver))) {
        SDL_Log("window: %s", SDL_GetError());
        return 1;
    } else set_icon(win);
    SDL_strlcpy(driver, cfg.gpu_driver, sizeof driver);
    /* vsync, so scrolling does not tear; the pacing below (60.1 Hz, PAL 50 Hz)
     * still sets the speed. Not on displays slower than the game: waiting for
     * them would slow it down.
     * shortcut: checked once at start, not when the window moves to another display */
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win));
    const double fps = info.fps;
    SDL_SetRenderVSync(ren, !mode || mode->refresh_rate == 0 || mode->refresh_rate >= fps - 1);
    if (fullscreen) SDL_SetWindowFullscreen(win, true);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888,
                                         SDL_TEXTUREACCESS_STREAMING, info.width, info.height);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_PIXELART);

    /* Audio: float at the system's rate and channels. Video sets the pace (NES 60.1 or 50 Hz);
     * the playback rate is nudged (+-0.5%) to keep about 3 frames queued, so
     * the two clocks never drift apart (no crackle, no growing latency). */
    const SDL_AudioSpec spec = {SDL_AUDIO_F32, info.channels, info.sample_rate};
    /* no audio device is not fatal: play silent */
    SDL_AudioStream *audio = NULL;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) &&
        (audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL)))
        SDL_ResumeAudioStreamDevice(audio);
    else SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "no audio, playing without sound: %s", SDL_GetError());

    static Emu emu;
    SDL_memset(&emu, 0, sizeof emu);  /* the last game's, after Open game... */
    emu.lock = SDL_CreateMutex();
    emu.audio = audio;
    emu.fps = fps;
    emu.max_frames = max_frames;
    emu.replay = &replay_log;
    emu.record = record_file;
    SDL_Thread *thread = SDL_CreateThread(emu_thread, "emulator", &emu);
    if (!thread) {
        SDL_Log("thread: %s", SDL_GetError());
        return 1;
    }
    Menu menu = {.heading = heading, .system_name = sys->detector->name, .system = sys->settings, .ini = ini_path,
                 .section = several ? sys->app : NULL,
                 .choices_now = sys->choices_now, .buttons = sys->buttons ? sys->buttons : ALL_BUTTONS, .pad = sys->pad, .keys = keymap, .pads = padmap,
                 .keys2 = keymap2, .gamepads = gamepads, .remembered = remembered, .players = info.players, .games = several};
    Screen screen = {.ren = ren, .menu = &menu, .emu = &emu, .win = win, .tex = tex, .cfg = &cfg, .heading = heading,
                     .gpu = SDL_GetGPURendererDevice(ren) ? SDL_GetGPUDeviceDriver(SDL_GetGPURendererDevice(ren)) : SDL_GetRendererName(ren),
                     .width = width, .cols = cols, .lines = lines, .second_start = SDL_GetTicksNS(), .grid = {{1, 1, 0, 0}, {1, 1}, {0, 0}}};
    int running = 1, menu_hold = 0, dialog = 0;
    next[0] = 0;
    while (running && !SDL_GetAtomicInt(&emu.done)) {
        SDL_Event e;
        while (poll_event(&e, &screen)) {
            if (e.type == SDL_EVENT_QUIT) running = 0;
            if (e.type == SDL_EVENT_DROP_FILE && several && e.drop.data)  /* a game dropped on the window: this one ends, it opens */
                SDL_strlcpy(next, e.drop.data, sizeof next), running = 0;
            menu.gamepad = gamepads[menu.player];
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && menu.open &&
                menu_pad(&menu, e.gbutton.which, (SDL_GamepadButton)e.gbutton.button))
                continue;  /* the Controls tab took it for a button */
            if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && menu.open && e.gaxis.value > MENU_TRIGGER_HELD &&
                (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) &&
                menu_pad(&menu, e.gaxis.which, e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? MENU_LEFT_TRIGGER : MENU_RIGHT_TRIGGER))
                continue;  /* a trigger, the same way */
            /* the menu's keys: the keyboard's, or a gamepad's buttons as keys */
            SDL_Keycode code = e.type == SDL_EVENT_KEY_DOWN ? e.key.key
                             : e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? pad_menu_key(&e.gbutton, menu.open)
                             : e.type == SDL_EVENT_MOUSE_WHEEL && menu.open && !menu.listen ? wheel_key(&e.wheel) : 0;
            if ((e.type == SDL_EVENT_MOUSE_MOTION || (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT)) && menu.open) {
                SDL_Event at = e;  /* over a row: lit; clicked: Enter on it, or a tab opened */
                SDL_ConvertEventToRenderCoordinates(ren, &at);
                const int press = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                const SDL_Keycode clicked = menu_click(&menu, press ? at.button.x : at.motion.x, press ? at.button.y : at.motion.y, press);
                if (clicked) code = clicked;
            }
            if (menu.listen && e.type != SDL_EVENT_KEY_DOWN && code != SDLK_ESCAPE) code = 0;  /* a key to bind: the keyboard's */
            if (code && (code == SDLK_ESCAPE || menu.open)) {
                menu.replaying = SDL_GetAtomicInt(&emu.replaying);
                MenuAction act = code == SDLK_ESCAPE && !menu.listen ? (menu.open ? MENU_RESUME : MENU_NONE) : menu_key(&menu, code);
                if (code == SDLK_ESCAPE && !menu.open) {  /* open: the game pauses, its sound too */
                    menu_show(&menu);
                    SDL_SetAtomicInt(&emu.paused, 1);
                    if (audio) SDL_PauseAudioStreamDevice(audio);
                }
                char text[160];
                if (act == MENU_SAVE || act == MENU_LOAD)
                    SDL_strlcpy(menu.status, state(&emu, act == MENU_LOAD, text, sizeof text), sizeof menu.status);
                if (act == MENU_RESET) SDL_SetAtomicInt(&emu.reset, 1);
                if (act == MENU_SET) {  /* the window's here, the system's by its setting() (live or for the next open) */
                    const char *key = menu.changed->key, *value = menu.changed_value;
                    int on = 0;
                    if (!strcmp(key, "scale")) cfg.scale = !strcmp(value, "integer") ? SCALE_INTEGER : !strcmp(value, "stretch") ? SCALE_STRETCH : SCALE_FIT;
                    else if (!strcmp(key, "fullscreen") && settings_bool(value, &on)) SDL_SetWindowFullscreen(win, on);
                    else if (!strcmp(key, "shader")) cfg.shader = SDL_max(settings_shader(value), 0);
                    else if (!strcmp(key, "osd")) settings_bool(value, &cfg.osd);
                    else if (strcmp(key, "aspect") && strcmp(key, "window_scale") && strcmp(key, "gpu_driver") && strcmp(key, "osd")) {  /* not the window's: the system's */
                        SDL_LockMutex(emu.lock);
                        sys->setting(key, value);
                        if (menu.changed->live && emu.n_changed < 16)  /* recorded with the next frame */
                            SDL_snprintf(emu.changed[emu.n_changed++], INPUT_SETTING_MAX, "%s=%s", key, value);
                        menu_refresh(&menu);  /* one setting may change what another can take */
                        SDL_UnlockMutex(emu.lock);
                    }
                }
                if (act == MENU_QUIT) running = 0;
                if (act == MENU_OPEN && !dialog) dialog = 1, open_dialog(win);  /* the menu stays, the game paused, until it answers */
                if (act == MENU_RESUME || act == MENU_RESET || act == MENU_LOAD) {  /* back to the game */
                    menu.open = 0;
                    SDL_SetAtomicInt(&emu.paused, 0);
                    if (audio) SDL_ResumeAudioStreamDevice(audio);
                }
                if (e.type != SDL_EVENT_KEY_DOWN || (e.key.key != SDLK_F11 && !(e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT))))
                    continue;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                const char *msg = NULL;
                char text[160];
                if (e.key.key == SDLK_F5) SDL_SetAtomicInt(&emu.reset, 1);
                if (e.key.key == SDLK_F10) cfg.osd = !cfg.osd;  /* for this session; the menu's setting is saved */
                if (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)))
                    SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                if (e.key.key == SDLK_F2 || e.key.key == SDLK_F4) msg = state(&emu, e.key.key == SDLK_F4, text, sizeof text);
                SDL_LockMutex(emu.lock);
                if (!msg) msg = sys->key(e.key.key, text, sizeof text);
                SDL_UnlockMutex(emu.lock);
                if (msg) {
                    SDL_snprintf(title, sizeof title, "%s - %s", heading, msg);
                    SDL_SetWindowTitle(win, title);
                    SDL_strlcpy(screen.message, msg, sizeof screen.message);
                    screen.message_until = SDL_GetTicks() + 2000;
                }
            }
            gamepad_event(&e);
        }
        if (dialog && SDL_GetAtomicInt(&pick_state)) {  /* Open game... answered: a game, this one ends; none, the menu again */
            if (SDL_GetAtomicInt(&pick_state) == 1) SDL_strlcpy(next, picked, sizeof next), running = 0;
            dialog = 0;
        }
        /* after the menu, the buttons still held (Enter on Resume, B to go back) stay from the game until let go */
        uint16_t pad[4] = {keyboard_buttons(keymap) | gamepad_buttons(gamepads[0]), keyboard_buttons(keymap2) | gamepad_buttons(gamepads[1]),
                           gamepad_buttons(gamepads[2]), gamepad_buttons(gamepads[3])};
        menu_hold = menu.open || (menu_hold && (pad[0] | pad[1] | pad[2] | pad[3]));
        if (menu_hold) pad[0] = pad[1] = pad[2] = pad[3] = 0;
        SDL_SetAtomicInt(&emu.pads, (int)(input_clean(pad[0]) | (unsigned)input_clean(pad[1]) << 16));
        SDL_SetAtomicInt(&emu.pads34, (int)(input_clean(pad[2]) | (unsigned)input_clean(pad[3]) << 16));
        unsigned stick[4] = {0};
        for (int i = 0; info.analog && !menu_hold && i < 4; i++) stick[i] = gamepad_stick(gamepads[i]);
        SDL_SetAtomicInt(&emu.sticks, (int)(stick[0] | stick[1] << 16));
        SDL_SetAtomicInt(&emu.sticks34, (int)(stick[2] | stick[3] << 16));

        if (!draw(&screen)) SDL_Delay(menu.open ? 10 : 1);
    }
    SDL_SetAtomicInt(&emu.quit, 1);
    SDL_WaitThread(thread, NULL);
    SDL_DestroyMutex(emu.lock);
    if (record_file) fclose(record_file);
    input_log_free(&replay_log);
    sys->close();  /* the game's saves written */
    if (audio) SDL_DestroyAudioStream(audio);
    menu_free();
    SDL_DestroyTexture(tex);
    if (next[0]) {  /* another game: in this window, with these pads; only the first has the command line's options */
        rom_path = next, wanted = record = replay = NULL, max_frames = 0, start = 1;
        goto next_game;
    }
    for (int i = 0; i < 4; i++)
        if (gamepads[i]) SDL_CloseGamepad(gamepads[i]);
    shaders_quit(ren);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
