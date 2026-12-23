/* The pause menu (menu.h). Text: stb_truetype (public domain, vendored)
 * packs the embedded font's 95 ASCII glyphs into one texture at the size the
 * window needs, rebuilt when that changes, so the text is sharp at any size. */
#include "menu.h"

/* stb_truetype on SDL's allocator and maths: no libm, one copy, all static */
#define STBTT_STATIC
#define STBTT_malloc(x, u) ((void)(u), SDL_malloc(x))
#define STBTT_free(x, u) ((void)(u), SDL_free(x))
#define STBTT_assert(x) SDL_assert(x)
#define STBTT_strlen(x) SDL_strlen(x)
#define STBTT_memcpy SDL_memcpy
#define STBTT_memset SDL_memset
#define STBTT_ifloor(x) ((int)SDL_floor(x))
#define STBTT_iceil(x) ((int)SDL_ceil(x))
#define STBTT_sqrt(x) SDL_sqrt(x)
#define STBTT_pow(x, y) SDL_pow(x, y)
#define STBTT_fmod(x, y) SDL_fmod(x, y)
#define STBTT_cos(x) SDL_cos(x)
#define STBTT_acos(x) SDL_acos(x)
#define STBTT_fabs(x) SDL_fabs(x)
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "stb_truetype.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

extern const unsigned char menu_font[];  /* font/Roboto-Menu.ttf, written by CMake */

enum { ATLAS = 1024, FIRST = ' ', GLYPHS = 95 };

typedef struct {
    stbtt_packedchar glyph[GLYPHS];
    SDL_Texture *atlas;
    float ascent;
    int pixels;  /* the size it was packed at; 0: not yet */
} Font;

static Font text, small, osd;

static void font_size(Font *f, SDL_Renderer *ren, int pixels) {
    if (f->pixels == pixels && f->atlas) return;
    static unsigned char alpha[ATLAS * ATLAS];
    static Uint32 argb[ATLAS * ATLAS];
    stbtt_pack_context pack;
    if (!stbtt_PackBegin(&pack, alpha, ATLAS, ATLAS, 0, 1, NULL)) return;
    stbtt_PackSetOversampling(&pack, 2, 1);
    int packed = stbtt_PackFontRange(&pack, menu_font, 0, (float)pixels, FIRST, GLYPHS, f->glyph);
    stbtt_PackEnd(&pack);
    if (!packed) return;  /* too large for the atlas: the last size stays */
    stbtt_fontinfo info;
    int ascent, descent, gap;
    stbtt_InitFont(&info, menu_font, 0);
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    f->ascent = ascent * stbtt_ScaleForPixelHeight(&info, (float)pixels);
    for (int i = 0; i < ATLAS * ATLAS; i++) argb[i] = (Uint32)alpha[i] << 24 | 0xffffff;  /* white; alpha = coverage */
    if (!f->atlas) {
        f->atlas = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ATLAS, ATLAS);
        if (!f->atlas) return;
        SDL_SetTextureBlendMode(f->atlas, SDL_BLENDMODE_BLEND);
    }
    SDL_UpdateTexture(f->atlas, NULL, argb, ATLAS * 4);
    f->pixels = pixels;
}

