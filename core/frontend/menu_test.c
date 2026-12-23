/* menu_test [DIR]: the menu's Controls tab as the window drives it
 * (menu_key): a button's setting name, setting a key, the swap, Esc keeping
 * the old key, the window's own keys refused, and the settings file it
 * writes, in DIR (default: the current one). Exit 1 on a failure. */
#include "menu.h"

#include <stdio.h>
#include <string.h>

static const SettingOption NONE[] = {{NULL, NULL, NULL, NULL, NULL, 0}};
static const SettingOption LIVE[] = {
    {"switch", "Switch", "a=A|b=B", "a", "A live setting", 1},
    {NULL, NULL, NULL, NULL, NULL, 0}
};
static const SettingOption GROUPED[] = {
    SETTING_CAPTION("First"),
    {"one", "One", "a=A|b=B", "a", "", 1},
    SETTING_CAPTION("Second"),
    {"two", "Two", "a=A|b=B", "a", "", 1},
    {NULL, NULL, NULL, NULL, NULL, 0}
};
static const PadButton BUTTONS[] = {{PAD_A, "A"}, {PAD_B, "B"}, {PAD_X, "Button 1"}, {PAD_L, "*"}, {PAD_R, "#"}, {0, NULL}};

int main(int argc, char **argv) {
    char path[1024], name[32], value[64];
    snprintf(path, sizeof path, "%s/menu_test.ini", argc > 1 ? argv[1] : ".");
    remove(path);
    int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

    /* setting names: lower case, a space as _, * and # spelled out (# starts a comment) */
    menu_key_setting(&BUTTONS[0], name, sizeof name);
    CHECK(!strcmp(name, "key_a"));
    menu_key_setting(&BUTTONS[2], name, sizeof name);
    CHECK(!strcmp(name, "key_button_1"));
    menu_key_setting(&BUTTONS[3], name, sizeof name);
    CHECK(!strcmp(name, "key_star"));
    menu_key_setting(&BUTTONS[4], name, sizeof name);
    CHECK(!strcmp(name, "key_hash"));

    SDL_Scancode keys[PAD_COUNT] = {0};
    keys[0] = SDL_SCANCODE_X, keys[1] = SDL_SCANCODE_Z;  /* PAD_A, PAD_B */
    keys[SDL_MostSignificantBitIndex32(PAD_X)] = SDL_SCANCODE_S;
    Menu m = {.heading = "test", .system_name = "Test", .system = NONE, .ini = path, .buttons = BUTTONS, .keys = keys};
    menu_show(&m);
    menu_key(&m, SDLK_E);  /* Game, then Controls (no system tab: it has no settings) */
    CHECK(m.tab == 1);

    menu_key(&m, SDLK_RETURN);  /* row 0 (A) waits for a key */
    CHECK(m.listen == 1);
    menu_key(&m, SDLK_C);
    CHECK(keys[0] == SDL_SCANCODE_C && !m.listen);
    CHECK(settings_value(path, NULL, NONE, "key_a", value, sizeof value) && !strcmp(value, "C"));

    menu_key(&m, SDLK_RETURN), menu_key(&m, SDLK_Z);  /* A takes B's key: B gets A's old one */
    CHECK(keys[0] == SDL_SCANCODE_Z && keys[1] == SDL_SCANCODE_C);
    CHECK(settings_value(path, NULL, NONE, "key_b", value, sizeof value) && !strcmp(value, "C"));

    menu_key(&m, SDLK_RETURN), menu_key(&m, SDLK_ESCAPE);  /* Esc: the old key stays, still open */
    CHECK(keys[0] == SDL_SCANCODE_Z && !m.listen && m.open);

    const SDL_Keycode window[] = {SDLK_F2, SDLK_F4, SDLK_F5, SDLK_F10, SDLK_F11};
    for (size_t i = 0; i < sizeof window / sizeof *window; i++) {
        menu_key(&m, SDLK_RETURN), menu_key(&m, window[i]);
        CHECK(keys[0] == SDL_SCANCODE_Z && strstr(m.status, "window's own"));
    }
    menu_key(&m, SDLK_DOWN), menu_key(&m, SDLK_DOWN);  /* Button 1 */
    menu_key(&m, SDLK_RETURN), menu_key(&m, SDLK_Q);  /* Q switches tabs, but here it is a key to give */
    CHECK(keys[SDL_MostSignificantBitIndex32(PAD_X)] == SDL_SCANCODE_Q && m.tab == 1);
    CHECK(settings_value(path, NULL, NONE, "key_button_1", value, sizeof value) && !strcmp(value, "Q"));

    /* a button's key picks its row; the menu's own keys keep their meaning */
    menu_key(&m, SDLK_C);  /* B's */
    CHECK(m.line[1] == 1 && !m.listen);
    menu_key(&m, SDLK_DOWN);
    CHECK(m.line[1] == 2);

    /* gamepad buttons by position: Enter, then a pad button; a swap; the guide refused */
    SDL_GamepadButton pads[PAD_COUNT] = {0};
    pads[0] = SDL_GAMEPAD_BUTTON_EAST, pads[1] = SDL_GAMEPAD_BUTTON_SOUTH;
    m.pads = pads;
    m.line[1] = 0;
    CHECK(!menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_WEST));  /* not waiting: the frontend's */
    menu_key(&m, SDLK_RETURN);
    CHECK(menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_WEST) && pads[0] == SDL_GAMEPAD_BUTTON_WEST && !m.listen);
    CHECK(settings_value(path, NULL, NONE, "pad_a", value, sizeof value) && !strcmp(value, "west"));
    menu_key(&m, SDLK_RETURN), menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_SOUTH);  /* B's: B gets West */
    CHECK(pads[0] == SDL_GAMEPAD_BUTTON_SOUTH && pads[1] == SDL_GAMEPAD_BUTTON_WEST);
    CHECK(settings_value(path, NULL, NONE, "pad_b", value, sizeof value) && !strcmp(value, "west"));
    pads[0] = SDL_GAMEPAD_BUTTON_INVALID;  /* A on no button takes B's: B has none */
    menu_key(&m, SDLK_RETURN), menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_WEST);
    CHECK(pads[0] == SDL_GAMEPAD_BUTTON_WEST && pads[1] == SDL_GAMEPAD_BUTTON_INVALID);
    CHECK(settings_value(path, NULL, NONE, "pad_b", value, sizeof value) && !strcmp(value, "none"));
    pads[0] = SDL_GAMEPAD_BUTTON_SOUTH;
    menu_key(&m, SDLK_RETURN), menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_GUIDE);
    CHECK(pads[0] == SDL_GAMEPAD_BUTTON_SOUTH && strstr(m.status, "system's"));
    menu_pad_setting(&BUTTONS[2], name, sizeof name);
    CHECK(!strcmp(name, "pad_button_1"));
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_MISC1; b++)  /* every name reads back */
        if (menu_pad_name((SDL_GamepadButton)b)) CHECK(menu_pad_from_name(menu_pad_name((SDL_GamepadButton)b)) == b);
    CHECK(menu_pad_from_name("lefttrigger") == MENU_LEFT_TRIGGER && menu_pad_from_name("righttrigger") == MENU_RIGHT_TRIGGER);
    menu_key(&m, SDLK_RETURN), menu_pad(&m, 0, MENU_RIGHT_TRIGGER);  /* A on the right trigger */
    CHECK(pads[0] == MENU_RIGHT_TRIGGER && settings_value(path, NULL, NONE, "pad_a", value, sizeof value) && !strcmp(value, "righttrigger"));
    CHECK(menu_pad_from_name("guide") == SDL_GAMEPAD_BUTTON_INVALID && menu_pad_from_name("x") == SDL_GAMEPAD_BUTTON_INVALID);
    m.line[1] = 0;

    /* players: Left/Right; player 2's own keys (key2_); players 3 and 4 on pads only */
    SDL_Scancode keys2[PAD_COUNT] = {0};
    m.keys2 = keys2, m.players = 4, m.line[1] = 0, m.status[0] = 0;
    menu_key(&m, SDLK_RIGHT);
    CHECK(m.player == 1);
    menu_key(&m, SDLK_RETURN), menu_key(&m, SDLK_K);
    CHECK(keys2[0] == SDL_SCANCODE_K && keys[0] != SDL_SCANCODE_K);
    CHECK(settings_value(path, NULL, NONE, "key2_a", value, sizeof value) && !strcmp(value, "K"));
    menu_key(&m, SDLK_RIGHT), menu_key(&m, SDLK_RETURN), menu_key(&m, SDLK_J);  /* player 3 */
    CHECK(m.player == 2 && strstr(m.status, "gamepad only"));
    menu_key(&m, SDLK_RETURN);  /* a pad button it takes */
    CHECK(menu_pad(&m, 0, SDL_GAMEPAD_BUTTON_NORTH) && pads[0] == SDL_GAMEPAD_BUTTON_NORTH);
    menu_key(&m, SDLK_LEFT), menu_key(&m, SDLK_LEFT), menu_key(&m, SDLK_LEFT);  /* round: player 4 */
    CHECK(m.player == 3);
    m.players = 2, m.player = 0;
    menu_key(&m, SDLK_LEFT);
    CHECK(m.player == 1);
    m.player = 0;

    /* the pad drawn: the picked button outlined in gold around its shape */
    static const PadShape PAD[] = {{0, 0, 0, 100, 50, 4}, PAD_ROUND(PAD_A, 30, 25, 20), PAD_ROUND(PAD_B, 70, 25, 20), {0}};
    m.pad = PAD;
    SDL_Surface *s = SDL_CreateSurface(1280, 720, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *ren = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    CHECK(ren != NULL);
    if (ren) {
        int gold[2] = {0};
        for (int pick = 0; pick < 2; pick++) {
            m.line[1] = pick;
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
            SDL_RenderClear(ren);
            menu_draw(&m, ren);
            SDL_RenderPresent(ren);
            for (int y = 0; y < s->h; y++)  /* gold pixels right of the list (the pad's side) */
                for (int x = s->w * 3 / 5; x < s->w; x++) {
                    const Uint8 *p = (const Uint8 *)s->pixels + y * s->pitch + x * 4;
                    gold[pick] += p[0] > 200 && p[1] > 150 && p[2] < 120;
                }
        }
        CHECK(gold[0] > 50 && gold[1] > 50);  /* an outline each time */
        SDL_DestroyRenderer(ren);
    }
    SDL_DestroySurface(s);

    /* a live setting is refused while a recording plays (it alone drives the game), and taken after */
    Menu live = {.heading = "test", .system_name = "Test", .system = LIVE, .ini = path, .buttons = BUTTONS, .keys = keys, .replaying = 1};
    menu_show(&live);
    menu_key(&live, SDLK_E);  /* the system's tab */
    CHECK(menu_key(&live, SDLK_RIGHT) == MENU_NONE && strstr(live.status, "not during a replay"));
    CHECK(!settings_in(path, NULL, "switch", value, sizeof value));  /* nothing written */
    live.replaying = 0;
    CHECK(menu_key(&live, SDLK_RIGHT) == MENU_SET && !strcmp(live.changed_value, "b"));

    /* headings: rows the cursor passes over, never set, never in the file */
    Menu grouped = {.heading = "test", .system_name = "Test", .system = GROUPED, .ini = path, .buttons = BUTTONS, .keys = keys};
    menu_show(&grouped);
    CHECK(grouped.count[0] == 4);
    menu_key(&grouped, SDLK_E);  /* the system's tab: on One, under the first heading */
    CHECK(menu_key(&grouped, SDLK_RIGHT) == MENU_SET && !strcmp(grouped.changed->key, "one"));
    menu_key(&grouped, SDLK_DOWN);  /* past Second */
    CHECK(menu_key(&grouped, SDLK_RIGHT) == MENU_SET && !strcmp(grouped.changed->key, "two"));
    menu_key(&grouped, SDLK_DOWN);  /* wraps past First, to One */
    CHECK(menu_key(&grouped, SDLK_RIGHT) == MENU_SET && !strcmp(grouped.changed->key, "one"));
    menu_key(&grouped, SDLK_UP);  /* back past First, wrapping to Two */
    CHECK(menu_key(&grouped, SDLK_RIGHT) == MENU_SET && !strcmp(grouped.changed->key, "two"));
    menu_free();

    remove(path);
    if (failures) return 1;
    puts("menu: all checks passed");
    return 0;
}
