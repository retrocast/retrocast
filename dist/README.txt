retrocast - static recompiler for NES, Famicom Disk System, Game Boy, Game Boy Color,
Genesis / Mega Drive, Atari 2600, 5200 and 7800, Master System, Game Gear, PC Engine /
TurboGrafx-16, SG-1000, ColecoVision, MSX, Super Nintendo, Nintendo 64, Neo Geo and
Capcom arcade games (CPS-1 and CPS-2)
https://github.com/retrocast/retrocast

No games are included. Use your own legally dumped games (.nes, .fds, .gb, .gbc,
.md, .a26, .sms, .gg, .pce, .a78, .a52, .sg, .sc, .col, .rom, .sfc, .smc, .z64, .v64,
.n64; CPS-1: the game's .zip as MAME and FBNeo name it).


WHAT IS IN HERE

  retrocast       Plays a game of any system below in the built-in
                  interpreter. Double-click it and pick a game (Open game...,
                  or drop the game on its window), drop a game on the
                  program, or: retrocast path/to/game. While a game plays,
                  dropping another on the window, or Open game... in the
                  menu (Esc), switches to it. When the file does not say
                  which system it is for, retrocast asks.
                  The system is read from the file itself (its header);
                  --system nes|gb|md|a26|sms|gg|pce|a78|a52|sg|col|msx|snes|n64
                  picks one when the file does not say (games without a header: name Atari
                  ones .a26, .a78 or .a52 and HuCards .pce;
                  Sega 8-bit games without one: .sms or .gg).

  retrocast --headless
                  retrocast without a window, for scripts: the game
                  from power-on for --frames N (no input, --replay a
                  recording, --play [SEED] the system's scripted play, or
                  --press F:BITS buttons held 6 frames from frame F), the
                  last picture to --ppm, the sound to --wav,
                  settings with --set KEY=VALUE, states with --load/--save.
                  Prints the system, the frames run and the picture's colours.

                  CPS-1, CPS-2 and Neo Geo games are their MAME set ZIPs:
                  keep the set's parents' ZIPs beside it, with qsound.zip
                  (CPS-2) or neogeo.zip (Neo Geo, the BIOS).

  recompilers/
                  One recompiler per system: turns a game into C source.
                  The kit below builds and runs its own; these are for
                  running by hand. Run one without arguments for its options.

    System                     Recompiler
    NES, Famicom Disk System   nesrecomp
    Game Boy, Game Boy Color   gbrecomp
    Genesis / Mega Drive       genesisrecomp
    Atari 2600                 atari2600recomp
    Master System, Game Gear   smsrecomp
    CPS-1                      cps1recomp
    CPS-2                      cps2recomp
    Neo Geo MVS and AES        neogeorecomp
    PC Engine / TurboGrafx-16  pcerecomp
    Atari 7800                 atari7800recomp
    Atari 5200                 atari5200recomp
    SG-1000, ColecoVision      sgrecomp
    MSX                        msxrecomp
    Super Nintendo             snesrecomp
    Nintendo 64                n64recomp

    The Neo Geo also runs as the AES home console: mode = aes in [neogeo]
    (beside retrocast), or --set mode=aes with retrocast --headless. It needs aes.zip
    (the AES BIOS) beside the set, and no neogeo.zip; games save to the memory
    card, aes.card in the same folder. A recompiled game built from a folder with
    aes.zip carries the AES BIOS too; with only aes.zip it is built for the AES.

    Busy scenes slow down as on the hardware. On the 68000 systems (Genesis,
    CPS-1, CPS-2, Neo Geo), cpu_speed = 150 in the system's section ([genesis],
    [cps1], [cps2], [neogeo]; 100 to 400 percent; --set cpu_speed=150
    with retrocast --headless) runs the 68000 faster, recompiled games too; a game timed to the
    CPU may then run wrong.

  kit/            Everything needed to build a recompiled game into a
                  native program (see below), with SDL3 prebuilt.

On macOS, remove the download quarantine once before the first run:
  xattr -dr com.apple.quarantine retrocast-*


PLAYING