static void draw(Font *f, SDL_Renderer *ren, float x, float y, const char *s, SDL_Color c) {
    if (!f->atlas) return;
    SDL_SetTextureColorMod(f->atlas, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(f->atlas, c.a);
    y += f->ascent;  /* stb's y is the baseline */
    for (; *s; s++) {
        if (*s < FIRST || *s >= FIRST + GLYPHS) continue;
        stbtt_aligned_quad q;
        stbtt_GetPackedQuad(f->glyph, ATLAS, ATLAS, *s - FIRST, &x, &y, &q, 0);
        SDL_FRect src = {q.s0 * ATLAS, q.t0 * ATLAS, (q.s1 - q.s0) * ATLAS, (q.t1 - q.t0) * ATLAS};
        SDL_RenderTexture(ren, f->atlas, &src, &(SDL_FRect){q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0});
    }
}


static float width_of(Font *f, const char *s) {
    float x = 0, y = 0;
    stbtt_aligned_quad q;
    for (; *s; s++)
        if (*s >= FIRST && *s < FIRST + GLYPHS) stbtt_GetPackedQuad(f->glyph, ATLAS, ATLAS, *s - FIRST, &x, &y, &q, 0);
    return x;
}


/* text in lines no wider than width (words kept whole; the help's '\n' are
 * the file's line breaks, so a space here), at most max lines. */
static void draw_wrapped(Font *f, SDL_Renderer *ren, float x, float y, float width, float step, int max,
                         const char *s, SDL_Color c) {
    char line[256] = "", word[64];
    int n = 0;
    while (*s && n < max) {
        size_t len = 0;
        while (*s == ' ' || *s == '\n') s++;
        while (s[len] && s[len] != ' ' && s[len] != '\n' && len < sizeof word - 1) len++;
        if (!len) break;
        SDL_snprintf(word, sizeof word, "%.*s", (int)len, s);
        char next[256];
        SDL_snprintf(next, sizeof next, "%s%s%s", line, *line ? " " : "", word);
        if (*line && width_of(f, next) > width) {  /* this word starts the next line */
            draw(f, ren, x, y + n++ * step, line, c);
            SDL_strlcpy(line, word, sizeof line);
        } else {
            SDL_strlcpy(line, next, sizeof line);
        }
        s += len;
        if (!*s || n == max) break;
    }
    if (*line && n < max) draw(f, ren, x, y + n * step, line, c);
}

typedef struct { const char *label; MenuAction action; } Action;
static const Action actions[] = {  /* a game's; Open game... only where games can be opened (Menu.games) */
    {"Resume", MENU_RESUME}, {"Save state", MENU_SAVE}, {"Load state", MENU_LOAD},
    {"Reset", MENU_RESET},   {"Open game...", MENU_OPEN}, {"Quit", MENU_QUIT},
};
/* The start screen (Menu.start): Open game..., the recent games, Quit */
static int actions_in(const Menu *m) { return m->choices ? m->nchoices + 1 : m->start ? 2 + m->nrecent : m->games ? 6 : 5; }
static const Action *action_at(const Menu *m, int row) { return &actions[!m->games && row == 4 ? 5 : row]; }
static const char *row_label(const Menu *m, int row) {  /* the Game tab's, the start screen's, or the choices' */
    if (m->choices) return row < m->nchoices ? m->choices[row] : "Cancel";
    if (m->start) return row == 0 ? "Open game..." : row <= m->nrecent ? m->recent[row - 1] : "Quit";
    return action_at(m, row)->label;
}

/* Tabs: the game's actions; the system's settings (list 0), when it has
 * some; the pad's keys; the window's settings (list 1). */
enum { TAB_GAME, TAB_SYSTEM, TAB_CONTROLS, TAB_VIDEO };
static int kind_of(const Menu *m, int tab) { return m->start ? (tab ? TAB_VIDEO : TAB_GAME) : tab > 0 && !m->count[0] ? tab + 1 : tab; }
static int list_of(const Menu *m, int tab) {
    const int k = kind_of(m, tab);
    return k == TAB_SYSTEM ? 0 : k == TAB_VIDEO ? 1 : -1;
}
static int tab_count(const Menu *m) { return m->choices ? 1 : m->start ? (m->ini ? 2 : 1) : m->count[0] ? 4 : 3; }
static const SettingOption *table_of(const Menu *m, int list) { return list == 0 ? m->system : settings_options; }
static const char *tab_name(const Menu *m, int tab) {
    static const char *const names[] = {"Game", NULL, "Controls", "Video"};
    const int k = kind_of(m, tab);
    return k == TAB_SYSTEM ? m->system_name : m->choices ? "Which system?" : m->start ? (k ? "Settings" : "Welcome") : names[k];
}
static int buttons_in(const Menu *m) {
    int n = 0;
    while (m->buttons && m->buttons[n].label) n++;
    return n;
}
static int rows_in(const Menu *m, int tab) {
    const int k = kind_of(m, tab);
    return k == TAB_GAME ? actions_in(m) : k == TAB_CONTROLS ? buttons_in(m) : m->count[k == TAB_VIDEO];
}
/* The shown player's key for a row: player 1's keys, player 2's, or none (NULL: pads only). */
static SDL_Scancode *key_of(const Menu *m, int row) {
    SDL_Scancode *k = m->player == 0 ? m->keys : m->player == 1 ? m->keys2 : NULL;
    return k ? &k[SDL_MostSignificantBitIndex32(m->buttons[row].bit)] : NULL;
}
static int players_of(const Menu *m) { return m->players > 0 ? SDL_min(m->players, 4) : 2; }
static SDL_GamepadButton *pad_of(const Menu *m, int row) { return &m->pads[SDL_MostSignificantBitIndex32(m->buttons[row].bit)]; }

/* Gamepad buttons by position, as the file names them (the guide button: the system's) */
static const char *const PAD_NAMES[SDL_GAMEPAD_BUTTON_COUNT + 2] = {"south", "east", "west", "north", "back", NULL, "start",
    "leftstick", "rightstick", "leftshoulder", "rightshoulder", "dpup", "dpdown", "dpleft", "dpright",
    [SDL_GAMEPAD_BUTTON_COUNT] = "lefttrigger", "righttrigger"};
static const char *const PAD_SHOWN[SDL_GAMEPAD_BUTTON_COUNT + 2] = {"South", "East", "West", "North", "Back", NULL, "Start",
    "L stick", "R stick", "L shoulder", "R shoulder", "D-pad up", "D-pad down", "D-pad left", "D-pad right",
    [SDL_GAMEPAD_BUTTON_COUNT] = "L trigger", "R trigger"};
bool menu_pad_held(SDL_Gamepad *g, SDL_GamepadButton b) {
    if (b == MENU_LEFT_TRIGGER || b == MENU_RIGHT_TRIGGER)
        return SDL_GetGamepadAxis(g, b == MENU_LEFT_TRIGGER ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > MENU_TRIGGER_HELD;
    return SDL_GetGamepadButton(g, b);
}
const char *menu_pad_name(SDL_GamepadButton b) { return b == SDL_GAMEPAD_BUTTON_INVALID ? "none" : b >= 0 && b < (int)SDL_arraysize(PAD_NAMES) ? PAD_NAMES[b] : NULL; }
SDL_GamepadButton menu_pad_from_name(const char *name) {
    for (int i = 0; i < (int)SDL_arraysize(PAD_NAMES); i++)
        if (PAD_NAMES[i] && !SDL_strcasecmp(name, PAD_NAMES[i])) return (SDL_GamepadButton)i;
    return SDL_GAMEPAD_BUTTON_INVALID;
}
/* As the pad shows it: its face buttons by its brand's labels (A, Cross, ...), the rest by position. */
static const char *pad_shown(const Menu *m, SDL_GamepadButton b) {
    static const char *const LABELS[] = {NULL, "A", "B", "X", "Y", "Cross", "Circle", "Square", "Triangle"};
    const SDL_GamepadButtonLabel l = m->gamepad && b <= SDL_GAMEPAD_BUTTON_NORTH ? SDL_GetGamepadButtonLabel(m->gamepad, b)
                                                                                  : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    if (l > 0 && l < (int)SDL_arraysize(LABELS)) return LABELS[l];
    return b >= 0 && b < (int)SDL_arraysize(PAD_SHOWN) && PAD_SHOWN[b] ? PAD_SHOWN[b] : "-";
}

/* A rounded rectangle, filled: a fan around its middle, 8 steps a corner. */
static void round_rect(SDL_Renderer *ren, SDL_FRect f, float r, SDL_Color c) {
    enum { ARC = 8, POINTS = 4 * (ARC + 1) };
    const SDL_FColor fc = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f};
    r = SDL_min(r, SDL_min(f.w, f.h) / 2);
    const float cx[4] = {f.x + f.w - r, f.x + r, f.x + r, f.x + f.w - r}, cy[4] = {f.y + r, f.y + r, f.y + f.h - r, f.y + f.h - r};
    SDL_Vertex v[1 + POINTS];
    int idx[3 * POINTS], n = 1;
    v[0] = (SDL_Vertex){{f.x + f.w / 2, f.y + f.h / 2}, fc, {0, 0}};
    for (int q = 0; q < 4; q++)  /* top right, top left, bottom left, bottom right */
        for (int i = 0; i <= ARC; i++, n++) {
            const float a = (float)(SDL_PI_D / 2) * (q + (float)i / ARC);
            v[n] = (SDL_Vertex){{cx[q] + r * SDL_cosf(a), cy[q] - r * SDL_sinf(a)}, fc, {0, 0}};
        }
    for (int i = 0; i < POINTS; i++) idx[3 * i] = 0, idx[3 * i + 1] = 1 + i, idx[3 * i + 2] = 1 + (i + 1) % POINTS;
    SDL_RenderGeometry(ren, NULL, v, 1 + POINTS, idx, 3 * POINTS);
}

/* A pad fitted into area: the picked bits outlined (at: the first one's
 * bottom middle, or top with edge 0; x < 0 if none), the lit ones filled; a shape's name from label_of (NULL: none). */
static void draw_pad(const Menu *m, SDL_Renderer *ren, const PadShape *p, SDL_FRect area, uint32_t picked, uint32_t lit,
                     const char *(*label_of)(const Menu *m, uint32_t bits), float edge, SDL_FPoint *at) {
    at->x = -1;
    const float s = SDL_min(area.w / 100, area.h / p[0].h);
    const float ox = area.x + (area.w - 100 * s) / 2, oy = area.y + (area.h - p[0].h * s) / 2, line = SDL_max(2.0f, s * 0.8f);
    const SDL_Color body = {70, 74, 88, 255}, recess = {28, 30, 38, 255}, button = {40, 42, 52, 255},
                    gold = {255, 210, 80, 255}, white = {235, 235, 240, 255}, dark = {20, 20, 24, 255};
    /* the outlines first, so the shapes beside one (a D-pad's other arms) cover its inner edges */
    round_rect(ren, (SDL_FRect){ox, oy, 100 * s, p[0].h * s}, p[0].r * s, body);
    for (int i = 1; p[i].w > 0; i++) {
        const SDL_FRect f = {ox + p[i].x * s, oy + p[i].y * s, p[i].w * s, p[i].h * s};
        if (!(p[i].bits & picked)) continue;
        if (at->x < 0) *at = (SDL_FPoint){f.x + f.w / 2, f.y + f.h * edge + (edge ? line : -line)};
        round_rect(ren, (SDL_FRect){f.x - line, f.y - line, f.w + 2 * line, f.h + 2 * line}, p[i].r * s + line, gold);
    }
    for (int i = 1; p[i].w > 0; i++) {
        const SDL_FRect f = {ox + p[i].x * s, oy + p[i].y * s, p[i].w * s, p[i].h * s};
        round_rect(ren, f, p[i].r * s, !p[i].bits ? recess : p[i].bits & lit ? gold : button);
        const char *label = p[i].bits && p[i].bits != PAD_PART ? label_of(m, p[i].bits) : NULL;
        if (label) {  /* its name inside, or its last word ("Button 1": 1), else under */
            const char *last = SDL_strrchr(label, ' ');
            if (width_of(&small, label) > f.w * 0.85f && last && width_of(&small, last + 1) <= f.w * 0.85f) label = last + 1;
            const float tw = width_of(&small, label);
            const int inside = tw <= f.w * 0.85f && small.pixels <= f.h * 0.9f;
            draw(&small, ren, f.x + (f.w - tw) / 2, inside ? f.y + (f.h - small.pixels * 1.15f) / 2 : f.y + f.h + line,
                 label, !inside ? white : p[i].bits & lit ? dark : white);
        }
    }
}

/* The console's pad: a button's name (D-pad arms and sticks: none). */
static const char *console_label(const Menu *m, uint32_t bits) {
    if (bits & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) return NULL;
    for (int b = 0; m->buttons[b].label; b++)
        if (m->buttons[b].bit == bits) return m->buttons[b].label;
    return NULL;
}
/* The player's pad: one modern layout, bits 1 << SDL_GamepadButton, labelled as the pad labels them. */
#define GB(b) (1u << SDL_GAMEPAD_BUTTON_##b)
#define TRIGGER(b) (1u << (b))
static const PadShape GAMEPAD[] = {{0, 0, 0, 100, 60, 24},
    {TRIGGER(MENU_LEFT_TRIGGER), 15, 0, 14, 5, 2}, {TRIGGER(MENU_RIGHT_TRIGGER), 71, 0, 14, 5, 2},
    PAD_PILL(GB(LEFT_SHOULDER), 22, 8.5f, 22, 4), PAD_PILL(GB(RIGHT_SHOULDER), 78, 8.5f, 22, 4),
    PAD_ROUND(0, 24, 26, 17), PAD_ROUND(GB(LEFT_STICK), 24, 26, 10), PAD_ROUND(0, 64, 44, 17), PAD_ROUND(GB(RIGHT_STICK), 64, 44, 10),
    PAD_CROSS_OF(GB(DPAD_UP), GB(DPAD_DOWN), GB(DPAD_LEFT), GB(DPAD_RIGHT), 36, 42, 6),
    PAD_PILL(GB(BACK), 42, 22, 8, 4), PAD_PILL(GB(START), 58, 22, 8, 4),
    PAD_ROUND(GB(NORTH), 78, 17, 9), PAD_ROUND(GB(WEST), 70, 25, 9), PAD_ROUND(GB(EAST), 86, 25, 9), PAD_ROUND(GB(SOUTH), 78, 33, 9), {0}};
static const char *gamepad_label(const Menu *m, uint32_t bits) {
    const SDL_GamepadButton b = (SDL_GamepadButton)SDL_MostSignificantBitIndex32(bits);
    if (b >= SDL_GAMEPAD_BUTTON_DPAD_UP || b == SDL_GAMEPAD_BUTTON_LEFT_STICK || b == SDL_GAMEPAD_BUTTON_RIGHT_STICK ||
        b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER || b == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) return NULL;  /* shown by where they are */
    if (b <= SDL_GAMEPAD_BUTTON_NORTH)  /* the pad's own labels; none known: blank (South... won't fit) */
        return m->gamepad && SDL_GetGamepadButtonLabel(m->gamepad, b) != SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN ? pad_shown(m, b) : NULL;
    return PAD_SHOWN[b];
}

/* key_ and the label in lower case, a space as _, * and # as star and hash
 * (# starts a comment in the file): "Button 1" is key_button_1. */
void menu_setting_name(const char *prefix, const PadButton *b, char *out, size_t size) {
    size_t n = (size_t)SDL_snprintf(out, size, "%s", prefix);
    for (const char *c = b->label; *c && n + 5 < size; c++)
        n += *c == '*' ? SDL_strlcpy(out + n, "star", size - n) : *c == '#' ? SDL_strlcpy(out + n, "hash", size - n)
             : (out[n] = *c == ' ' ? '_' : (char)SDL_tolower((unsigned char)*c), out[n + 1] = 0, 1);
}
void menu_key_setting(const PadButton *b, char *out, size_t size) { menu_setting_name("key_", b, out, size); }
void menu_pad_setting(const PadButton *b, char *out, size_t size) { menu_setting_name("pad_", b, out, size); }

/* Controls: the row's button on key, written to the file; a button that
 * had the key takes the row's old one (a swap, so no key does two). */
static void bind(Menu *m, int row, SDL_Scancode key) {
    if (!key_of(m, row)) {
        SDL_snprintf(m->status, sizeof m->status, "Player %d plays on a gamepad only", m->player + 1);
        return;
    }
    const char *prefix = m->player ? "key2_" : "key_";
    static const SDL_Scancode WINDOW[] = {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F2, SDL_SCANCODE_F4, SDL_SCANCODE_F5, SDL_SCANCODE_F10, SDL_SCANCODE_F11};  /* the window's own (sdl3_main.c) */
    for (size_t i = 0; i < SDL_arraysize(WINDOW); i++)
        if (key == WINDOW[i]) {
            SDL_snprintf(m->status, sizeof m->status, "%s is the window's own key: pick another", SDL_GetScancodeName(key));
            return;
        }
    if (!*SDL_GetScancodeName(key) || SDL_strchr(SDL_GetScancodeName(key), '#')) {  /* # would be a comment */
        SDL_snprintf(m->status, sizeof m->status, "That key cannot be saved: pick another");
        return;
    }
    SDL_Scancode *k = key_of(m, row);
    char setting[32], also[64] = "";
    int failed = 0;
    for (int i = 0; m->buttons[i].label; i++) {
        SDL_Scancode *other = key_of(m, i);
        if (i == row || *other != key) continue;
        *other = *k;
        menu_setting_name(prefix, &m->buttons[i], setting, sizeof setting);
        failed |= settings_set(m->ini, m->section, m->system, setting, SDL_GetScancodeName(*other));
        SDL_snprintf(also, sizeof also, "; %s now on %s", m->buttons[i].label, SDL_GetScancodeName(*other));
    }
    *k = key;
    menu_setting_name(prefix, &m->buttons[row], setting, sizeof setting);
    failed |= settings_set(m->ini, m->section, m->system, setting, SDL_GetScancodeName(key));
    if (failed) SDL_snprintf(m->status, sizeof m->status, "Could not write %s", m->ini);
    else SDL_snprintf(m->status, sizeof m->status, "%s: %s%s", m->buttons[row].label, SDL_GetScancodeName(key), also);
}

/* Controls: the row's button on a gamepad button, the same way (a swap). */
static void bind_pad(Menu *m, int row, SDL_GamepadButton button) {
    if (!menu_pad_name(button)) {
        SDL_snprintf(m->status, sizeof m->status, "That button is the system's: pick another");
        return;
    }
    SDL_GamepadButton *p = pad_of(m, row);
    char setting[32], also[64] = "";
    int failed = 0;
    for (int i = 0; m->buttons[i].label; i++) {
        SDL_GamepadButton *other = pad_of(m, i);
        if (i == row || *other != button) continue;
        *other = *p;
        menu_pad_setting(&m->buttons[i], setting, sizeof setting);
        failed |= settings_set(m->ini, m->section, m->system, setting, menu_pad_name(*other));
        SDL_snprintf(also, sizeof also, "; %s now on %s", m->buttons[i].label, pad_shown(m, *other));
    }
    *p = button;
    menu_pad_setting(&m->buttons[row], setting, sizeof setting);
    failed |= settings_set(m->ini, m->section, m->system, setting, menu_pad_name(button));
    if (failed) SDL_snprintf(m->status, sizeof m->status, "Could not write %s", m->ini);
    else SDL_snprintf(m->status, sizeof m->status, "%s: %s%s", m->buttons[row].label, pad_shown(m, button), also);
}

int menu_pad(Menu *m, SDL_JoystickID which, SDL_GamepadButton button) {
    if (m->listen && m->pads) {
        const int row = m->listen - 1;
        m->listen = 0, m->status[0] = 0;
        bind_pad(m, row, button);
        return 1;
    }
    if (!m->open || kind_of(m, m->tab) != TAB_CONTROLS || !m->gamepads) return 0;
    int from = -1;
    for (int i = 0; i < 4; i++)
        if (m->gamepads[i] && SDL_GetGamepadID(m->gamepads[i]) == which) from = i;
    if (from < players_of(m)) return 0;  /* a player's: it moves the menu */
    SDL_Gamepad *moved = m->gamepads[from];  /* a free pad: the shown player's now, theirs (if any) in its place */
    m->gamepads[from] = m->gamepads[m->player], m->gamepads[m->player] = moved, m->gamepad = moved;
    char key[16], guid[40];
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(which), guid, sizeof guid);
    SDL_snprintf(key, sizeof key, "player%d", m->player + 1);
    if (m->remembered) SDL_strlcpy(m->remembered[m->player], guid, sizeof m->remembered[m->player]);
    if (settings_set(m->ini, m->section, m->system, key, guid)) SDL_snprintf(m->status, sizeof m->status, "Could not write %s", m->ini);
    else SDL_snprintf(m->status, sizeof m->status, "Player %d: %s", m->player + 1, SDL_GetGamepadName(moved));
    return 1;
}
static const SettingOption *option_at(const Menu *m, int list, int row) { return &table_of(m, list)[m->index[list][row]]; }
static int caption_at(const Menu *m, int list, int row) { return list >= 0 && row < m->count[list] && setting_is_caption(option_at(m, list, row)); }

