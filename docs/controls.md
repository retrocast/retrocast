# Controls and settings

The same in every window program: `retrocast` and recompiled games.

## Keyboard (player 1)

| Key | Pad button |
|---|---|
| Arrow keys | D-pad |
| X, Z | A, B |
| S, A | X, Y |
| Q, W | L, R |
| I, K, J, L | C up, down, left, right (Nintendo 64) |
| Enter, Right Shift | Start, Select |

| Key | Does |
|---|---|
| Esc | the menu (pause, states, reset, quit, settings) |
| F2, F4 | save and load state (one slot, `ROM.state.png`: a picture of the game, the state inside) |
| F5 | reset |
| F10 | on-screen stats on or off (the `osd` setting, for gamepads) |
| F11 or Alt+Enter | fullscreen on or off |

Other keys, gamepad buttons and players are set in the menu's Controls tab.

## Gamepads

Pads go to players 1-4 in the order connected, and can be plugged in at any
time. Players 3 and 4 play where the game has them (CPS-1, CPS-2, PC Engine, Atari 2600 paddles).

| Pad | Is |
|---|---|
| D-pad or left stick | directions |
| Right stick | the C buttons (Nintendo 64) |
| East, South | A, B |
| North, West | X, Y |
| Shoulders | L, R |
| Back, Start | Select, Start |
| Select + Start | the menu |

## Each system's buttons

| System | Its buttons on the pad above |
|---|---|
| NES, Game Boy | A, B, Select, Start |
| Genesis | A on Y, B on B, C on A, X on L, Y on X, Z on R, Mode on Select |
| Master System | 1 on B, 2 on A, Pause on Start |
| PC Engine | I on A, II on B, Run on Start, III-VI on Y, L, X, R |
| Super Nintendo | each on its own name |
| SG-1000 | 1 on B, 2 on A, Pause on Start |
| ColecoVision | left on B, right on A; keypad 1, 2, 3, 4, * and # on Start, Select, X, Y, L, R; every digit on the keyboard |
| MSX | Space (trigger A) on B, M (trigger B) on A, F1 on Start, F5 on Select, Return on X, Esc on Y |
| Atari 2600 | fire on A; console reset on Start, select on Select |
| Atari 7800 | 1 on B, 2 on A, Reset on Start, Select on Select, Pause on X or Y |
| Atari 5200 | upper fire on A, lower on B, Start, Pause on Select, * and # on L and R, Reset on X or Y, digits on the keyboard |
| CPS-1, CPS-2 | buttons 1-3 on B, A, X, 4-6 on Y, L, R; coin on Select; Start |
| Nintendo 64 | A on B, B on Y, Z on L, L on Select, R, Start; the arrows and the D-pad move its stick, or its D-pad in games such as Kirby 64 (`arrows`) |
| Neo Geo | A on B, B on A, C on X, D on Y; coin on Select; Start |

## The menu

Esc (Select + Start on a pad) pauses the game and opens the menu.

| Tab | Holds |
|---|---|
| Game | resume, save and load state, reset, quit |
| *the system's name* | that system's settings |
| Controls | each button, with the console's pad drawn beside it |
| Video | scale, shader, GPU driver, on-screen stats, fullscreen, pixel shape, window size |

| Key | Pad | Does |
|---|---|---|
| Up, Down | D-pad | pick |
| Left, Right | D-pad | change a setting |
| Enter | A | do |
| Q, E | L, R | switch tabs |
| Esc | B | back |

Some settings apply at once (scale, shader, fullscreen, `cpu_speed`, the
Game Boy palette, the NES sprite limit); the rest say "when the game is
opened again". A setting with only one possible value for this game is
dimmed, with the reason.

### The Controls tab

- **Set a button:** pick its row, press Enter, then a key or a pad button
  (Esc keeps the old one). A button that had it takes the old one. Esc, F2,
  F4, F5, F10, F11 and the pad's guide button can't be given.
- **Gamepads** use one map for every pad, by position (South, East, ...);
  the pad's own labels are shown.
- **Players:** Left and Right pick one. Player 2 has a second set of keys,
  empty until set; players 3 and 4 play on pads. On this tab, pressing a
  button on a free pad gives it to the shown player.

## The settings file

`retrocast` keeps its settings in `retrocast.ini`: `[retrocast]` holds the
window's settings for every system (the start screen's Settings tab), and a
section per system (`[nes]`, `[gb]`, ...) its own settings and controls. A
window setting in a system's section overrides `[retrocast]` for that system
(a game's Video tab; "Global (...)" there means none). The file is next to
the program while `portable.txt` is there, else in your user folder
(Windows: `%APPDATA%\retrocast`). A recompiled game has its own file next to
it (`game_one.ini`), without sections. Either is written with defaults and
comments on first run.
The menu saves to it at once, keeping your other lines and comments, and
you can edit it by hand (then restart the game):

```
# scale: How the picture fills the window or screen: fit = as large as possible,
# aspect ratio kept; integer = whole multiples only, sharpest pixels, may
# leave a border; stretch = fill everything, aspect ratio not kept.
# values: fit integer stretch
scale = fit
```

`shader = none` (the plain pixels), `sharp` (smooth edges, sharp pixels),
`crt` (scanlines and an RGB mask), `lcd` (a pixel grid), `crt_lottes`
(an arcade monitor with bloom and a slight curve), `crt_geom` (a curved
tube), `zfast_crt` (a light, flat CRT) or `omniscale` (edges smoothed into
diagonals and curves; best on 8-bit systems and handhelds) draws the
picture through a GPU shader. The three CRTs by name are ported from
RetroArch's shaders, OmniScale from SameBoy's. A shader
needs the GPU renderer: `gpu_driver = auto` lets SDL pick (Direct3D 12 on
Windows), or name `direct3d12`, `vulkan` or `metal`; one that can't start
falls back to auto. Without a GPU the window draws plain pixels. A shader
works on the game's own pixels: where a system draws each one as a block
(SNES 2x2, PC Engine 2 to 4 wide, the Atari 7800's 160 modes 2 wide), the
window finds the block in each frame and shrinks the picture to it first;
a hi-res or interlaced SNES frame keeps its full detail. The CRT
and LCD looks show at 3x and up. `crt_lottes`, `crt_geom` and `omniscale` are
the heavy ones: on very weak graphics, such as a desktop processor's
display-only GPU, they can't keep 60 frames a second above 1080p (measured in
the [verification log](verification-log.md)). States, recordings and headless runs never pass
through a shader.

Controls are saved as `key_<button> = <key>`, `key2_<button>` (player 2),
`pad_<button> = south` (or `east`, `leftshoulder`, `lefttrigger`, `back`,
`dpup`, ..., `none`) and `playerN = <pad GUID>`, in lower case with `_` for spaces
(`key_button_1 = Z`). Each system's own settings are in its README; a few,
like the Neo Geo's `bios` and the PC Engine's `system_card`, can only be set in the file.

## States, recordings and crashes

- **Save states** load across builds of the same version: a state saved in
  `retrocast` loads in the recompiled game, and the other way round.
- **Recordings:** `retrocast game.nes --record run.rcin`, then
  `--replay run.rcin` (live input takes over at the end). A recording
  from another system is refused.
- **A jammed CPU** (a crash on real hardware too) leaves the last picture
  with a message: F5 resets, F4 loads a state.