Keyboard: arrows, X = A, Z = B, (S = X, A = Y, Q = L, W = R for pads
that have them), Enter = Start, Right Shift = Select,
F5 = reset, F2 / F4 = save / load state (a later version may refuse an older
version's states; the game's own saves are kept), F6 = next disk side (FDS),
F10 = on-screen stats, F11 or Alt+Enter = fullscreen, Esc = the menu (the game
pauses: resume, save and load state, reset, quit; the settings, saved to
retrocast.ini at once).
Gamepads work too: players 1-4 in the order connected (3 and 4 in the
CPS-1, CPS-2 and PC Engine games that have them). Select+Start opens the menu: the D-pad
moves, A changes or does, B or Start goes back, L and R switch tabs.
Other keys and pad buttons: the menu's Controls tab. Pick a button, Enter,
then press a key or a pad button (Esc keeps the old one); the console's pad
and yours are drawn, joined at the picked button. Left/Right picks the
player: player 2 can have a second set of keys, and a button pressed there
on a spare pad gives it to that player. Saved in the system's section
(key_<button>, key2_<button>, pad_<button>, playerN).
Genesis pad: A, B, C = keyboard A, Z, X (gamepad West, South, East);
X, Y, Z = Q, S, W (left shoulder, North, right shoulder); Mode = Right Shift.
Master System pad: button 1 = Z, button 2 = X, Pause = Enter.
PC Engine pad: I = X, II = Z, Run = Enter, Select = Right Shift; Street Fighter
II' has six buttons: III, IV, V, VI = A, Q, S, W.
Atari 7800: button 1 = Z, button 2 = X, Reset = Enter, Select = Right Shift,
Pause = A or S.
Atari 5200 (a gamepad's left stick is analog, as the console's; games such as
Missile Command, Kaboom!, Super Breakout and Decathlon need it, the D-pad only pushes it all the way;
stick_response in [atari5200] sets how fine it is near the centre): upper fire = X, lower fire = Z, Start = Enter, Pause = Right Shift,
* and # = Q and W, Reset = A or S, the keypad's digits = 0-9.
SG-1000: button 1 = Z, button 2 = X, Pause = Enter.
ColecoVision: the left and right buttons = Z and X; the keypad's 1, 2, 3, 4, *
and # = Enter, Right Shift, S, A, Q and W, and every digit on the keyboard's.
MSX: the pad is joystick 1 and the cursor keys; Z = Space (trigger A), X = M
(trigger B), Enter = F1, Right Shift = F5; the keyboard's letters, digits,
Space, Return, Esc and Backspace type on the MSX's.
Super Nintendo: B, A = Z, X (gamepad South, East); Y, X = A, S (West, North);
L, R = Q, W (shoulders); Start = Enter; Select = Right Shift.
Nintendo 64: the stick = the arrows (a gamepad's left stick; its D-pad is the
stick too; in games such as Kirby 64 the arrows and the D-pad are its D-pad:
arrows in [n64]); A, B = Z, A (South,
West); Z, R = Q, W (shoulders); C up, down, left, right = I, K, J, L (right
stick); Start = Enter; L = Right Shift (Back).
CPS-1: buttons 1, 2, 3 = Z, X, S (gamepad South, East, North); a coin =
Right Shift (Back); Start = Enter; Street Fighter II's kicks = A, Q, W;
Forgotten Worlds' dial = Q, W.
Settings are in retrocast.ini. Its [retrocast] section holds the window and
picture settings shared by every system (scale, shader, gpu_driver, osd,
fullscreen, aspect, window_scale); a section per system ([nes], [gb], [genesis], [atari2600],
[mastersystem], [gamegear], [cps1], [cps2], [neogeo], [pce], [atari7800],
[atari5200], [sg1000], [colecovision], [msx], [snes], [n64]) holds its own, each written on first use with every setting's
help. A shared setting written in a system's section applies to that system
alone. The menu changes them and writes the file at once: the start screen's
Settings tab the shared ones, a game's Video tab (Esc) that system's, where
"Global (...)" means [retrocast]'s value is used. The games
played last are in recent.txt (the last 8), shown on the start screen.
Where: next to retrocast while portable.txt is there (it comes with this
archive); delete portable.txt, or put retrocast in a folder it cannot write
to, and they go to your user folder instead (Windows: %APPDATA%\retrocast;
macOS: ~/Library/Application Support/retrocast; Linux: ~/.local/share/
retrocast). Settings from older versions (nes.ini, gb.ini, ... next to
retrocast) are copied into retrocast.ini the first time; a recompiled game
keeps its own GAME.ini beside it.


RECOMPILING A GAME (the kit)