/* Characters before c (or the end). */
static size_t until(const char *s, char c) {
    size_t n = 0;
    while (s[n] && s[n] != c) n++;
    return n;
}

/* The n-th of a choices string ("a=Name|b|..."): its value and its name. 0 past the end. */
static int choice(const char *choices, int n, char *value, size_t vsize, char *name, size_t nsize) {
    for (int i = 0; *choices; i++) {
        size_t len = until(choices, '|');
        if (i == n) {
            size_t eq = until(choices, '=');
            size_t vlen = eq < len ? eq : len;
            SDL_snprintf(value, vsize, "%.*s", (int)vlen, choices);
            if (eq < len) SDL_snprintf(name, nsize, "%.*s", (int)(len - eq - 1), choices + eq + 1);
            else SDL_snprintf(name, nsize, "%.*s", (int)vlen, choices);
            return 1;
        }
        choices += len + (choices[len] == '|');
    }
    return 0;
}

/* The same setting? "on" and "1" are (settings_bool). */
static int same(const char *a, const char *b) {
    int x, y;
    return !SDL_strcmp(a, b) || (settings_bool(a, &x) && settings_bool(b, &y) && x == y);
}

static int index_of(const char *choices, const char *current) {
    char value[MENU_VALUE], name[64];
    for (int i = 0; choice(choices, i, value, sizeof value, name, sizeof name); i++)
        if (same(value, current)) return i;
    return -1;
}

