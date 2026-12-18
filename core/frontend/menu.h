/* The window's pause menu (sdl3_main.c): drawn over the paused game at the
 * window's own pixel size, in Roboto (font/, embedded) with stb_truetype.
 * Tabs: Game (resume, states, reset, quit), the system's settings
 * (System.settings, with each one's help), Controls (a keyboard key for each
 * of the pad's buttons and its gamepad button, both pads drawn and joined: the picked one outlined, the held ones
 * lit) and Video (the
 * frontend's: settings_options). A change is written to the settings file at
 * once (settings_set; a key as key_<button> = <SDL scancode name>); the file
 * stays what the settings are. The frontend opens it (Esc), feeds it keys and does
 * what it returns. With start set (no game yet) it is the start screen: Open game... and Quit.
 * Rows can be clicked (menu_click). */
#ifndef CORE_MENU_H
#define CORE_MENU_H

#include <SDL3/SDL.h>

#include "settings.h"
#include "system.h"

typedef enum { MENU_NONE, MENU_RESUME, MENU_SAVE, MENU_LOAD, MENU_RESET, MENU_QUIT,
               MENU_SET /* a setting changed (in the file now): changed, changed_value */,
               MENU_OPEN /* pick a game (Open game...) */,
               MENU_PICK /* choices, or a recent game: picked (-1: Cancel) */ } MenuAction;

enum { MENU_OPTIONS = 24, MENU_VALUE = 48, MENU_CHOICES = 1024, MENU_WHY = 96 };

typedef struct {
    /* set once by the frontend */
    const char *heading;              /* the game, at the top */
    const char *system_name;          /* the system's tab */
    const SettingOption *system;      /* its settings (System.settings); the ones with a label and values get a tab */
    const char *ini;                  /* the settings file */
    const char *section;              /* and its section (retrocast: the system's), or NULL */
    /* System.choices_now: a setting's values for this game and its files, or NULL */
    const char *(*choices_now)(const char *key, char *buf, size_t size, char *why, size_t why_size);
    int replaying;                    /* a recording is playing: live settings are refused (it alone drives the game) */
    const PadButton *buttons;         /* the Controls tab's rows */
    const PadShape *pad;              /* and the pad drawn beside them, or NULL */
    SDL_Scancode *keys;               /* player 1's key for each PAD_* bit (by its index): the frontend's, changed here */
    SDL_GamepadButton *pads;          /* and the gamepad button (by position), or NULL */
    SDL_Gamepad *gamepad;             /* the shown player's pad, or NULL: its labels, the buttons held */
    SDL_Scancode *keys2;              /* player 2's keys (key2_<button>; none: SDL_SCANCODE_UNKNOWN), or NULL */
    SDL_Gamepad **gamepads;           /* the frontend's pads by player (4), or NULL */
    char (*remembered)[40];           /* by player: its pad's GUID (playerN in the file), or NULL */
    int players;                      /* the game's players: the Controls tab shows one (Left/Right) */
    int start;                        /* no game yet: Open game..., the recent games (MENU_PICK: picked), Quit */
    const char *const *recent;        /* and their names, nrecent of them */
    int nrecent;
    int games;                        /* games can be opened (retrocast, not a recompiled game): Open game... too */
    const char *const *choices;       /* set: only these and Cancel, under the heading (which system a game is) */
    int nchoices, picked;             /* how many; MENU_PICK: which (-1: Cancel) */
    SDL_FRect hit;                    /* menu_draw's: the first row, in render pixels */
    int hit_rows;                     /* and how many are shown */
    SDL_FRect tab_at[4];              /* and the tabs */
    SDL_FRect arrow_at[6];            /* and the arrows: Q, E, the player's < and >, the picked value's */
    int player;                       /* which, from 0 */
    /* the menu's own */
    int open, tab, line[4], top[4];
    int listen;                       /* Controls: the next key is for this row + 1 */
    int count[2], index[2][MENU_OPTIONS];     /* the system's and the frontend's settings shown: where in their table */
    char value[2][MENU_OPTIONS][MENU_VALUE];  /* and their values, as in the file, */
    char now[2][MENU_OPTIONS][MENU_CHOICES];  /* the values each can take now, */
    char why[2][MENU_OPTIONS][MENU_WHY];      /* and why not, when it can take only one */
    char status[160];                 /* what the last action did, at the bottom */
    const SettingOption *changed;     /* MENU_SET: this one, */
    char changed_value[MENU_VALUE];   /* set to this */
} Menu;

/* Open it: the Game tab, the values read from the file. */
void menu_show(Menu *m);
/* After a change the system took (MENU_SET): the values each setting can take now. */
void menu_refresh(Menu *m);
/* A key while open: Up/Down pick, Left/Right change a value, Q/E (or
 * Tab, Page Up/Down) the tab, Enter does (Controls: waits for the
 * button's new key; Esc stops waiting). The action, for the frontend. */
MenuAction menu_key(Menu *m, SDL_Keycode key);
/* A gamepad button (of pad which) while open: when the Controls tab waits
 * for a button, the picked row's; on the tab, a free pad (one in a player's
 * place the game doesn't read) goes to the shown player. 1: taken; 0: the
 * frontend takes it as a key. */
int menu_pad(Menu *m, SDL_JoystickID which, SDL_GamepadButton button);
/* A button's key and gamepad button in the settings file ("key_start",
 * "pad_start"), into out. */
void menu_key_setting(const PadButton *b, char *out, size_t size);
void menu_setting_name(const char *prefix, const PadButton *b, char *out, size_t size);  /* "key2_" ... */
void menu_pad_setting(const PadButton *b, char *out, size_t size);
/* The triggers, which SDL has as axes, as two more buttons: held past halfway. */
#define MENU_LEFT_TRIGGER ((SDL_GamepadButton)SDL_GAMEPAD_BUTTON_COUNT)
#define MENU_RIGHT_TRIGGER ((SDL_GamepadButton)(SDL_GAMEPAD_BUTTON_COUNT + 1))
enum { MENU_TRIGGER_HELD = 16000 };
bool menu_pad_held(SDL_Gamepad *g, SDL_GamepadButton b);
/* A gamepad button as the file has it ("south", "leftshoulder"), and back
 * (SDL_GAMEPAD_BUTTON_INVALID: not one a button can take). */
const char *menu_pad_name(SDL_GamepadButton b);
SDL_GamepadButton menu_pad_from_name(const char *name);
/* The mouse at x, y (render pixels: SDL_ConvertEventToRenderCoordinates) while open: over a row, that row is
 * picked; pressed (press), a tab is opened, or the key it stands for returned for the frontend to give menu_key:
 * Enter on a row, Q or E on those arrows, Left or Right on the player's and a value's. 0: nothing more. */
SDL_Keycode menu_click(Menu *m, float x, float y, int press);
/* Over whatever the renderer holds, before SDL_RenderPresent. */
void menu_draw(Menu *m, SDL_Renderer *ren);
/* Quitting: the font's textures. */
void menu_free(void);
/* Lines of text (NULL-terminated) over the top left of `area` (the
 * picture), on dark boxes, in the menu's font at a size that follows
 * the picture: the on-screen stats, messages, a halt. */
void menu_lines(SDL_Renderer *ren, const SDL_FRect *area, const char *const *lines);

#endif