A recompiled game is C code compiled on your machine; it then runs the game
natively. You need CMake 3.20 or newer and a C compiler:
  Windows: MinGW-w64 GCC; the WinLibs zip (https://winlibs.com, UCRT,
           x86_64) has GCC, CMake and Ninja: unzip it and put its
           mingw64\bin on PATH (Windows on Arm: llvm-mingw's aarch64
           zip, https://github.com/mstorsjo/llvm-mingw, and CMake and
           Ninja). The prebuilt SDL3 is built with these, so Visual
           Studio's compiler will not link it.
  Linux:   gcc or clang (e.g. sudo apt install build-essential cmake)
  macOS:   Xcode command line tools (xcode-select --install) and CMake

From the folder this file is in:

  cmake -S kit -B build -DROMS="/path/to/My Game.nes"      (Windows: add -G Ninja)
  cmake --build build

The program is build/my_game (build/my_game.exe on Windows), plus
build/my_game_headless. Several games: separate the paths with ";".
A relative path is relative to the folder you run cmake from. The system
is read from each file, as retrocast does.

Code the recompiler cannot find on its own runs in the interpreter. Two
things recompile more of it:
  - the build plays each game for a while first (scripted, about 6 seconds)
    and recompiles everything that ran; -DAUTO_HINTS=OFF skips this;
  - your own play (every system but the Atari 2600 and the Super Nintendo):
    the game notes code it had to interpret in build/my_game.misses, and the next
    "cmake --build build --config Release" recompiles it.

DO NOT SHARE RECOMPILED PROGRAMS: they contain the game.

CPS-1: give the game's .zip to -DROMS (a Q-Sound game: qsound.zip in the
same folder). The program holds what the game needs, decrypted, and starts
without the zip (build/ffight); given a zip, it plays that one instead.


CPS-1 (CAPCOM PLAY SYSTEM I)

A game is its MAME / FBNeo zip, matched by its chips' CRCs whatever it is
called; only the chips the board reads are needed. A chip the zip lacks is
looked for in the parent's zip, then in every zip in the same folder. The
Q-Sound games (Warriors of Fate, Cadillacs and Dinosaurs, The Punisher,
Slam Masters, Muscle Bomber) also need qsound.zip in that folder; they
keep their settings in game.eeprom next to the zip, as Pang! 3 does.
Which sets run: https://retrocast.github.io/cps1/


NES AND FAMICOM DISK SYSTEM

Famicom Disk System: .fds images need the FDS BIOS (8 KB, not included):
put it next to retrocast as disksys.rom, or set fds_bios in [nes]. Disk sides
are swapped by themselves when a game asks (F6 by hand). The kit
recompiles disk games like the others, given the BIOS:
  cmake -S kit -B build -DROMS="/path/to/Disk Game.fds" -DFDS_BIOS="/path/to/disksys.rom"
The program carries the BIOS too (and build/fds, which plays any .fds
image with only the BIOS recompiled). Do not share them either.

Supported mappers and more: systems/nes/README.md on the project page.


GAME BOY AND GAME BOY COLOR