/* A row's values now: the system's for this game and its files (choices_now),
 * else the table's. "": none now (why says why). NULL: the setting has none. */
/* A frontend setting in a system's section: its first value "" is Global, [retrocast]'s, and no override. */
static int overrides(const Menu *m, int list) { return list == 1 && m->section && SDL_strcmp(m->section, SETTINGS_GLOBAL); }

static const char *values_now(Menu *m, int list, int row, const SettingOption *o) {
    char *buf = m->now[list][row], *why = m->why[list][row];
    why[0] = 0;
    const char *now = list == 0 && m->choices_now ? m->choices_now(o->key, buf, MENU_CHOICES, why, MENU_WHY) : NULL;
    if (now && now != buf) SDL_strlcpy(buf, now, MENU_CHOICES);
    if (!now && o->choices) SDL_strlcpy(buf, o->choices, MENU_CHOICES);
    if (!now && o->choices && overrides(m, list)) {
        char global[MENU_VALUE], value[MENU_VALUE], name[64] = "";
        settings_value(m->ini, SETTINGS_GLOBAL, NULL, o->key, global, sizeof global);
        const int at = index_of(o->choices, global);
        if (at < 0 || !choice(o->choices, at, value, sizeof value, name, sizeof name)) SDL_strlcpy(name, global, sizeof name);
        SDL_snprintf(buf, MENU_CHOICES, "=Global (%s)|%s", name, o->choices);
    }
    return now || o->choices ? buf : NULL;
}

void menu_refresh(Menu *m) {
    for (int list = 0; list < 2; list++)
        for (int row = 0; row < m->count[list]; row++)
            if (!setting_is_caption(option_at(m, list, row))) values_now(m, list, row, option_at(m, list, row));
}

void menu_show(Menu *m) {
    m->open = 1, m->tab = 0, m->status[0] = 0, m->listen = 0;
    m->line[0] = 0;
    if (m->choices || (m->start && !m->ini)) return;  /* the start screen: [retrocast] alone (Settings) */
    for (int list = 0; list < 2; list++) {  /* the settings with a menu line, and their values in the file */
        const SettingOption *o = table_of(m, list);
        m->count[list] = 0;
        for (int i = 0; o && o[i].key && m->count[list] < MENU_OPTIONS; i++) {
            if (!o[i].label) continue;
            int row = m->count[list];
            m->index[list][row] = i;
            if (setting_is_caption(&o[i])) {  /* a heading: a row, no values */
                m->now[list][row][0] = m->why[list][row][0] = m->value[list][row][0] = 0;
                m->count[list]++;
                continue;
            }
            if (!values_now(m, list, row, &o[i])) continue;  /* free text only: the file's */
            m->count[list]++;
            char *value = m->value[list][row];
            if (overrides(m, list) ? !settings_in(m->ini, m->section, o[i].key, value, MENU_VALUE)
                                   : !settings_value(m->ini, m->section, m->system, o[i].key, value, MENU_VALUE))
                value[0] = 0;  /* Global: no override */
        }
    }
}

MenuAction menu_key(Menu *m, SDL_Keycode key) {
    if (m->listen) {  /* Controls: this key is the picked button's; Esc keeps the old one */
        const int row = m->listen - 1;
        m->listen = 0, m->status[0] = 0;
        if (key != SDLK_ESCAPE) bind(m, row, SDL_GetScancodeFromKey(key, NULL));
        return MENU_NONE;
    }
    const int tabs = tab_count(m);
    const int menu_own = key == SDLK_Q || key == SDLK_E || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN || key == SDLK_TAB ||
                         key == SDLK_UP || key == SDLK_DOWN || key == SDLK_RETURN || key == SDLK_KP_ENTER;
    if (kind_of(m, m->tab) == TAB_CONTROLS && (key == SDLK_LEFT || key == SDLK_RIGHT)) {  /* the player */
        const int n = players_of(m);
        m->player = (m->player + (key == SDLK_LEFT ? n - 1 : 1)) % n, m->status[0] = 0;
        if (m->gamepads) m->gamepad = m->gamepads[m->player];
        return MENU_NONE;
    }
    if (kind_of(m, m->tab) == TAB_CONTROLS && !menu_own) {  /* a button's key: its row */
        const SDL_Scancode s = SDL_GetScancodeFromKey(key, NULL);
        for (int i = 0; i < buttons_in(m); i++)
            if (key_of(m, i) && *key_of(m, i) == s) m->line[m->tab] = i;
        return MENU_NONE;
    }
    if (key == SDLK_Q || key == SDLK_PAGEUP) m->tab = m->tab > 0 ? m->tab - 1 : tabs - 1, m->status[0] = 0;
    else if (key == SDLK_E || key == SDLK_PAGEDOWN || key == SDLK_TAB) m->tab = m->tab + 1 < tabs ? m->tab + 1 : 0, m->status[0] = 0;
    const int rows = rows_in(m, m->tab);
    int *line = &m->line[m->tab];
    if (*line >= rows) *line = 0;
    const int list = list_of(m, m->tab), enter = key == SDLK_RETURN || key == SDLK_KP_ENTER;
    const int step = key == SDLK_UP ? rows - 1 : 1;
    if (key == SDLK_UP || key == SDLK_DOWN) *line = (*line + step) % rows;
    for (int n = 0; n < rows && caption_at(m, list, *line); n++) *line = (*line + step) % rows;  /* headings are passed */
    if (kind_of(m, m->tab) == TAB_CONTROLS) {
        if (enter) {
            m->listen = *line + 1;
            SDL_snprintf(m->status, sizeof m->status, !key_of(m, *line) ? "Press a pad button for %s   (Esc: keep it)"
                                                      : m->pads ? "Press a key or a pad button for %s   (Esc: keep it)"
                                                                : "Press a key for %s   (Esc: keep it)", m->buttons[*line].label);
        }
        return MENU_NONE;
    }
    if (list < 0 && m->choices) return enter ? (m->picked = *line < m->nchoices ? *line : -1, MENU_PICK) : MENU_NONE;
    if (list < 0 && m->start)
        return !enter ? MENU_NONE : *line == 0 ? MENU_OPEN : *line <= m->nrecent ? (m->picked = *line - 1, MENU_PICK) : MENU_QUIT;
    if (list < 0) return enter ? action_at(m, *line)->action : MENU_NONE;
    if (key != SDLK_LEFT && key != SDLK_RIGHT && key != SDLK_RETURN && key != SDLK_KP_ENTER) return MENU_NONE;

    /* the next or the last value, written to the file */
    const SettingOption *o = option_at(m, list, *line);
    const char *choices = m->now[list][*line];
    char *current = m->value[list][*line], value[MENU_VALUE], name[64];
    int count = 0;
    while (choice(choices, count, value, sizeof value, name, sizeof name)) count++;
    if (count < 2) {  /* nothing to choose from now: why */
        SDL_snprintf(m->status, sizeof m->status, "%s: %s", o->label, m->why[list][*line][0] ? m->why[list][*line] : "no other value now");
        return MENU_NONE;
    }
    if (o->live && m->replaying) {
        SDL_snprintf(m->status, sizeof m->status, "%s: not during a replay", o->label);
        return MENU_NONE;
    }
    int at = index_of(choices, current);
    at = at < 0 ? 0 : (at + (key == SDLK_LEFT ? count - 1 : 1)) % count;
    choice(choices, at, value, sizeof value, name, sizeof name);
    if (settings_set(m->ini, m->section, m->system, o->key, value[0] || !overrides(m, list) ? value : NULL)) {
        SDL_snprintf(m->status, sizeof m->status, "Could not write %s", m->ini);
        return MENU_NONE;
    }
    SDL_strlcpy(current, value, MENU_VALUE);
    m->changed = o;
    SDL_strlcpy(m->changed_value, value, sizeof m->changed_value);
    if (!value[0]) settings_value(m->ini, m->section, m->system, o->key, m->changed_value, sizeof m->changed_value);  /* Global's */
    SDL_snprintf(m->status, sizeof m->status, o->live ? "%s: %s" : "%s: %s, when the game is opened again", o->label, name);
    return MENU_SET;
}