Color games run as on a Game Boy Color, the others as on the original
Game Boy (palette = green or gray in [gb]; model = cgb runs those in the
Color's compatibility mode, with its colours). Battery saves are kept in
game.gb.sav next to the game, with the cartridge clock where there is one.
More: systems/gb/README.md on the project page.


GENESIS / MEGA DRIVE

The region comes from the game's header (the Americas when the game
allows it, else Japan, else Europe at 50 Hz). pad = 6 (six buttons) or 3 in
[genesis]: a few early games misread a six-button pad. Battery saves are
kept in game.md.sav next to the game. Code the Z80 runs is always
interpreted (the 68000 copies it into the Z80's RAM). More:
systems/genesis/README.md on the project page.

Mega CD / Sega CD games: open the .cue sheet, with its .bin files beside it, or
a .chd image (not in a zip). They need the console's BIOS, not included: your
dump as bios_CD_U.bin (USA), bios_CD_E.bin (Europe) or bios_CD_J.bin (Japan),
the disc's region, next to retrocast or the game, or bios_us, bios_eu, bios_jp
in [genesis]. Press Start (Enter) at its screen. The kit does not recompile them.


MASTER SYSTEM / MARK III

Sega's and Codemasters' cartridges. NTSC unless the file name says
(Europe), or region = pal in [mastersystem]. Games with cartridge RAM
keep it in game.sms.sav next to the game. More: systems/mastersystem/README.md
on the project page.


GAME GEAR

Sega's and Codemasters' cartridges. The LCD shows the central 160x144 of
the 256x192 picture, in 12-bit colour, with stereo sound. smsrecomp
recompiles Game Gear games too. Games with cartridge RAM keep it in
game.gg.sav next to the game. More: systems/mastersystem/README.md on the
project page.


PC ENGINE / TURBOGRAFX-16

HuCards (.pce, with or without a copier's header). Unpack .7z and .zip files
first. The console is a TurboGrafx-16, which plays the Japanese games too;
region = japan in [pce] makes it a PC Engine; overscan = 1 shows the whole
picture (the widest games' edges, the top and bottom lines). Saves (the backup RAM) are kept
in game.pce.sav next to the game; a save state holds them too. Large games
take a minute or two and up to 1 GB of memory to recompile. SuperGrafx games:
name them .sgx. More: systems/pce/README.md on the project page.

CD-ROM games: open the .cue sheet, with its .bin files beside it, or a .chd
image (not in a zip). They need a System Card, not included: your dump of the Super
System Card 3.0 as syscard3.pce next to retrocast or the game, or system_card
in [pce]. Press Run (Enter) at its screen. The kit does not recompile them.


ATARI 7800

Cartridges with a header (.a78) or without one (name them .a78). No BIOS is
needed. PAL when the header or "(Europe)" in the file name says so, or region =
pal in [atari7800], which has the difficulty switches too. No light guns,
paddles or keypads yet. More: systems/atari7800/README.md on the project page.


ATARI 5200

Cartridges (.a52, or .car with a header). The console's BIOS (2 KB, CRC
4248d3e3, not included) goes in the game's folder or beside retrocast, under any
name; a recompiled game needs it too. With it in the game's folder, the kit
recompiles more of the game. More: systems/atari5200/README.md on the project
page.


SG-1000 AND COLECOVISION

SG-1000 and SC-3000 cartridges (.sg, .sc) need no BIOS. ColecoVision
cartridges (.col) need the console's BIOS (8 KB, not included): coleco.rom
next to retrocast or the game, or bios in [colecovision]; a recompiled game
looks for it the same way. The kit traces a ColecoVision game only with
-DCOLECO_BIOS=/path/to/coleco.rom. No SC-3000 keyboard or MegaCart yet.
More: systems/sg1000/README.md on the project page.


MSX

MSX1 cartridges (.rom, .mx1, .mx2) with plain, Konami, Konami SCC, ASCII 8
and ASCII 16 boards. They need an MSX BIOS (32 KB), such as the free C-BIOS
(cbios_msx1.rom from cbios.sourceforge.net): msx.rom next to retrocast or the
game, or bios in [msx]. The kit traces a game only with
-DMSX_BIOS=/path/to/msx.rom. No MSX2 yet. More: systems/msx/README.md on the
project page.


SUPER NINTENDO

SNES and Super Famicom cartridges (.sfc, .smc, with or without a copier
header, or a .zip holding one), LoROM, HiROM, SA-1, Super FX, Cx4 and
S-DD1, NTSC and PAL, battery saves; the sound CPU's boot program is built in. DSP-1 games
(Pilotwings, Super Mario Kart and others) need the DSP-1 firmware: dsp1.rom
for Pilotwings, dsp1b.rom for the rest, next to retrocast or the game, or
dsp1 and dsp1b in [snes]. The kit traces such a game with its firmware
beside the game or in SNES_DSP1 / SNES_DSP1B; without it only the game's
entry points are recompiled. No other chips yet.
More: systems/snes/README.md on the project page.


NINTENDO 64

Cartridges in any byte order (.z64, .v64, .n64), NTSC and PAL, up to 4
players, with their own saves (GAME.sav) and player 1's Controller Pak
(GAME.pak) beside the game; no BIOS is needed. It is the heaviest system
here: the picture is drawn on several of the processor's cores. resolution
= 2x or 4x in [n64] draws edges and distant things finer, on the graphics
card. The kit recompiles the code a game ran while it was traced; what your
own play reaches is added when you build again. No Rumble Pak, Transfer Pak
or 64DD yet. More: systems/n64/README.md on the project page.


LICENSES

retrocast: GPL-3.0-or-later (LICENSE); the source is on the project page.
SDL3 (linked into the game programs and the kit): zlib license (LICENSE-SDL3.txt).
Roboto (the window menu's font, built into the programs): SIL Open Font License
(LICENSE-Roboto.txt). stb_truetype (draws it) and stb_image_write (save states'
pictures): public domain.