static int inside(const SDL_FRect *r, const SDL_FPoint *p) { return r->w > 0 && SDL_PointInRectFloat(p, r); }  /* none: not shown */

SDL_Keycode menu_click(Menu *m, float x, float y, int press) {
    if (!m->hit_rows || m->listen) return 0;  /* not drawn yet, or waiting for a key */
    const SDL_FPoint at = {x, y};
    static const SDL_Keycode arrow_keys[6] = {SDLK_Q, SDLK_E, SDLK_LEFT, SDLK_RIGHT, SDLK_LEFT, SDLK_RIGHT};
    for (int a = 0; a < 6; a++)
        if (inside(&m->arrow_at[a], &at)) return press ? arrow_keys[a] : 0;
    for (int t = 0; t < tab_count(m); t++)
        if (press && inside(&m->tab_at[t], &at)) m->tab = t, m->status[0] = 0;
    const int row = (int)SDL_floorf((y - m->hit.y) / m->hit.h);
    if (x < m->hit.x || x > m->hit.x + m->hit.w || y < m->hit.y || row >= m->hit_rows) return 0;
    if (caption_at(m, list_of(m, m->tab), m->top[m->tab] + row)) return 0;  /* a heading: nothing to pick */
    m->line[m->tab] = m->top[m->tab] + row;
    return press ? SDLK_RETURN : 0;
}

void menu_draw(Menu *m, SDL_Renderer *ren) {
    int w, h;
    if (!SDL_GetCurrentRenderOutputSize(ren, &w, &h)) return;
    const float lh = h / 16.0f;  /* a row: the menu follows the window */
    font_size(&text, ren, (int)(lh * 0.55f));
    font_size(&small, ren, (int)(lh * 0.42f));
    const SDL_Color white = {255, 255, 255, 255}, gold = {255, 210, 80, 255}, dim = {150, 155, 170, 255};
    const float pad = lh * 0.6f;
    const int list = list_of(m, m->tab), controls = kind_of(m, m->tab) == TAB_CONTROLS;
    /* a wide window: the picked setting's help in a panel on the right; else under the list */
    const int drawn = controls && m->pad && buttons_in(m);  /* the pad beside the list, or under it */
    const int side = (list >= 0 || drawn) && w > h * 1.25f;
    /* by the window, not the tab, so every tab has the same box: wide enough for a side panel where one fits */
    const float margin = w > h * 1.25f ? 0.08f : w < h ? 0.04f : 0.15f;  /* a narrow window: nearly all of it */
    SDL_FRect box = {w * margin, h * 0.1f, w * (1 - 2 * margin), h * 0.8f};
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 110);  /* the game dimmed behind */
    SDL_RenderFillRect(ren, NULL);
    SDL_SetRenderDrawColor(ren, 10, 12, 20, 230);
    SDL_RenderFillRect(ren, &box);

    /* the game, then the tabs: Q < ... > E */
    float y = box.y + pad * 0.5f;
    char heading[80];
    SDL_strlcpy(heading, m->heading ? m->heading : "", sizeof heading);
    draw(&small, ren, box.x + pad, y, heading, dim);
    y += lh * 0.7f;
    /* too wide for the box: the small font; still too wide: only the picked tab */
    const float room = box.w - pad * 2 - lh * 1.4f, gap = lh * 0.7f;
    float wide = 0;
    for (int t = 0; t < tab_count(m); t++) wide += width_of(&text, tab_name(m, t)) + gap;
    Font *tf = wide - gap <= room ? &text : &small;
    if (tf == &small) {
        wide = 0;
        for (int t = 0; t < tab_count(m); t++) wide += width_of(&small, tab_name(m, t)) + gap;
    }
    const int only = wide - gap > room;
    float x = box.x + pad;
    if (tab_count(m) > 1) draw(&small, ren, x, y + lh * 0.08f, "Q", dim);
    m->arrow_at[0] = tab_count(m) > 1 ? (SDL_FRect){x - gap * 0.4f, y - lh * 0.1f, gap, lh} : (SDL_FRect){0};  /* menu_click */
    x += gap;
    for (int t = 0; t < tab_count(m); t++) {
        m->tab_at[t] = (SDL_FRect){0};  /* menu_click: where each tab is, none for a hidden one */
        if (only && t != m->tab) continue;
        const char *name = tab_name(m, t);
        float tw = width_of(tf, name);
        m->tab_at[t] = (SDL_FRect){x - gap * 0.5f, y - lh * 0.1f, tw + gap, lh};
        draw(tf, ren, x, y + (tf == &small ? lh * 0.08f : 0), name, t == m->tab ? gold : dim);
        if (t == m->tab) {
            SDL_SetRenderDrawColor(ren, 255, 210, 80, 255);
            SDL_RenderFillRect(ren, &(SDL_FRect){x, y + lh * 0.72f, tw, SDL_max(1.0f, lh * 0.05f)});
        }
        x += tw + gap;
    }
    if (tab_count(m) > 1) draw(&small, ren, x, y + lh * 0.08f, "E", dim);
    m->arrow_at[1] = tab_count(m) > 1 ? (SDL_FRect){x - gap * 0.4f, y - lh * 0.1f, gap, lh} : (SDL_FRect){0};
    for (int a = 2; a < 6; a++) m->arrow_at[a] = (SDL_FRect){0};  /* the player's and the value's, set below when drawn */
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 40);
    SDL_RenderFillRect(ren, &(SDL_FRect){box.x, y + lh * 0.95f, box.w, 1});

    /* the rows: as many as fit, scrolled to keep the picked one in view */
    const int count = rows_in(m, m->tab);
    int *line = &m->line[m->tab], *top = &m->top[m->tab];
    if (*line >= count) *line = 0;
    while (*line + 1 < count && caption_at(m, list, *line)) ++*line;  /* a tab opening on a heading: the row under it */
    const float first = y + lh * (controls ? 2.3f : 1.3f), bottom = box.y + box.h - lh * 1.1f;
    if (controls) {  /* the shown player and what plays it: < Player 2   Keyboard (second keys) + pad > */
        const int p = m->player;
        SDL_Gamepad *g = m->gamepads ? m->gamepads[p] : m->gamepad;
        const char *keyboard = p == 0 ? "Keyboard" : p == 1 && m->keys2 ? "Keyboard (second keys)" : NULL;
        char who[160];
        SDL_snprintf(who, sizeof who, "<  Player %d   %s%s%s  >", p + 1, keyboard ? keyboard : "", keyboard && g ? " + " : "",
                     g ? SDL_GetGamepadName(g) : keyboard ? "" : "no pad: press a button on a free one");
        draw(&text, ren, box.x + pad, y + lh * 1.3f + lh * 0.14f, who, white);
        const float aw = width_of(&text, "<  "), ay = y + lh * 1.3f;  /* "<" and ">" clickable (menu_click) */
        m->arrow_at[2] = (SDL_FRect){box.x + pad - aw * 0.5f, ay, aw * 1.5f, lh};
        m->arrow_at[3] = (SDL_FRect){box.x + pad + width_of(&text, who) - aw, ay, aw * 1.5f, lh};
    }
    /* under the list: two lines of help */
    const float help_h = side ? 0 : list >= 0 ? lh * 1.7f : drawn ? (bottom - first) * 0.45f : 0;
    const int rows = SDL_max(1, (int)((bottom - help_h - first) / lh));
    if (*line < *top) *top = *line;
    if (*line >= *top + rows) *top = *line - rows + 1;
    if (*top > count - rows) *top = SDL_max(0, count - rows);
    const float list_w = (side ? box.w * (drawn ? 0.5f : 0.58f) : box.w) - pad * 2 - lh * 0.3f;
    m->hit = (SDL_FRect){box.x + pad * 0.5f, first, list_w + pad * 0.5f, lh}, m->hit_rows = SDL_min(rows, count - *top);  /* menu_click */
    for (int i = *top; i < count && i < *top + rows; i++) {
        const float ry = first + (i - *top) * lh, ty = ry + lh * 0.14f;
        if (i == *line) {
            SDL_SetRenderDrawColor(ren, 255, 210, 80, 40);
            SDL_RenderFillRect(ren, &(SDL_FRect){box.x + pad * 0.5f, ry, list_w + pad * 0.5f, lh * 0.9f});
        }
        const SDL_Color c = i == *line ? gold : white;
        if (controls) {  /* the button, and its key on the right */
            char both[96];
            const SDL_Scancode *k = key_of(m, i);
            const char *kn = k && *k ? SDL_GetScancodeName(*k) : "-";
            if (m->pads) SDL_snprintf(both, sizeof both, "%s   %s", kn, pad_shown(m, *pad_of(m, i)));
            else SDL_strlcpy(both, kn, sizeof both);
            const char *key = m->listen == i + 1 ? "press..." : both;
            draw(&text, ren, box.x + pad, ty, m->buttons[i].label, c);
            draw(&text, ren, box.x + pad + list_w - width_of(&text, key), ty, key, c);
            continue;
        }
        if (list < 0) {
            draw(&text, ren, box.x + pad, ty, row_label(m, i), c);
            continue;
        }
        const SettingOption *o = option_at(m, list, i);
        if (setting_is_caption(o)) {  /* a heading, in gold, over a line */
            draw(&small, ren, box.x + pad * 0.5f, ty + lh * 0.12f, o->label, gold);
            SDL_SetRenderDrawColor(ren, 255, 210, 80, 60);
            SDL_RenderFillRect(ren, &(SDL_FRect){box.x + pad * 0.5f, ry + lh * 0.85f, list_w + pad * 0.5f, 1});
            continue;
        }
        const char *choices = m->now[list][i];
        char value[MENU_VALUE], name[64], shown[80];
        const int fixed = !choice(choices, 1, value, sizeof value, name, sizeof name);  /* one value or none: dimmed */
        const SDL_Color c2 = fixed ? dim : c;
        draw(&text, ren, box.x + pad, ty, o->label, c2);
        const char *current = m->value[list][i];
        int at = fixed && choice(choices, 0, value, sizeof value, name, sizeof name) ? 0 : index_of(choices, current);
        if (at >= 0) choice(choices, at, value, sizeof value, name, sizeof name);  /* one value: that one, whatever the file says */
        else SDL_strlcpy(name, current, sizeof name);  /* a value only the file has: as written */
        SDL_snprintf(shown, sizeof shown, i == *line && !fixed ? "<  %s  >" : "%s", name);
        const float room = list_w - width_of(&text, o->label) - lh * 0.5f;  /* no room beside the label: smaller */
        Font *vf = width_of(&text, shown) <= room ? &text : &small;
        const float vx = box.x + pad + list_w - width_of(vf, shown);
        draw(vf, ren, vx, ty + (vf == &small ? lh * 0.08f : 0), shown, c2);
        if (i == *line && !fixed) {  /* its "<" and ">" clickable (menu_click) */
            const float aw = width_of(vf, "<  ");
            m->arrow_at[4] = (SDL_FRect){vx - aw * 0.5f, ry, aw * 1.5f, lh};
            m->arrow_at[5] = (SDL_FRect){vx + width_of(vf, shown) - aw, ry, aw * 1.5f, lh};
        }
    }
    if (count > rows) {  /* the scroll bar */
        const float bx = box.x + pad + list_w + lh * 0.25f, track = rows * lh;
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 30);
        SDL_RenderFillRect(ren, &(SDL_FRect){bx, first, SDL_max(2.0f, lh * 0.08f), track});
        SDL_SetRenderDrawColor(ren, 255, 210, 80, 200);
        SDL_RenderFillRect(ren, &(SDL_FRect){bx, first + track * *top / count, SDL_max(2.0f, lh * 0.08f), track * rows / count});
    }
    if (list >= 0 && count) {  /* what the picked setting does, and why it can't change now */
        const SettingOption *o = option_at(m, list, *line);
        char help[1024];
        const char *why = m->why[list][*line];
        SDL_snprintf(help, sizeof help, "%s%s%s", why, *why ? ". " : "", o->help);
        const float step = lh * 0.55f;
        if (side) {
            const float px = box.x + pad + list_w + lh * 0.9f;
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 25);
            SDL_RenderFillRect(ren, &(SDL_FRect){px - lh * 0.4f, first, 1, bottom - first});
            draw(&text, ren, px, first + lh * 0.14f, o->label, white);
            draw_wrapped(&small, ren, px, first + lh * 1.1f, box.x + box.w - pad - px, step,
                         (int)((bottom - first - lh * 1.1f) / step), help, dim);
        } else {
            const float under = first + SDL_min(count, rows) * lh + lh * 0.3f;  /* the space the list leaves */
            draw_wrapped(&small, ren, box.x + pad, under, box.w - pad * 2, step, (int)((bottom - under) / step), help, dim);
        }
    }
    if (drawn) {  /* the picked button outlined, the held ones lit */
        const bool *held = SDL_GetKeyboardState(NULL);
        uint32_t lit = 0, pad_lit = 0;
        for (int i = 0; i < count; i++)
            if ((key_of(m, i) && *key_of(m, i) && held[*key_of(m, i)]) || (m->pads && m->gamepad && menu_pad_held(m->gamepad, *pad_of(m, i))))
                lit |= m->buttons[i].bit;
        for (int b = 0; m->gamepad && b <= MENU_RIGHT_TRIGGER; b++)
            if (menu_pad_name((SDL_GamepadButton)b) && menu_pad_held(m->gamepad, (SDL_GamepadButton)b)) pad_lit |= 1u << b;
        const float px = box.x + pad + list_w + lh * 0.9f;
        const SDL_FRect area = side ? (SDL_FRect){px, first, box.x + box.w - pad - px, bottom - first}
                                    : (SDL_FRect){box.x + pad, bottom - help_h + lh * 0.3f, box.w - pad * 2, help_h - lh * 0.3f};
        /* the console's pad, then the player's under it, one line between the picked buttons */
        SDL_FRect top = area, under = area;
        if (m->pads) top.h = area.h * 0.48f, under.y = area.y + area.h * 0.52f, under.h = area.h * 0.48f;
        SDL_FPoint from = {-1, -1}, to = {-1, -1};
        draw_pad(m, ren, m->pad, top, m->buttons[*line].bit, lit, console_label, 1, &from);
        if (m->pads) {
            draw_pad(m, ren, GAMEPAD, under, *pad_of(m, *line) < 0 ? 0 : 1u << *pad_of(m, *line), pad_lit, gamepad_label, 0, &to);
            if (from.x >= 0 && to.x >= 0) {
                SDL_SetRenderDrawColor(ren, 255, 210, 80, 220);
                for (float d = -1; d <= 1; d++) SDL_RenderLine(ren, from.x + d, from.y, to.x + d, to.y);
            }
        }
    }
    const char *help = m->status[0] ? m->status
                       : controls  ? "Up/Down: pick   Left/Right: player   Enter: set   Q/E: tab   Esc: back"
                       : list >= 0 ? (m->start ? "Up/Down: pick   Left/Right: change   Q/E: tab   For every system"
                                               : "Up/Down: pick   Left/Right: change   Q/E: tab   Esc: back")
                       : m->choices ? "Up/Down: pick   Enter or click: open the game as this system"
                       : m->start  ? "Up/Down: pick   Enter or click: do   or drop a game on this window"
                                   : "Up/Down: pick   Enter: do   Q/E: tab   Esc: back";
    draw(&small, ren, box.x + pad, box.y + box.h - lh * 0.8f, help, m->status[0] ? gold : dim);
}

void menu_free(void) {
    if (text.atlas) SDL_DestroyTexture(text.atlas);
    if (small.atlas) SDL_DestroyTexture(small.atlas);
    if (osd.atlas) SDL_DestroyTexture(osd.atlas);
    text = small = osd = (Font){0};
}

void menu_lines(SDL_Renderer *ren, const SDL_FRect *area, const char *const *lines) {
    int px = (int)SDL_clamp(area->h / 24, 12, 32);  /* about 10 lines of a picture */
    if (!osd.pixels) font_size(&osd, ren, px);
    float widest = 0;  /* at px, from the size packed now: the atlas is packed once per size */
    for (int i = 0; osd.pixels && lines[i]; i++) widest = SDL_max(widest, width_of(&osd, lines[i]) * px / osd.pixels);
    if (widest > area->w - 16)  /* a long line (a halt message): smaller, to fit */
        px = SDL_max(8, (int)(px * (area->w - 16) / widest));
    font_size(&osd, ren, px);
    for (int i = 0; lines[i]; i++) {
        const float x = area->x + 8, y = area->y + 8 + i * px * 1.25f;
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 160);
        SDL_RenderFillRect(ren, &(SDL_FRect){x - px * 0.3f, y, width_of(&osd, lines[i]) + px * 0.6f, px * 1.25f});
        draw(&osd, ren, x, y + px * 0.1f, lines[i], (SDL_Color){255, 255, 255, 255});
    }
}
