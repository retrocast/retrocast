# Nintendo 64 verification log

Newest first.

## 2026-12-27 · The library again, after the sound's timing

The sound fix moves every game's timing a little, so the whole library ran again as on 2026-12-24, with accurate graphics.

- **With input** (`site_data.py`), 1,102 ROMs: 1,065 boot, 24 stay blank, 13 are refused; no game's result changed (512 of 520 boot).
- **Beside Mupen64Plus-Next** (`n64_mupen_sweep.py`), no input, fields 600 and 1200, up to 180 fields away: 1,067 ROMs compared, 936
  of them at 95% or more, as before. The 132 that were below 95% or had lost over 3 points again with up to 590 fields, then the 55
  releases still below 90% at 700 and 1200 with up to 600: 960 have a picture at 95% or more (952 before), 1,051 at 75% (1,044).
  More ROMs had the wide search this time, so part of the gain is that.
- **By game** 42 of the 520 have another match, most by less than 2 points. The largest losses are San Francisco Rush (92.6 to 53.6%),
  NASCAR 99 (100 to 82.9%) and Pokemon Snap Station (100 to 90.6%); the largest gains Jikuu Senshi Turok (42.5 to 87.1%) and Super Smash
  Bros. (83.3 to 100%).
- **By eye**, 13 ROMs, 12 of them those that lost most, beside the reference's closest picture: the same scene a moment apart, or with other
  random choices (Wave Race 64's waves, Super Smash Bros.' fighters). No fault of the picture.

`compatibility.md` is made anew from both. Not checked: the library with fast graphics (its own 393 games are below), sound by ear.

## 2026-12-26 · Fast graphics: the halos of Ocarina of Time's flames

A player saw the two flames on the castle's wall, in the opening, with a halo that comes and goes with accurate graphics, and none
with fast. Mupen64Plus-Next with angrylion's renderer has it come and go too. The game reads the depth image to see whether
something is before a flame, and fast graphics had the depths on the card alone: filled with "far" by hand, every halo was there.
Now the window's card gives them back when RDRAM is read there, as it does with pictures, one time for each picture.

- The halos come and go in 65 pictures, 4 fields apart; not in the same ones as with the accurate machine, whose game goes at
  other times. The pause screen, whose depth is first cleared as a picture, is as before.
- Zelda's opening, 600 fields on an RTX 4080: 4.6 ms a field before, 5.1 now; at 4x 5.1 and 5.6.
- `n64_tests` has a check for what the game reads, `n64_hle_gpu_test` for what the card gives, with Direct3D 12 and Vulkan.
  The lists of nonsense get their vertices anew each time, as a depth image may now be written over them.

The first release of each of the 393 games with fast graphics alone, scripted for 1,440 fields, before and after: 83 read depths,
most of them a few times. Two pictures are right now that were not: Beetle Adventure Racing's menu has its sky, which was black, and
King Hill 64 its sun with the lens' rings. Donkey Kong 64 gets there a moment later. The others are the same but for noise. The most
it costs is 1.0 ms a field (Donkey Kong 64, 4.3 to 5.3, twelve games at once).

The same opening, a minute on: a tree's root is cut shorter in some pictures with accurate graphics, and in the reference in the same
ones; with fast graphics it stands still. A line of sky shows between a hill and a fence: a gap in the game's landscape, which the
console's large pixels hide. Fast graphics has it at any resolution, accurate only at 4x. Not changed.

Tried for it, and taken back: each solid triangle once more, half a console pixel larger all round, where nothing else is. It closes
the line but for a few dots and costs no time at 4x (seven scenes). But of the 393 games' sampled pictures at 1x, 944 changed, and 686
of them are farther from the accurate ones, 211 nearer: logos and flat shapes get thicker (Banjo-Kazooie's puzzle, the Crave logo).
In the 56 games it changed most, a quarter of a pixel does neither good nor harm, but leaves about 30% of the line, an eighth about half.

Star Fox 64's engine start is grainy with accurate graphics as the picture goes white, and smooth with fast. The reference has the
grain too: it is the RDP's dithering, which fast graphics leaves out.

Not checked: other places with such lights, Majora's Mask in play, Metal. The browser page's card does not give depths back.

## 2026-12-26 · Sound: cuts in Banjo-Kazooie and others, and a hiss

A player heard a rustling behind Banjo-Kazooie's music. Its first 40 seconds, beside Mupen64Plus-Next's (the RSP by parallel-rsp):

- **24 cuts a second, of a sample or two.** The game queues 736 samples for each two fields, 33.46 ms, and has them queued just in
  time: a console's two fields are 33.43 ms. Ours were 33.49, as each of the VI's lines began when the CPU got to it, about 11
  cycles late, and the next was counted from there. Lines are now counted from when they were due, and so is a buffer of the AI.
- **A hiss above what the game has**, 11 kHz: 39 dB below the whole, from the straight line between two samples when they are made
  48,000 a second. Now a windowed sinc of 24 samples: 67 dB. The reference has 70.
- Where both play the same notes, below 9 kHz: a correlation of up to 0.9998 (0.9987 before), at a constant distance in time.

Cuts to silence in 57 games (each seventh of 393), 1,200 fields with input: 605 before, 148 now. Excitebike 64 had 145, now 5.
What is left was not looked at: a sound's own end counts too. `n64_tests` has a check for a field's length and one for 600 buffers
in a row. The machine's time changes a little by this, so sound and states are not those of builds before; saved states load.

The first release of each of the 393 games with fast graphics, scripted for 1,440 fields beside the accurate machine, before and
after: all run, and none has a blank end that it did not have before. 4,093 pictures show something, 4,091 before. 39 have a flag,
31 before: 5 of the 8 more were Killer Instinct Gold's, another stage with a fault of its own (fixed, the entry below).

Not checked: the games without fast graphics with the new timing, the remaining cuts, the sound on phones.

## 2026-12-26 · Fast graphics: a missing ground, shadows and noise in Kirby 64, Quake's menu, GoldenEye's sky, Ocarina of Time's pause screen, Banjo-Kazooie's flicker, and Killer Instinct Gold's sky

Found by playing v1.1.0-rc.2 at 4x. Reproduced from save states, with the accurate machine beside.

- **A scene's ground was black** (Waddle Dee and the crystal). A triangle that crosses all six sides of the view makes 12 new
  corners, for which there is room; but the check for too many gave up at 12 even with none to come. So the largest triangles,
  a floor close to the eye, were left out. Now all 12 pictures of the scene's first shot match.
- **A spider's shadow went behind a leaf and back** as the view moved. Both are decals: the card draws them a little nearer than
  they are, and stored that depth, so rounding decided between two of them. A decal now leaves the depth of what it lies on. 20 of
  20 pictures match, walking right and left.

- **An easel's shadow was missing, and grew in** as the view moved. A decal may be further from what it lies on than we let it:
  2^-11 of the depth for the nearer half, then 2^-12 and 2^-13, and 2^-15 only from 7/8 on; and where it is steep, by the step
  from one of the console's pixels to the next, which at 4x was taken as the card's, a quarter. Both shaders. All 8 pictures match.
- **Noise was the same in every picture**, with stripes at 4x: dots that grow on a canvas stood still. Now as the accurate
  RDP's, new for each draw, in both shaders. It also cleans Quake's main menu, which was left full of holes by its fade.
- **Half of GoldenEye's sky was black**, and the other half with the next picture (the Dam's opening). The game cuts the sky at the
  view's edges itself, and one RDP triangle with a flat top and bottom is then a whole rectangle; we drew three of its corners. Now
  both parts of the shape are drawn. No block of 8x8 is off by more than 24 in 6 pictures of the opening's flight and 128 in first
  person: looking up and down, turning, walking and shooting.
- **Link was black on Ocarina of Time's pause screen** when he put something on. The game draws him into a picture of 64x112, and
  clears that one's depth before it names it the depth image: we took it for a picture, and he was behind himself as he was drawn
  before. A picture now remembers its last fill, for when it is used as depth.
- **The same pause screen was at the console's resolution**, not 4x: his picture starts where the screen does, and was taken for
  it. The VI steps five of its rows a line; more than two (interlaced) is now another picture's.
- **Banjo-Kazooie's opening flickered**: each second field showed the next picture, then the last one again. The game begins to draw
  into the picture that is shown, just before the VI goes on to the other. The console takes most of two fields for that; we draw
  it at once. Now the card makes the picture before a task, and that one is shown while the task would still run. It shows with fast
  graphics alone, where tasks begin at slightly other times; also while the game holds the RDP frozen for that. Fields that go back to the picture before the last, of the first 900:
  171 before, now none, as with the accurate machine; and 291 of 291 fields match that one's.
- **Killer Instinct Gold's sky was missing** in some stages, with old pixels in its place. The game has a list for the RDP alone,
  with the sky as one triangle, and we left those out. It is now drawn as GoldenEye's. Found by the sweep below for the sound's
  timing, which brought the game to another stage. One with a depth of its own is still left out; none of the 393 games has it.

`n64_tests` has a check for each of the first two, both skies and the three between, and `n64_hle_gpu_test` for how far a decal may be,
at 1x and 4x.

The first release of each of the 393 games, scripted for 1,440 fields beside the accurate machine: the first two change none of
4,716 pictures, for both faults take play. The shadow's reach and the noise change 37, in 17 games: Quake's menu is now right, and the rest were
looked at where they differ most: noise, which no two runs share, and single pixels at edges. The sky and the pause
screen's two change one picture, GoldenEye's, whose sky is now whole. Killer Instinct Gold's changes only that game: 5 of its
pictures had a flag, now none.

Fields that go back to the picture before the last, in all 393 with fast graphics alone, 1,440 fields: Banjo-Kazooie has none more
than the accurate machine, Killer Instinct Gold 112 to its 137 (457 before its sky). 35 others have 4 or more above it, the most
Lode Runner 3-D, which is interlaced (796 to 369), then 80 and less; those were not looked at one by one.

12 of 12 CTest and the N64's
Python tests pass on Windows, and with AddressSanitizer and UBSan in WSL. Browser page, in Edge at 4x: six pictures of Kirby 64's
opening as the window's.

Not checked: these scenes in the browser page (it refuses the window's states), phones, more of Kirby 64.

## 2026-12-26 · 36 more games with fast graphics, and what the older microcodes do at the edges

Fast graphics for 393 IDs, from 357. Windows, MinGW GCC 16.2 Release, SDL GPU at 1x. The sampling
and the flags are those of the entry below.

| Run, scripted, 1,440 fields | Releases | With a flag | Pictures flagged |
|---|---:|---:|---:|
| Beside the accurate machine: the first release of each of the 357 | 357 | 18 | 39 of 4,242 |
| Beside: all releases of the 36 | 82 | 22 | 34 of 966 |
| Alone, the pictures against the accurate machine's of the same field | 440 | no game stops | by eye, where they differ |

No unknown command among the 393. Of the 357, none has more flags than before, and two have none now:
Mission: Impossible (2) and Nagano Winter Olympics '98 (1).
What is still flagged was looked at alone, where it matches: pictures that the CPU writes or dissolves (StarCraft 64,
Ken Griffey Jr.'s Slugfest, Tonic Trouble, All-Star Baseball, F-1 World Grand Prix, Kobe Bryant in NBA Courtside,
Pokémon Puzzle League), which the beside run does not show, and things that move or fade a step apart (Super Mario 64's letter,
Donkey Kong 64, NBA Live 2000, Quake).

**The alone run is needed:** beside, the game goes by the accurate machine, so a game that fast graphics breaks still plays.
Extreme-G passed beside and stopped alone.

### What was wrong

- **Cuts.** The older microcodes cut triangles at the view's edges, only F3DEX2 and .Rej at twice that. Extreme-G's shards
  went below row 240 of its picture, where its code is: it crashed at field 441. Read from the microcodes' data.
- **Fog of a corner made by a cut:** from its own depth, not the mean of the ends (Mission: Impossible's water). F3DEX2 does
  take the mean. Read from their code.
- **Matrix stack:** no push when the task's stack is full (SpaceStation Silicon Valley).
- **.Rej:** a vertex moved on the screen is no longer marked as outside (WWF Attitude, ECW Hardcore Revolution);
  F3DLP.Rej has 80 vertices (Quake II's logo). A vertex moved but never loaded counts (Rat Attack's light).
- **Depth:** the depth image keeps fewer bits than are compared. Now rounded for a depth from a register (Mahjong Master)
  and for triangles that lie flat (Nagano's menu frame, which showed through a strip). Others stay exact.
- **Work limit:** a picture shown in hundreds of sprites counted each time, and the rest of the list was dropped.
- **Sprite2D:** no palette for pictures of 16 bits or intensities that name one (WCW Nitro). Only Fast3D 2.0H has the
  command; elsewhere it does nothing.
- **Colours** wrap at 9 bits as the RDP's before they are clamped: Mischief Makers' white fades. Both shaders.
- **S2DEX:** a background that is not smoothed goes to its last texel. Mario no Photopie fades with one of 4x1.
- **Rectangles:** a tile mirrored further on than texture memory reaches (the lower edge of Jikkyou J.League Perfect
  Striker's boxes). A picture cleared through the depth image's address (Ide Yosuke no Mahjong Juku).
- Mace's letters (1/w just below a power of two), Power League 64 (a 2.0D that is an early F3DEX), SETA's viewports.

### Still on accurate graphics

| Why | IDs |
|---|---|
| Its list is not finished when its task starts. The RSP is slow enough to see the end, the reader takes it at once: WCW Nitro stops after its second logo. Midway's Greatest Arcade Hits met an unknown command alone, likely the same | NW3 NAI |
| The CPU puts back a saved depth image, which the card does not see: the golfer is missing | NST |
| Blacks stay too bright after a fade over the old picture: 16-bit rounding against the card's 8 bits a colour | NSH |
| A test program that the CPU draws | N4W |
| Rare's own tasks: Diddy Kong Racing, Jet Force Gemini, Mickey's Speedway USA, Perfect Dark, Conker | NDY NJF NJD NML NPD NFU |
| Indirect lists: Dark Rift, Last Legion UX and two wrestling games | NDK NLL NTO NT3 |
| ZSortp, F3DTEX/A and other custom tasks | NHM NWK NTW NIJ NNA NRS NR3 NWO NPG |
| Earlier exclusions: image size, lists that loop, Mario Tennis' read-backs | NB5 NRE NGD NGX NM8 |
| No graphics task, or refused | ABC NNM NSE CMD |

Browser page, in Edge without buttons for 960 fields: Mischief Makers, Nagano Winter Olympics '98 and Jikkyou J.League
Perfect Striker as in the window. 12 of 12 CTest and the N64's Python tests pass on
Windows, and with AddressSanitizer and UBSan in WSL.

Not checked: whole games, the 36 on phones, other graphics cards' drivers, other releases of the 357 alone.

## 2026-12-26 · Older display lists across the library

The frontend now offers fast graphics for 357 IDs, up from 194 at f164fd0. Of 163 additions,
132 started older microcodes during the sweep. The others used the existing readers.
The default is still accurate. IDs count releases sharing a header code together and can
also count regional or kiosk versions separately.

Windows, MinGW GCC 15.3 Release, SDL GPU at 1x. Compared with Retrocast's accurate RSP
and RDP beside the fast reader, with the accurate machine controlling the clock. Ran
one accurate raster worker per process in the local parallel sweep. The same check
is now available with the normal worker pool as `n64_hle_gpu_test ROM --play` for the
scripted inputs, or without `--play` to let a game reach its demo. It reports unrecognized
tasks and unknown commands separately. No ROM argument runs the usual GPU tests.

Sampled every 120 fields for 1,440 fields, comparing only pictures supplied by the card.
A sample is flagged when the mean absolute RGB difference of 8×8 block averages reaches
12 of 255 or at least 4% of blocks differ by more than 24. A game with no fast pictures
cannot pass. The local sweep reran affected cases after fixes.

| Run | IDs or releases | Pictures flagged |
|---|---:|---:|
| Scripted, 220 candidates and 12 further IDs including demos and prototypes | 232, of which 214 supplied fast pictures | 185/2,546 |
| Additional releases with a shared ID and a different title | 46, of which 41 supplied fast pictures | 27/486 |
| No input, including Rayman 2 and Donald Duck extended to 3,600 fields | 168 | 7/2,019 |
| Newly enabled, scripted and no input | 163 | 0/3,900 |
| Additional releases of those IDs | 30 | 0/354 |

The last two rows are subsets. Fast mode alone ran for 1,440 scripted fields on 211
representatives to check task coverage and command handling. All newly enabled IDs
had at least eight card pictures per comparison, no flags and no unhandled commands
or tasks in the runs checked. Four of 25 previously enabled titles had flags. StarCraft 64,
Banjo-Kazooie, Super Mario 64 and F-1 World Grand Prix II had the same counts at f164fd0.

### What changed

- Fast3D 2.0H, F3DEX 0.96, F3DLP.Rej, L3DEX 1.x and unnamed builds identified by code.
  Some 2.0D builds use B4/B3 for rectangles. Wonder Project J2 went from 8 flagged
  pictures to zero and Doraemon from 11 to zero.
- Sprite2D with scaling, palette changes and cropped rows, and S2DEX sprite widening.
  Glover went from 6 flags to zero, Wipeout 64 from 11 to zero and Flying Dragon from
  9 to zero, each out of 12. Mortal Kombat 4 sets both cull bits in .Rej. With neither
  face drawn it had 10 flags, with both drawn 3, with back faces culled zero.
- The scripted screen on the first 220 went from 126 clean IDs to 161. Held two for
  readback cost and differences across releases, then five more on the demo pass.
  Added 154 from this group and nine of the other 12.

What stayed on accurate graphics then, and is not in the entry above, was fixed for it.

CTest passed 12 of 12 and the N64 Python suite 4 of 4. The frontend selected fast
graphics for Glover, Mortal Kombat 4, Flying Dragon and PAL F-Zero X, and accurate
graphics for Rat Attack and Diddy Kong Racing. No full playthroughs, exhaustive revision
coverage, browser or phone comparisons, other GPU backend sweeps or speed measurements.

## 2026-12-26 · First nine older games with fast graphics

Windows, MinGW GCC 15.3 Release, SDL GPU at 1x. The local runner opened the card
beside the accurate machine for 1,440 fields per USA game, with the headless runner's
Start, A and stick script. Compared every 120 fields where the card supplied a picture.
The figures use the mean absolute difference of RGB averages in 8×8 blocks. A picture
is flagged at 12 of 255 on average or when at least 4% of blocks differ by more than 24.

| Game | Microcode seen | Mean difference | Flagged |
|---|---|---:|---:|
| Banjo-Kazooie | F3DEX 1.21 | 2.18 | 1/11 |
| Blast Corps | Fast3D 2.0D | 1.05 | 0/12 |
| GoldenEye 007 | Rare's 2.0G | 1.21 | 0/12 |
| Mario Kart 64 | F3DEX 0.95 | 1.32 | 0/12 |
| Pilotwings 64 | Fast3D 2.0D | 1.31 | 0/12 |
| Star Fox 64 | F3DEX.NoN 1.22 | 2.08 | 0/12 |
| Super Mario 64 | Fast3D 2.0D | 1.99 | 2/12 |
| Wave Race 64 | its own 2.0D | 2.22 | 0/10 |
| Yoshi's Story | S2DEX 1.06, F3DEX.NoN 1.23 | 1.89 | 0/12 |

Looked at the flagged pairs. Banjo's logo and bird were at different points in their
animation. Mario's file menu and opening fade had different filtering and edges.
Kirby 64 and Ocarina of Time also ran beside the accurate machine, 0 of 24 flagged.

Without input for 6,300 fields, Mario Kart switched to F3DLX 0.95 in the race and
GoldenEye sent sky triangles in 40 half commands each. The two default directions for
reflections matter for both games' logos. After these changes the means were 2.16
and 0.88 respectively, 0 of 52 flagged in each and no unknown commands.

Fast graphics alone for 3,600 scripted fields per game gave no unknown commands.
The frontend ran the nine IDs with `--headless --set graphics=fast --frames 600`.
Perfect Dark and Diddy Kong Racing stayed on accurate graphics. CTest passed all 12
tests and the N64 Python suite all four. No browser, phone, PAL or other revision
comparisons here. The other older titles and custom microcodes still need checking.

## 2026-12-25 · Fast graphics in the window, and on four phones

`graphics=fast` is in the window too, for the same 185 games: `gpu/hle_gpu.c` draws with SDL's GPU API what the page's
`web/hle_web.js` draws with WebGL 2. Windows 11, an RTX 4080 and the Radeon in a Ryzen 9 9950X.

- **Pictures:** all 455 ROMs with an ID on the list, beside the accurate machine as the page's sweep below: 1,440 fields, a picture every
  120, 1x. In each of the 5,460 pictures the distance from the accurate one is the page's (within 0.75 points of the blocks far
  apart, 1.5 of 255 on average), with Direct3D 12 and with Vulkan. The Radeon with Vulkan, which has another format for the depth: 76 ROMs, the same.
- **The card's test** (`n64_hle_gpu_test`): Direct3D 12 and Vulkan on both cards, and Mesa's Vulkan on the processor in Linux with ASan and
  UBSan. 22 faults put into the card one at a time, each found with Direct3D 12, and all but one with Vulkan, where that one is none.
- **A Mac** (CI's, Metal): the test found that textures came out scrambled. SDL ignores `pixels_per_row` with Metal, and the rows were padded as
  Direct3D 12 wants them. Now only Direct3D 12's are, and the test passes there; Vulkan's are packed as Metal's, and its 455 ROMs again gave the same pictures, byte for byte.
- **`retrocast` itself**, without a window (`--headless --set graphics=fast`): Super Smash Bros. at 1x and 4x, Majora's Mask (Europe) at 2x;
  a state saved either way loads in the other. And 600 frames of Kirby 64 with SDL's dummy display. Mario Tennis is accurate, and says so.
- **Speed**, 1,800 fields with random buttons, Direct3D 12, the RTX; ms a field, all of the machine's work included:

| Game | 2 cores: accurate | fast | fast at 4x | 16 cores: accurate | fast |
|---|---|---|---|---|---|
| Kirby 64 | 2.1 | 0.9 | 1.3 | 1.4 | 0.9 |
| Ocarina of Time | 4.3 | 1.4 | 1.9 | 2.7 | 1.4 |
| Banjo-Tooie | 4.0 | 1.8 | 2.5 | 2.8 | 1.8 |
| Super Smash Bros. | 4.8 | 2.0 | 2.8 | 3.1 | 2.0 |
| Mario Golf | 8.3 | 6.3 | 8.2 | 6.8 | 5.7 |
| Dr. Mario 64 | 8.1 | 6.4 | 8.1 | 6.6 | 6.2 |

- **Long fields:** the first version made each texture by itself, 0.3 ms with Direct3D 12, and sent each small drawing alone: 39 ms for a new
  scene in Ocarina of Time, 103 for one in Mario Golf. Now textures of one size share one, and small drawings go together: 7 to 17, and 28 to 37.
  In a few games a field of 17 to 37 ms is left now and then, a picture shown late.
- **Phones**, over the home network from a test page: 16 games and Kirby 64, each from a saved heavy moment, 600 fields as fast as it can and
  300 as played. No run failed, and all of the pictures compared, 10 a run, are those of this PC (the most that a picture's blocks differ
  is 0.4 of 255 on average).

| Phone | 16 games at 2x: at 95% speed or more | The slowest | Kirby 64's intro: accurate at 1x | fast at 4x |
|---|---|---|---|---|
| iPhone, Safari 27.2 | 16 | 99% | 100% | 100% |
| Galaxy A56 (Xclipse 540), Chrome 159 | 11 | 60%, Dr. Mario 64 | 65% | 100% |
| Redmi 2312DRA50G (Adreno 710), Chrome 159 | 10 | 32%, Mario Golf | 49% | 100% |
| Mi 6 of 2017 (Adreno 540), Chrome 138 | 0 | 12%, Dr. Mario 64 | 19% | 50% |

  The Mi 6 with Firefox 163, 7 runs: no faster. The slowest on all three Android phones are Dr. Mario 64, Mario Golf, Choro Q 64 2 and All-Star
  Baseball 2000.
- Not checked: the window on Linux with a real card, on a Mac with a game (only the test ran with Metal) or on an Intel card; a card
  that fails while a game runs; a person playing in the window.

## 2026-12-25 · Fast graphics for the games of Kirby 64's kind

`runtime/hle.c` and `web/` now read every F3DEX2 (F3DLX, F3DZEX and F-Zero X's F3DFLX too, each with `.NoN` and `.Rej`), L3DEX2
and S2DEX2. `graphics=fast` takes 185 games by their ID.

Sweeps in Edge headless, WebGL 2, 1x, a picture every 120 fields (random buttons: every 300), compared by the mean colours of blocks
of 8x8 pixels, so that edges count little. A picture is bad when 4% of its blocks are more than 24 of 255 apart, or all 12 on average.

| Sweep | ROMs | Mean difference | Bad pictures |
|---|---|---|---|
| Beside the accurate machine, 1,440 fields, buttons by a script: the same moment both ways | 203 titles of the list | 1.4 of 255 | 11 of 2,436, in 7 titles |
| The same | 15 titles of the list whose CPU draws too, which this way does not show | 9.3 | 32 of 180, in 11 titles |
| Beside | the other 224 ROMs with an ID on the list: regions, revisions, betas | 1.8 | 50 of 2,688, in 14; 40 of them in versions of the titles whose CPU draws |
| Alone, as a player has it, 1,800 fields: another moment at times | the 218 titles | 2.5 | 152 of 3,270, in 51 titles |
| Alone, random buttons, 3,600 fields: often another moment | the 218 titles | 7.7 | 508 of 2,616, in 115 titles |

- **Looked at**, fast and accurate: beside, the 41 titles with 0.5% or more of their blocks far apart; alone, the worst pictures of
  each title. What is left beside is what is known below, or an animation one picture apart; alone, another menu, camera or random level.
- **Random buttons**, so that games go other ways than by the script: 220 titles beside, 5,400 fields; 156 of 6,582 pictures were bad,
  and all of them looked at. And 455 ROMs with an ID on the list alone, 7,200 fields, without a card: no command is left that it does
  not know. What was wrong, and is right now:
  - Turok 2, Rage Wars, Turok 3, Armorines and South Park have a microcode of their own under the usual name, with up to 8 lights that
    shine on what is near them. Space Invaders' fades: a microcode loaded in a list brings its data, but not all of DMEM.
  - Mario Tennis 64 (Japan) stopped: too many large textures in a task. A rectangle's texture is only as large as what is shown of it
    now, and a task that is too long ends with its interrupt. Its small pictures of players: a pixel nobody drew is empty as a
    texture, and a clear of the depth is one for pictures of other sizes in the same place too.
  - Super Smash Bros.' walls and Rally Challenge 2000's fences (a tile clamped far away that repeats before), Evangelion's sky (a
    background that starts above the screen), Monopoly's shadows and fades (a mode command for a bit too many; alpha's dither before the
    test), Taz Express (the chroma key's numbers), the story at the opening of Ocarina of Time.
  - Beetle and HSV Adventure Racing's menus slide from one picture into the next: such fields are made from RDRAM. Star Wars Racer
    (Europe) shows more rows than its picture has: black.
  - Tonic Trouble's CPU draws its transitions into the picture: the lines it wrote back held old pixels beside the new ones.
  - Duke Nukem - Zero Hour (Europe): the first picture after a change to 451 rows was cut at 288 for three fields. How high a screen
    is comes from the VI's registers now; of 455 ROMs 19 make images of other sizes by that, and none of them looks worse.
- **A heavy moment of each title:** its heaviest 600 fields within 5,400 of random buttons, 185 saved states, 10 pictures each
  beside the accurate machine: 25 of 1,850 are bad, in 11 titles. Vigilante 8, Taz Express and Top Gear Rally 2: a still picture from before the state, right when played alone;
  Tonic Trouble, Rakugakids and All-Star Baseball 2001: the CPU draws; the other five, one or two pictures each: an animation one
  step apart, or a fine pattern. Super Bowling's right half was black, and is right now:
  it draws two halves of a screen, the second by an address 160 pixels into the first row. No other picture of the first and third
  sweep above, or of these moments, changed with that.
- **What still differs from a console:** edges are sharper; single dark dots or thin lines where triangles meet; no dither or noise. At
  1x, rain, stars and sparks thinner than a pixel are bright dashes or dots, not faint lines (Castlevania, Bassmasters 2000, Duck Dodgers,
  Hercules). A light's halo is missing where the game first reads the depth buffer: the torches of both Zeldas, the sun's flare.
- **What a game changes after a task has started** is seen too early, as all of it is read at the start. 83 of the 227 titles do that at
  least once, 15 in more than a fifth of their tasks. It shows as an animation one step apart (King Hill 64, Donkey Kong 64's logo), and
  in Top Gear Hyper-Bike as a patch of garbage for one picture now and then.
- **Left out:** Resident Evil 2 and Biohazard 2 (a picture shown in the size of another), Gauntlet Legends (its lists end in a jump
  to themselves), Hey You, Pikachu! and Conker's Bad Fur Day (microcodes of their own), a test program whose CPU draws into each
  picture. Mario Tennis too, though its pictures are right: its glows take parts of a picture as textures, up to 110 times a field, and
  each is read back from the card. In a match that is up to 26 ms a field, where accurate graphics take 14 to 16.
- **The stall on the iPhone:** each setting of the combiner and the blender had its own shader, made when it first appeared. Now one
  shader in 4 variants does them all by numbers, made and drawn with while the game opens (72 ms here), and none after. On an
  iPhone (iOS Safari 27.2), Kirby 64's intro and a level run at 100% at 1x, 2x and 4x, the longest wait for a picture 24 ms; with the
  first version the intro had 85% and one wait of 1,428 ms. As fast as it can, a field takes 2.1 to 2.7 ms.
- **Found late:** the drawing at the opening was refused, as its texture was the picture it drew into. The sweeps ask WebGL for errors
  since, every 60 fields: none.
- **Pictures in RDRAM:** what the card drew is put there before the CPU, a DMA, the RSP or the RDP reads or writes it. A build that checks
  each access found none that came too early in 455 ROMs, 3,600 fields with random buttons; without the CPU's part it finds 595,575 in Tonic
  Trouble. 224 of the ROMs never look.
- **Speed of the 30 titles that look most**, Edge, one thread, 1x, 3,600 fields with random buttons: all are faster than accurately, by 1.7
  (Dr. Mario 64: 7.3 ms a field for 12.1) to 6.2 times (The New Tetris: 2.3 for 14.5). One field can still be long: 46 to 150 ms for
  the first of a race in Top Gear Hyper-Bike, which draws 27 textures for it.
- **A page's mark** that only the card has its newest bytes is the lowest bit of its count of writes, which goes by twos. As the highest
  bit, the seven games counted would have reached it after 13 to 40 hours, with accurate graphics too, and stopped.
- **No game stops:** 455 ROMs alone, 3,600 fields of random buttons, without a card. Only Gauntlet Legends reaches the limit of a task (262,144); the
  next has 51,223. Where a game starts no known task for long, it loads, or uses an older microcode there (Nushi Zuri 64). Five of the Wii
  Virtual Console's versions and a beta show nothing, accurately drawn too.
- **As the microcode reckons**, by its vertices in DMEM: matrices, lights, reflections, texture coordinates also without perspective,
  cutting by six planes, F-Zero X's table of highlights. Of the 455 ROMs 381 have vertices to compare in 1,200 fields, 115 million:
  under 0.1% are different in 304 of them, under 5% in 365. Of the other 16, three of F-Zero X and Space Invaders keep them elsewhere
  (`.Rej`), and most change them while the RSP runs; the pictures of all 16 were compared as above.
- **As the RDP blends:** products of 256ths, alpha of 32nds, 5 bits a colour, how far a decal may be from what it lies on. The mean
  difference went from 8.4 to 2.0 in Battlezone and from 5.3 to 1.1 in Mario Tennis 64.
- **A task's time** is fitted to 216,000 tasks of 225 titles: within 10% for half of the titles, within 23% for nine of ten.
- **The accurate way is unchanged:** 40 ROMs, 1,200 fields with input, beside `main`: pictures, sound, RDRAM, hidden bits, cycles and
  primitives the same in 39; both refuse the other, a GameShark. Natively as fast.
- **The page**, both programs, at 1x, 2x and 4x: Kirby 64, Ocarina of Time, Super Smash Bros., Donkey Kong 64, Choro Q 64 2, Pokemon
  Stadium 2 and F-Zero X at full speed; a state saved and loaded, reset, a display shader. Mario Tennis, Gauntlet Legends, Conker's Bad
  Fur Day and GoldenEye are accurate with the setting on.
- **Firefox**, headless: 20 of the titles beside the accurate machine, 1,440 fields, no WebGL errors; no picture is more than 0.5 of 255 from Edge's.
- **A card taken away and given back**, as a phone may do behind another app, by WebGL's extension for that test: Kirby 64 and Dr. Mario 64
  stand on their last picture and then go on; without WebGL 2 from then on, accurately.
- `n64_machine`, also with ASan and UBSan; 44 faults put into the code one at a time, each found by it. The other C and Python tests of the
  N64 and the VR4300 pass, and `web/test.js` of the page and of the RSP.
- Not checked: other phones than that iPhone since the shader changed, a clear of the depth for the second half of such a screen, later levels than a script or random buttons reach, two to four players.

## 2026-12-25 · Which graphics microcodes the games use

For what fast graphics could cover: one version of each title, 491. The names were searched for in the ROMs; the 57 titles that show
none, and those of several families that had been played already, by what they started in 1,200 to 1,500 fields with input.

| Family | Titles | Such as |
|---|---|---|
| F3DEX2 (2.0x), Kirby 64's | 216 | both Zeldas, Super Smash Bros., Paper Mario, Mario Party, Banjo-Tooie, Donkey Kong 64 |
| F3DEX (1.x and before) | 176 | Mario Kart 64, Banjo-Kazooie, Star Fox 64, Yoshi's Story |
| Fast3D | 46 | Super Mario 64, GoldenEye, Wave Race 64, Pilotwings 64 |
| More than one of these in the ROM, not played | 31 | |
| Their own | 18 | Perfect Dark, Diddy Kong Racing, Jet Force Gemini, Rogue Squadron |
| Refused, or no graphics seen | 4 | |

The trial's reader, made to take any F3DEX2, on the 227 titles that have it, 1,200 fields with input, a card that draws nothing:

- 215 are read, and 121 of these have no command that it does not know. 12 start next to nothing it takes; why is not known yet.
- What the rest need, by titles: the image's colour in the blender's first step (32), the LOD (25), a vertex moved on the screen (19), the
  primitive's LOD fraction (15). Conker's Bad Fur Day has commands of its own.
- Not checked: any of their pictures, and whether they read their own.

## 2026-12-25 · Fast graphics for Kirby 64, a trial in the browser

`runtime/hle.c` (new): F3DEX2 and S2DEX2 2.04, the microcodes of Kirby 64, read without the RSP; `web/hle_web.js` (new)
draws the triangles with WebGL 2. The page's setting `graphics`, `accurate` by default. Sound stays the RSP's. `rdp.c` gives
both ways the registers, TMEM and texels.

Edge headless, Ryzen 9 9950X and RTX 4080, the program with one thread, each run alone; ms a field by 300 fields:

| Kirby 64 | No input, 1,500 fields |
|---|---|
| Accurate, 1x | 3.8 3.9 10.6 16.2 14.2 |
| Fast, 1x | 0.9 0.5 1.9 2.9 2.6 |

Fast takes the same at 2x. In level 1-1, by a script and in an earlier run, 3.6 to 4.6 against 0.7 to 0.9.
At most 590 WebGL calls a field in the heaviest 300, about 180 in the level.

Two phones, by a page that drove the real one, threads on, rounds in this order; the speed and the main thread's ms a field over
600 fields as the page plays them:

| Phone | | Intro, from field 900 | Level 1-1 |
|---|---|---|---|
| Redmi (model not known, Adreno 710), Chrome 159 | accurate, 1x | 45%, 36.1 | 96%, 16.2 |
| | fast, 1x | 99%, 10.6 | 99%, 7.2 |
| | fast, 2x | 100%, 10.5 | 99%, 7.7 |
| | fast, 4x | 99%, 10.3 | 99%, 8.0 |
| | accurate, 1x again | 43%, 38.3 | |
| iPhone 16, Safari 27.2 | accurate, 1x | 99%, 12.7 | 100%, 5.7 |
| | fast, 1x | 85%, 6.8 | 94%, 4.2 |
| | fast, 2x | 100%, 3.9 | 100%, 2.9 |
| | fast, 4x | 100%, 3.3 | 100%, 2.8 |
| | accurate, 1x again | 98%, 14.1 | |

- **A player** then played it on the Redmi at 2x for two minutes: 98 to 100%, and by their account the phone stays cooler.
- **The iPhone's first fast round stalled**, once for 1.4 s, where new shaders appear (9 at once there): each costs Safari
  about 0.1 s, and nothing in later rounds. The Redmi shows no such stall. Not fixed yet.
- **Pictures** beside the accurate ones, 1x, looked at: the intro, the story, the map, level 1-1 with deaths, pause and menus. No
  command in them was unknown. The mean difference of a colour is 0.4 to 6.9 of 255; at most 3.2% of the pixels are far off.
- **What differs:** edges are sharper, as the VI does not soften them; it is about 3% brighter; single dark dots where triangles
  meet, up to 4 in a picture of the intro; other texels in small far textures; no dither. After a state is loaded the last
  picture stays until the game draws the next; black in a game just opened.
- **How fast the game goes on:** its RSP and RDP times are estimated, fitted to 1,322 of Kirby's tasks. It drew 1,742 pictures without input,
  accurately 1,827; with input 976 both ways.
- **Found by the pictures:** textures of 1024x1024 made of a small one that repeats; a background's last column and row, which
  S2DEX2 leaves out when it scales; decals, which must not hang over an edge; the second texture's place in the second cycle.
- **The page**, both programs, at 1x and 2x: full speed; a state saved and loaded, reset, a display shader. Ocarina of Time and
  GoldenEye are drawn accurately with the setting on: two pictures of Ocarina's page the same, pixel for pixel.
- `n64_machine`: a known list, its corners, colours and end; and 400 random lists that call each other, with a card that
  checks what it is asked. Also with ASan and UBSan.
- **The accurate way is unchanged:** 40 ROMs, 1,200 fields with input, beside the build before: pictures, sound, RDRAM, hidden bits, cycles
  and primitives the same in 39; both refuse the other, a GameShark. `web/test.js` of the page and of the RSP pass.
- Not checked: Firefox, levels after 1-1, PAL, a graphics card that is lost while a game runs (black until the game is
  opened again).

## 2026-12-25 · The RSP's code compiled in the browser

`web/rsp_web.c`, `web/rsp_web.js` (new): the page makes WebAssembly of the microcode a game ran, from the
interpreter's own compiled functions, one for each kind of instruction (`runtime/rsp_kinds.c`, new). `rsp_shape_of`
(`runtime/rsp_code.c`) is the analysis `recomp/rsp_recomp.c` had: `n64recomp` wrote the same bytes for Kirby 64
before and after that move.

Edge headless, 32-thread desktop, 1x, no input, 1,500 fields, a fresh page each time, the builds in turn, three
stuck test processes kept 3 of its 32 threads busy through both builds' runs. The first of 2 runs, the other within 0.5 ms; ms a field by
300 fields; before: the page built the day before:

| Game | One thread, before | after | Threads, before | after |
|---|---|---|---|---|
| Kirby 64 | 3.6 4.0 10.5 18.3 17.1 | 3.6 3.9 10.2 14.9 13.9 | 1.5 1.3 4.9 14.5 11.6 | 1.4 1.3 4.4 10.9 8.0 |
| GoldenEye | 3.8 10.0 9.7 6.2 7.0 | 3.6 8.2 7.6 5.5 6.2 | 2.3 6.9 6.8 3.9 3.8 | 2.3 5.3 4.4 3.1 3.0 |
| Ocarina of Time | 4.4 8.6 10.8 11.4 12.5 | 4.4 8.1 9.2 10.3 11.2 | 2.1 4.7 6.3 6.1 6.4 | 2.1 4.1 4.8 4.8 5.1 |

Two phones, by a test page that ran Kirby 64's first 1,300 fields by itself, no input, with the compiler off and on in turns, and
sampled what the main thread was at. Fields 1,000 to 1,300, ms a field:

| Phone | | All | CPU | RSP | Drawing, waiting for it, the RDP's commands |
|---|---|---|---|---|---|
| Redmi (model not known), Chrome 159 | off | 55.1 | 9.6 | 31.7 | 13.8 |
| | on | 39.3 | 10.2 | 15.7 | 13.3 |
| iPhone 16, Safari 27.2, cool | off | 14.0 | 3.0 | 7.3 | 3.7 |
| | on | 13.6 | 3.1 | 6.6 | 4.0 |

- The phones ran a build with a slightly different copier than the final one, equally fast on the desktop. The iPhone slows down when
  warm: 18 ms in the fourth round.
- **Tried and left out:** holding the RSP's registers in locals through a stretch without a branch. The same time on both phones and the desktop.
- **Safari ran out of memory** on the test page's fifth loading in one tab, twice. The program reserves 2 GB of addresses each time;
  whether the page itself can meet that is not known.

- **The same as the interpreter**, in Node: the sound of 900 fields with buttons pressed and a save state each 150,
  with the compiler off and on, in both programs, 67 ROMs. The last build: all of them again. One of them, a Virtual
  Console dump of Mario Tennis, had nothing to compile. A state loaded, `web_flush` and three games one after another
  in one page: the same too.
- **Found by that**, in Pokémon Snap alone: a cycle's difference after one module had replaced another, as the times of
  stretches are kept by address and memory is used again. `rsp_time_forget` drops them.
- **The RSP's regions** are joined only with what IMEM holds at the time. Before, two overlays that share words could
  join into one that never ran: 73% of Kirby 64's heaviest scene stayed interpreted, now 5%. Traces read from a file are
  still joined as before, so the desktop's recompiler does not gain from it yet.
- **Looking code up:** a region is compared with IMEM once after each change. Before, Kirby 64's heaviest scene made 27,500
  comparisons a field, after 80 changes.
- **Compiling:** 2 to 18 regions and 2 to 9 modules a game in 2,400 fields (34 ROMs), up to 1 MB each. The page's own
  thread works on a module for 4 ms at a time between fields, and the browser compiles it beside the game: the first one
  took 0.2 to 0.5 s on the phones, once 1.9. Above 64 regions (n64-systemtest: 379) nothing more is compiled.
- `web/test.js`: random microcode with overlays that come and go, beside the interpreter; in CI. It fails without
  `rsp_time_forget`, and with a wrong cycle for a taken branch.
- Natively: the C and Python tests of the N64; Pokémon Snap recompiled, 1,500 fields in lockstep with the interpreter.
- Not checked: Firefox, the final build on a phone, 2x and 4x, longer play, the sanitizers.

## 2026-12-24 · The arrows as the game needs, and v1.1.0-rc.1 on phones

A player could not choose "No thanks!" at Kirby 64's instructions on a phone: the directions move the stick, and
the game reads the D-pad alone. `arrows` has a new default, `auto`: the D-pad for the games in a list, by the header's ID.

- **The list:** 491 titles, one version each, played by the script to 4 moments (1,200 to 4,800 fields), and from each
  the directions pressed as the stick and as the D-pad, the picture compared with that of no press: 36 answered the
  D-pad and never the stick. Of these, 11 a second time in play with the pause menu left: 7 answer the D-pad
  alone there (Dr. Mario 64, Fighters Destiny and its second, F-Cup Maniax, Puyo Puyo Sun, Puyo Puyoon Party, Tetris 64).
  Virtual Pro Wrestling 64 answers both. Magical Tetris Challenge, The New Tetris and Rugrats never came to
  play, so they are not listed, nor are the rest,
  not tried in play: a game may read the D-pad in its menus and the stick in play.
- **Kirby 64** with nothing set: "No thanks!" can be chosen, and Kirby moves in the first level; with `stick` neither.
- `tests/n64/test_window.py`: `auto` gives a listed ID's game the D-pad, and others the stick.
- **The page on retrocast.github.io**, by a player, Kirby 64: an iPhone 16 runs it at 100% at 1x with a little crackle in
  the sound, 90 to 100% at 2x and 70 to 100% at 4x with more; a Redmi (model not known) at about 40%, not playable.
- Not checked: the other listed games past their first match or stage, a phone after the change.

## 2026-12-24 · The browser page's speed after the two speed changes

The page built from 9b90a7d (before both) and from 5ee02f8 (after), Edge headless on a 32-thread desktop, 1x, no input,
1,500 fields, a fresh page each time, the builds in turn, nothing else run beside them. Median of 4 runs, ms a field by
300 fields:

| Game | One thread, before | after | Threads, before | after |
|---|---|---|---|---|
| Kirby 64 | 6.2 6.4 15.9 27.8 25.5 | 4.8 5.2 14.3 24.3 23.1 | 2.5 2.2 7.8 21.4 17.5 | 1.8 1.8 6.4 19.0 15.4 |
| Majora's Mask | 10.1 14.4 16.1 14.2 15.7 | 8.1 12.7 13.9 12.9 14.3 | 5.6 6.3 7.2 6.2 7.7 | 4.4 5.3 5.9 5.1 6.6 |
| GoldenEye | 6.0 13.9 14.3 9.6 10.4 | 4.9 12.9 12.8 8.1 9.2 | 3.5 8.4 8.2 4.9 4.7 | 2.8 7.7 8.0 4.8 4.8 |

- 11 to 13% less time on one thread in every pair of runs. With threads 6 to 17% by the medians; one of GoldenEye's four
  pairs was 8% slower.
- The desktop ran most of these about 40% slower than the day before. In the fastest of 5 runs, Kirby 64's heaviest
  scene with threads takes 13.7 ms, before 15.2 (15.0 in the entry on threads).
- Not checked: Safari, Chrome, Firefox, phones, 2x and 4x.

## 2026-12-24 · Recompiled VR4300 and RSP

Sampling the main thread of the game-specific builds at db77d39 found 2.0–3.4% of samples
in `vr4300_special`. Inlining it lets GCC select the operation at compile time. In Super Mario 64,
`rsp_time` fell from 6.2% to 0.8% of samples after caching alternate pipeline states for
generated code. In Ocarina of Time, `rsp_run` fell from 14.1% to 4.5%. Matching smaller
pieces of IMEM keeps unchanged code running through partial overlays. If the last instruction
of a stretch cannot start in this slice, the interpreter runs the remainder without retrying it.

Windows, Ryzen 9 9950X, MinGW GCC 15.3.0 Release, native resolution. The interpreter and
old recompiler were built from db77d39. Both recompilers used byte-identical 600-field traces
(`AUTO_HINTS_FRAMES=600`, `EMBED_ROM=OFF`). Ran `n64_headless` and the game-specific
headless runners with `ROM --frames 600 --play` on logical processors 16–31. Times include
startup and are medians of three runs rotating the order of the three builds.

| USA game | Interpreter s | Old s | New s | Speed vs old | Speed vs interpreter | RSP recompiled |
|---|---:|---:|---:|---:|---:|---:|
| Banjo-Kazooie | 2.739 | 2.148 | 1.958 | +9.7% | +39.9% | 94.74% → 94.74% |
| Ocarina of Time | 1.711 | 1.410 | 1.105 | +27.6% | +54.8% | 51.27% → 93.62% |
| Star Fox 64 | 2.045 | 1.360 | 1.178 | +15.4% | +73.6% | 92.50% → 93.24% |
| Super Mario 64 | 1.947 | 1.292 | 1.067 | +21.1% | +82.5% | 90.39% → 92.13% |
| Yoshi's Story | 0.495 | 0.360 | 0.324 | +11.1% | +52.8% | 87.20% → 94.71% |

Summing the medians gives 16.7% more fields per second than the old recompiler and 58.7%
more than the interpreter. Whole-process cycles (`QueryProcessCycleTime`) totaled 83.224,
71.944 and 66.715 billion respectively for interpreter, old and new. VR4300 coverage was
unchanged in every game (94.52–97.01%).

Both recompilers matched the interpreter under `--diff --coverage` after every field in all
five games. The new build also matched for 1,200 fields per game, twice the trace length,
including registers, caches, timing, RSP and RDP state, RDRAM and its ninth bits, picture
and sound. CTest passed 11 of 11 including the new partial overlay check. The N64 Python
suite passed 3 of 3 with the known n64-systemtest failures unchanged.

GCC 16.2.0 hit internal compiler errors on generated Banjo-Kazooie and Super Mario 64
files at db77d39, so the comparison above used GCC 15.3.0.

**GCC 16.2.0**, the releases' compiler, both commits of this branch against 614f1e5, on the same desktop with default
scheduling; seconds, medians of three rotating runs of 600 fields, the same 600-field traces:

| USA game | Interpreter | Recompiled |
|---|---:|---:|
| Banjo-Kazooie | 3.24 → 2.71 | 2.24 → 1.95 |
| Ocarina of Time | 2.05 → 1.72 | 1.51 → 1.16 |
| Star Fox 64 | 2.34 → 1.99 | 1.41 → 1.17 |
| Super Mario 64 | 2.34 → 1.92 | does not compile → 1.08 |
| Yoshi's Story | 0.64 → 0.52 | 0.38 → 0.33 |

- **The compiler's crash:** at 614f1e5 it stops in `vr4300_special` (its `waccess` pass) on one of Super Mario 64's files,
  now and then without a message. With that function always inlined the file compiled six times of six, and
  Banjo-Kazooie, Star Fox 64 and Super Mario 64 compiled from traces of 6,000 fields. Its cause in GCC was not looked for.
- **The library:** 1,098 ROMs in the interpreter, 900 fields with scripted input: picture, sound and saved state the
  same as 614f1e5's; six are refused by both.
- **Recompiled:** the five games 1,800 fields beside the interpreter (`--diff`), and the three from 6,000-field traces 3,000: no
  difference. 93.1 to 95.1% of the CPU's instructions and 92.8 to 94.0% of the RSP's recompiled in those three.
- **WebGPU** in Edge on the RTX 4080: 660 pictures of the five games at 2x, and of Ocarina of Time at 4x too, the same as
  614f1e5's page. The committed shaders are what `tools/gen/shaders.py` makes.
- **The tests:** the new caches without their check of the state, the word or the stretch, LDV past DMEM's end and microcode
  matched whole each fail one (the stretches' cache once it is small enough for entries to meet).

Not checked here: Arm, the browser's speed, longer play.

## 2026-12-24 · VR4300 interpreter, RSP timing and VI scan shader

A local sampler of the main thread in the GCC release build found 34–55% of samples in
`vr4300_step` and `issue` together. Star Fox 64 spent another 33% in `rsp_run`. The interpreter
now fetches, issues and advances in one loop, still checking interrupts, interlocks and timers
each instruction. The RSP keeps alternate times keyed by the instruction and incoming pipeline
state. It uses wide transfers for contiguous LDV and SDV, and signed multiply-high where SSE2
is already enabled. The VI shader skips the second row where the two slots coincide.

Windows, Ryzen 9 9950X, MinGW GCC 16.2.0 Release against 614f1e5. Native resolution,
`n64_headless ROM --frames 600 --play`, no game-specific recompile. Medians of three runs per
build alternating the order, including startup, both restricted to logical processors 16–31
for this measurement. CPU seconds and cycles are for the whole process.

| USA game | Elapsed s | Speed gain | CPU s | Billion CPU cycles |
|---|---:|---:|---:|---:|
| Banjo-Kazooie | 3.308 → 2.791 | 18.5% | 8.062 → 7.375 | 34.004 → 31.684 |
| Ocarina of Time | 2.072 → 1.761 | 17.7% | 4.172 → 3.672 | 18.506 → 17.157 |
| Star Fox 64 | 2.404 → 2.062 | 16.6% | 3.859 → 3.516 | 16.487 → 14.897 |
| Super Mario 64 | 2.413 → 1.998 | 20.8% | 3.766 → 3.688 | 17.378 → 15.466 |
| Yoshi's Story | 0.656 → 0.527 | 24.5% | 1.188 → 0.812 | 4.870 → 4.295 |

Summing the medians gives 18.8% more fields per second, 9.4% less CPU time and 8.5% fewer
CPU cycles. With default scheduling the first run of three pairs gave 14–25% more fields per
second in four games. Banjo-Kazooie varied considerably (3.223 → 4.236 s in that run).
Five more pairs with default scheduling gave 3.229 → 2.728 s for Banjo-Kazooie (+18.4%).

A local build linked both versions of the CPU and RSP into the headless runner for `--diff`.
All five games agreed after every field on registers, caches, timing, RDP, RAM including ninth
bits, picture and sound. At 2x on a Direct3D 12 RTX 4080 the rolling hashes of all 600 GPU
pictures also matched per game. An isolated 4x scan with gamma and noise, 512 dispatches
per batch, took about 32 → 26 µs per dispatch with Y step 1024 and about 31 µs on both
with step 682. The two interpolation formulas agreed on all 2,097,152 input combinations.

`ctest --output-on-failure` passed 11 of 11 including 48 GPU pictures at each of 1x, 2x and 4x,
the new pipeline and DMEM checks, and dillonb's ROMs. `python -m unittest discover -s tests/n64 -t .`
passed 3 of 3 with the known n64-systemtest failures unchanged. No measurements of power,
other GPU backends, browser performance, long gameplay or game-specific recompile speed.

## 2026-12-24 · Less work for the VI and the drawing threads

The VI keeps three source rows per band, compares all three channels together for dither and skips
unused vertical samples. Small batches stay on the calling thread. Only workers that took the job
need to finish. The scaled GPU pass reuses filtered lines until RAM or VI settings change, still
scanning each field with its own noise.

Windows, Clang Release, against 9b90a7d. Median of three alternating runs of
`n64_headless ROM --frames 600 --play` per build at native resolution, including startup.
CPU seconds and cycles cover the whole process (GetProcessTimes and QueryProcessCycleTime).
The last column counts GPU filter dispatches in separate 2x runs on a Direct3D 12 RTX 4080.

| USA game | Elapsed s | CPU s | Billion CPU cycles | GPU filters |
|---|---:|---:|---:|---:|
| Banjo-Kazooie | 3.391 → 3.314 | 8.078 → 7.609 | 33.141 → 31.514 | 569 → 231 |
| Ocarina of Time | 2.163 → 2.082 | 4.078 → 3.719 | 18.866 → 16.946 | 520 → 390 |
| Star Fox 64 | 2.507 → 2.449 | 3.797 → 3.469 | 17.008 → 15.345 | 507 → 445 |
| Super Mario 64 | 2.538 → 2.445 | 3.703 → 3.984 | 17.451 → 16.007 | 354 → 310 |
| Yoshi's Story | 0.678 → 0.647 | 1.328 → 0.969 | 5.576 → 4.703 | 272 → 260 |

A local headless harness waited for each scaled picture. The rolling hash of both pictures and
sound every field and RDRAM every 60 fields matched the previous build in each game.
`ctest --output-on-failure` passed 11 of 11, including 48 GPU pictures per scale at 1x, 2x and 4x
against the C renderer. `python -m unittest discover -s tests/n64 -t .` passed 3 of 3 with
the same known n64-systemtest failures. `node --check` passed for rdp_web.js.

With GCC 16.2, the releases' compiler, on the same desktop; medians of three alternating runs of 600 fields, elapsed and CPU seconds:

| USA game | Elapsed 1x | CPU 1x | Elapsed 2x | CPU 2x |
|---|---:|---:|---:|---:|
| Banjo-Kazooie | 4.83 → 4.55 | 12.83 → 10.67 | 5.51 → 5.19 | 44.88 → 41.91 |
| Ocarina of Time | 2.79 → 2.64 | 6.50 → 5.42 | 3.44 → 3.16 | 24.84 → 20.23 |
| Star Fox 64 | 3.40 → 3.27 | 5.61 → 4.92 | 3.61 → 3.39 | 17.38 → 13.47 |
| Super Mario 64 | 3.35 → 3.26 | 5.50 → 5.28 | 3.45 → 3.33 | 15.56 → 13.48 |
| Yoshi's Story | 0.97 → 0.89 | 2.05 → 1.48 | 1.23 → 0.99 | 7.52 → 4.92 |

- **The VI's code** beside 9b90a7d's: 16,000 pictures of random memory and settings and 40,000 bands at 2x and 4x: the same.
- **The five games**, 900 fields: the picture at 1x and 2x, the sound and the saved state are the same.
- **WebGPU** in Edge on the RTX 4080: 660 pictures of the five games at 2x, and of Star Fox 64 at 4x too, the same as 9b90a7d's page.
- **Threads:** 12 runs of `n64_tests` under ThreadSanitizer: no race.
- **The reuse:** without the clearing after a drawing, or after a CPU write, `n64_rdp_gpu_test` fails.

Not checked here were power consumption, overall GPU utilization, longer play, and processors with few cores.

## 2026-12-24 · A nightly thread check, and the race it found

`-DSANITIZE=thread` builds with ThreadSanitizer, and `threads.yml` runs the machine's self-checks (20 times) and the
recompiled test ROM with it every night. A new self-check resets the machine, loads states, changes the scale and closes while
the scaled thread still draws.

- **Found:** a reset filled the RDP's two tables again while the scaled copy's threads read them, so a pixel of the last
  picture at 2 or 4 times before a reset could be wrong. The machine never reads that picture. The tables are filled
  once now.
- Clang 21 on Linux, 18 runs of `n64_tests` each: the race was reported in 9 before the fix, in none after.
- The recompiled test ROM in lockstep, now also at twice the resolution: no race.
- Not checked: the window's own thread (the frontend) and the card's drivers.

## 2026-12-24 · `--diff` compares the RDP, the picture and the sound too

`n64_headless --diff` left out the RDP's state, RDRAM's ninth bits, the picture, the sound, COP2's latch and
the interrupt lines. It compares them now, after every field as before.

- Each new part changed by one bit in one of the machines, in turn: found every time.
- **Five recompiled games**, 1,500 fields with input: Banjo-Kazooie, Ocarina of Time, Star Fox 64, Super Mario 64 and
  Yoshi's Story: no difference. 93.0 to 95.8% of the CPU's instructions and 83.0 to 93.2% of the RSP's recompiled.
- Left out: `after`, `in_delay` and `branch_pc`, which every instruction sets again before it reads them, and what only recompiled
  code keeps.
- The site's pictures of ten games, taken without input at a field chosen for each (`site_data.py`), by eye.

## 2026-12-24 · P8: in the release, and the library beside Mupen64Plus-Next

The Nintendo 64 joins the default `SYSTEMS`, CI, the release kit, the browser page and the site.

- **A ROM without a region letter** in its header (betas, prototypes, homebrew) ran as a PAL console:
  `strchr` finds the end of its string too. Ten that stayed blank or never set the VI up now show a picture
  (Doubutsu Banchou, Toon Panic, two betas of Blues Brothers 2000, Hercules...); none of the 60 got worse.
  New check in `n64_tests`.
- **The library**, 1,102 ROMs with input (`site_data.py`): 1,065 boot, 24 stay blank and 13 are refused.
  By game, 512 of 520 boot. The blank ones: betas, prototypes, Wii Virtual Console files, Wide-Boy64 CGB, and one release
  sold in shops, Wayne Gretzky's 3D Hockey '98 (Europe). Its sound thread builds its first list 0.65 ms before the
  main thread registers its music; the RSP's microcode then asks for a DMA of length -1, which wipes DMEM.
  How long a console takes there is not known. The refused: cheat cartridges and the modem (own boot chips), four betas or
  demos, one Wii file. The LodgeNet files refused on 2026-12-23 load: most likely that run took the small second file
  in their archives.
- **Beside Mupen64Plus-Next** (`tools/reference/n64_mupen_sweep.py`; angrylion's renderer, a Controller Pak in both),
  no input, fields 600 and 1200, each against its closest picture up to 180 fields away: 2,134 pictures of 1,067 ROMs,
  80.6% of them with 95% of the pixels within 8 levels. The 66 releases below 90%, again with up to 600 fields:
  then 952 of the 1,067 ROMs have a picture at 95% or more, 1,044 at 75%.
- **What is left**, some 40 of the lowest by eye: the same scene at another moment or with other random
  numbers, and noise from the VI's dither on black. Not a fault of the picture in any. Two differences to know:
  NASCAR 2000 and Virtual Chess 64 are one line higher here; in NASCAR 2000 the framebuffer and the game's table of
  video modes are the same as there, and Carmageddon 64 with the same VI registers matches. Turok (Europe, Germany,
  Japan) goes on to its intro here and waits in its Controller Pak menu there; which a console does is not known.
- Not compared: 15 ROMs at another size or without a picture there (World Driver Championship and Stunt Racer 64, which
  show theirs here), 9 whose run there took over 4 minutes, one that crashes it.
- **n64-systemtest** in CI (`tests/n64/test_systemtest.py`): 6 of 4689, 3 of 1616 and 9 of 9 cycle tests fail, each by name.
- **All 15 systems in one build**: GCC with warnings as errors, CTest 39 of 39 (3 skipped, no data), the Python tests pass. Clang with
  ASan and UBSan, the Nintendo 64 alone: CTest 11 of 11, its Python tests, no reports.
- **The release archive** for Windows x64, made here: the kit recompiles dillonb's `basic.z64`, 30 fields in lockstep.
  `retrocast.exe` grows from 8.8 to 9.7 MB.
- **The browser page** with every system: `test.js` with a Game Boy game in both programs; in Edge a first and a second visit,
  a forced reload, Kirby 64 at 1x, 2x and 4x, a state, a reset, six restarts, then a Game Boy game.
- **Arm** (CI's Mac): `vr4300` failed. Arm looks for a result too small before it is rounded, x86 and the console after, so
  one rounded up to the smallest normal number raised Underflow, without FS an unimplemented operation. There
  `vr4300_float.h` now asks its software. Clang for Arm under QEMU: the same failure before, 20 million comparisons
  the same after; x86-64 as before.
- Not checked: the release archives of the other platforms, the page after the region fix.

## 2026-12-23 · Threads in the browser page

A second program built with threads (`retrocast-threads.js`), and `core/frontend/web/sw.js`, which adds the two
headers a browser wants for them. `<meta http-equiv>` cannot set them: tried, the page stays without.

- **The page** on a server that sends no such headers, Edge 159 headless: a first visit loads itself again once and has
  threads, a second at once. Without: a build that lacks the second program, one whose program is cut short, a forced
  reload. Kirby 64 at 1x, 2x and 4x, a state, reset, a shader, six restarts, the Game Boy game, Majora's Mask after it.
  Firefox: both games and 2x in C. A request like the visit counter's, to another server, arrives.
- **The same pictures and sound** as without threads: 14 games, 600 fields with Start pressed, at 1x. At 2x in C, four
  games, 400 fields: the sound the same, every picture one of the other's, on time or up to two fields late, as the
  window shows them when it runs ahead.
- **Time** in Edge on a 32-thread desktop, no input, ms a field by 300 fields, each game's fastest of 4 or more runs:

| Game, 1x | One thread | Threads |
|---|---|---|
| Kirby 64 | 4.4 4.6 11.4 19.7 18.5 | 1.8 1.6 5.4 15.0 12.4 |
| Majora's Mask | 7.3 10.5 11.6 | 3.8 4.2 5.0 |
| GoldenEye | 4.5 10.6 12.3 | 2.7 7.1 6.9 |

  With other programs running, about a third of the runs were up to half as slow again or more, with and without threads;
  all seven threads were counted in nine runs of GoldenEye, slow ones too. The Game Boy, SNES and Genesis run no
  slower in the program with threads.
- `core/frontend/web/test.js` passes with both programs in Node; CI runs both once the N64 is in the default `SYSTEMS`.
- Not checked: GitHub Pages itself, Safari, Chrome, phones, computers with few processors, all systems in one build.

## 2026-12-23 · WebGPU in the browser page

`gpu/rdp_web.c`, `gpu/rdp_web.js`, and WGSL from the same `rdp.hlsl`: the scaled pass on the card in the
page, for `resolution` 2x and 4x.

- **Pictures:** 14 games, 300 fields, every 25th read back from the page's canvas, against the C pass's
  natively: the same at 2x and 4x in Edge 159 on an RTX 4080; Kirby 64 at 2x on the Radeon
  Graphics. Firefox, whose WGSL compiler is another, on four games. Before a game's first picture
  the page is black and the native program has none.
- **The page:** a game opened, 4x set and opened again, reset, a state saved and loaded, a display
  shader, pause, saves flushed, a Game Boy game after it and back; by its own numbers and by eye. A card lost while
  a game runs: it goes on at the console's resolution, and at 2x in C when opened again.
- **Time** in Edge, 900 fields alone, ms a field at 1x, 2x and 4x: Majora's Mask 13.9, 11.9 and 12.6;
  GoldenEye 12.1, 11.7 and 12.3. A scene of Kirby 64's takes 21 to 23 with all: 80% speed. The first use of the card
  takes 0.9 to 1.5 s, then under 0.15.
- The native build after the change: `n64_rdp_gpu_test` and two games on the card, 14 games in C at 2x: the same.
- Not checked: Safari, Chrome, phones, a page with Intel's or Apple's GPUs; SwiftShader gave an adapter and did not finish.

## 2026-12-23 · In the browser page

The page (`core/frontend/web`) builds with the N64. WebAssembly has neither rounding modes nor
the exceptions' flags, so `cpu/vr4300/vr4300_float.h` works both out in software there.

- **The arithmetic:** 4,000,000 rounds of random and extreme operands in the four rounding modes, each an
  operation in both widths and three conversions: the results and flags of the x86-64's FPU. New in `vr4300_tests`.
- **n64-systemtest** in WebAssembly (Node): 6 of 4689 fail, the same as natively, and the timing set the same.
- **Games:** 14, 600 fields: RDRAM, ninth bits, registers, cycles, sound and picture as natively,
  and the 2x picture too. The page's own test with three games: saves, states and flushes hold.
- **Time** in Node on this desktop, one thread: 6 to 12 ms a field in four games, 28 the worst field.
- A saved state is not read by the other kind of build: the page's pointers are half as wide.
- The native build: n64-systemtest and CTest as before; GCC and Clang with warnings as errors, ASan and UBSan: no reports.

## 2026-12-23 · The scaled pass on the GPU: every mode, and in the window

All of the scaled thread's work on the card: two cycles, LOD, both texels, noise, YUV,
copies and fills, what the CPU writes, and the VI's filters. `resolution` takes `4x`.

- **Bytes:** `n64_rdp_gpu_test`, 890 drawings of 1,143 primitives and 20 pictures at each of 1x, 2x and
  4x: the C pass's on a GeForce RTX 4080 and a Radeon Graphics (Ryzen 9 9950X), each with
  Direct3D 12 and Vulkan. At 1x 209 primitives are left out: they need the pixel before.
- **Games:** 19, 600 fields each: every picture, and the image and depths of every
  drawing in 2 of 100 fields. The same at 4x on the RTX with both APIs and on the Radeon with
  Direct3D 12, and at 2x on the Radeon with Vulkan. Four of them with a state loaded and a
  reset on the way.
- **Fault found by GoldenEye:** one primitive larger than 1280 x 1024 dots was left out at 4x, as the
  tiles' list was too short. It now holds 4096 x 4096, and the test fills that.
- **Changed on purpose:** scaled, the first of two blends reads its own pixel
  ([why](renderer.md)); so the 2x and 4x hashes in `n64_tests` are new. The VI's noise is
  worked out from field, line and dot, not from the dot before: at 1x too other noise, no more of it.
- **The machine:** sound of 14 games over 600 fields as before the change; states too, but for that noise
  in the picture they hold (10 games: one step, or within what the noise makes of one colour under gamma). At 1x, 2x and 4x the same states and sound.
- **The window:** Kirby 64 at 4x (Direct3D 12), Majora's Mask at 4x (Vulkan) and GoldenEye at 2x, 1,500
  fields, by eye; without a card 4x becomes 2x with a note. Eight cards opened and closed in a row.
  A recompiled ROM's window runs 300 fields at 4x.
- **Time:** [the table](renderer.md).
- CTest 11 of 11, the Python tests pass; GCC and Clang with warnings as errors, ASan with
  UBSan and TSan on `n64_tests`: no reports. CI's compile of `frontend.c` lacked the VR4300's folder: added.
- Not checked: Metal (compiled, not run), Intel's GPUs, Linux's Vulkan drivers.

## 2026-12-23 · The scaled pass on the GPU: one mode

`gpu/rdp.hlsl`, `gpu/rdp_gpu.c`: one-cycle primitives with one texture, shade and
depth, as a compute shader, against the C pass. The other modes are made this one,
for both sides, so that their shapes, textures and blending are compared too.

- **Bytes:** the display lists of 8 seeds, 221 drawings of 519 primitives, at 1x, 2x and 4x: the
  same colours, ninth bits and depths on a GeForce RTX 4080 and a Radeon Graphics
  (Ryzen 9 9950X), each with Vulkan and Direct3D 12. New: `n64_rdp_gpu` in CTest.
- **Games:** 14, 1,500 fields of scripted play, 2 of every 250 compared at 4x, 12 games on
  the Radeon and 2 on the RTX: the same.
- **Faults found by the second GPU:** AMD's Vulkan driver took the coverage for 0 after a condition
  that tested it twice (now two conditions); the last 16-bit pixel of RDRAM was read
  and written one place off.
- **Time** at 4x: mean 2.8 ms a field on the Radeon and 0.2 on the RTX,
  at most 8.8 and 0.9 ([table](renderer.md)); about the same without the depth test in most games.
- **The machine:** states and sound of 14 games over 600 fields at 2x as before the change.
  CTest 11 of 11, the Python tests pass; GCC and Clang with warnings as errors,
  ASan with UBSan and TSan on `n64_tests`: no reports.
- Not checked: Metal (the shader is compiled for it, not run), Intel's GPUs, Linux's Vulkan drivers.

## 2026-12-23 · BattleTanx starts: the time IPL3 takes

BattleTanx (USA) crashed at 0.497 s, before its first picture: `osContInit` sets a
timer if less than 0.5 s has passed, and the game has not set libultra's timers
up yet. IPL3 sets Count to 0 and then RDRAM up, which here it skips: 97 ms were
not counted. `n64.c` counts them; `frontend.c` keeps their silence out of the queue.

- **The time:** IPL3 with ares's model of the RDRAM chips, outside the repository, on this
  machine's own timing: 98.4 to 99.3 ms to the first DMA with the 6102, 6103, 6105
  and 6106, 1.3 to 1.5 before; 95 to 105 over chips that need less or more current.
- BattleTanx: its menus and first level, 3,000 fields with input, by eye. New check of
  the time in `n64_tests`; CTest 10 of 10; the Python tests pass.
- **The library:** 470 USA files (betas, prototypes and revisions too), 1,500 fields each:
  no crash, and every game that showed a picture still does. 39 are refused, mostly
  LodgeNet's. 14 show no picture, nor before the change: eight prototypes with a
  black one (Dinosaur Planet, Nuclear Strike 64 of 1999-09-21, South Park Rally (two),
  Turok 3 (three), WWF No Mercy of 2000-09-11), and six that never set up the VI (Mario Tennis and
  Ogre Battle 64 for the Wii, GameShark Pro 2.0, betas of Doom 64, Glover and
  Hercules). Mario Tennis and Glover stop in IPL3's loop for a wrong checksum.
- n64-systemtest: 6 of 4689 and 9 of 9 cycle tests fail, as before. Five recompiled
  games, 700 fields in lockstep with the interpreter: no difference.
- Linux: GCC and Clang with warnings as errors, ASan with UBSan and TSan on `n64_tests`:
  no reports.
- Not measured on a console: the 97 ms.

## 2026-12-23 · The scaled picture on its own thread, and the library at 2x

`scaled.c`, `pool.c`: what the scaled pass needs is sent to a thread of its own.
`rdp.c`: rectangles are drawn as the console does, each pixel repeated.

- **The library at 2x:** 301 USA games, 1,500 fields of scripted play, 20 fields of
  each halved and compared with 1x: the mean, the worst column and the worst row.
  The pictures that stood out (37, then 41 after the fix) were looked at.
  - Faults found, all in rectangles, now gone: WCW Nitro (speckles), GT 64 (a grid),
    Road Rash 64 (marks between letters), Aero Fighters Assault (remains of text),
    Magical Tetris and Chameleon Twist 2 (a line at the edge). The mean
    difference over the library fell by a quarter.
  - Left: a thin seam in Off Road Challenge's dashboard, which is made of triangles.
  - BattleTanx shows no picture, at 1x either. No game crashed.
- **The thread changes no pixel:** Tarzan, 17 fields, the same bytes at 1x and 2x
  as without it, and the same hashes in `n64_tests`.
- **The game is the same:** 19 games' states and sound with the pass off, at 1x and at
  2x; at 1x the pass gives RDRAM again (134 million comparisons, no difference).
  Five recompiled games in lockstep with the interpreter, at 1x and 2x.
- **Time** as the window sees it, at 60 fields a second, 300 fields, ms:

| | 1x mean, worst | 2x before: late | 2x now: mean, worst, late |
|---|---|---|---|
| GoldenEye | 5.6, 10.6 | 150 | 7.5, 18.5, 1 to 4 (three runs) |
| Majora's Mask | 5.8, 6.8 | 295 | 10.7, 11.6, 0 |
| Perfect Dark | 8.1, 13.5 | 47 | 8.4, 14.4, 0 |
| Smash Bros. | 3.7, 4.7 | 0 | 6.3, 8.9, 0 |

- Held to 4 processors, 2x is too much for GoldenEye (151 of 300 late), Majora's Mask
  (298) and Perfect Dark (47); Smash Bros. has none.
- Linux, whole games at 2x: TSan, and ASan with UBSan, on GoldenEye, Mystical Ninja
  and Kirby 64: no reports, the same states. GCC and Clang with warnings as errors.
  CTest 10 of 10; the Python tests pass. The window at 2x: Tarzan and a PAL game.

## 2026-12-23 · Tarzan at twice the resolution

Reported by a player: vertical lines, and the picture in play moved sideways and
wrapped. Only at 2x; both faults were the scaled pass's own (`rdp.c`).

- **Moved picture:** a primitive without depth counted as writing depth from
  address 0, so a queue with both kinds synced everything below the depth buffer
  by the depth's rows, the picture included. The mismatches in the first line of
  RDRAM, left out in the entry below as harmless, were this. Now none is left
  out: 134 million comparisons at 1x in 19 games, no difference.
- **Vertical lines:** copy and fill mode draw the pixel their right edge is in; at
  2x only its first half was drawn.
- `n64_tests` has a check for each and fails without either fix.
- Tarzan (USA and Europe), 10 pictures each at 2x, by eye. The 19 games' states and
  sound are the same as before with the pass off, at 1x and at 2x.

## 2026-12-23 · Twice the resolution

`scaled.c`, `rdp.c`, `vi.c`: with `resolution = 2x` each primitive is drawn a
second time, into a scaled copy of RDRAM, and the VI shows that.

- **The game is the same.** 19 games, 900 fields, the state and the sound every
  100: identical to the version before with the pass off, at 1x and at 2x. Five
  recompiled games, 700 fields in lockstep with the interpreter, at 1x and at 2x:
  no difference.
- **The pass is right at 1x.** In the same 19 games it gave RDRAM again in
  410 million comparisons of 64 bytes, and the VI's picture in every field. Left
  out: a line that starts before address 0, which the copy does not hold.
- **At 2x** no reference exists. 15 games' pictures at field 1,100, halved, were
  0.0 to 5.3 of 255 from the console's on average, and were looked at.
- **Time,** ms a field, 200 fields of play, 32 threads, 8 of them drawing:

| | before | off | 2x | worst field, off and 2x |
|---|---|---|---|---|
| GoldenEye | 5.6 | 5.6 | 12.2 | 10.8, 22.7 |
| Majora's Mask | 5.8 | 5.8 | 12.6 | 6.8, 14.2 |
| Perfect Dark | 8.4 | 8.6 | 9.8 | 14.7, 21.1 |
| Smash Bros. | 3.6 | 3.6 | 7.0 | 4.8, 7.9 |
| Kirby 64 | 2.0 | 2.0 | 4.0 | 9.9, 11.0 |
| Mystical Ninja | 5.4 | 5.5 | 9.1 | 8.3, 13.9 |

- A field has 16.7 ms: at 2x single fields of GoldenEye and Perfect Dark are late.
- The window at 2x: one NTSC and one PAL game, 900 fields each, by eye.
- CTest 10 of 10; the Python tests pass. Linux: GCC and Clang with warnings as
  errors; ASan with UBSan, and TSan: no reports (the scaled pass in `n64_tests` only).

## 2026-12-23 · Cache misses in recompiled code

`vr4300_block.h`: a missing line of either cache is filled inside the block,
where before each miss left for the interpreter. The console's time is the same.

| | Instructions interpreted, before and now | CPU, ms per field | all, ms per field |
|---|---|---|---|
| Ocarina of Time | 8.5, 4.2% | 3.2, 2.7 | 7.0, 6.5 |
| Majora's Mask | 10.7, 5.7% | 2.1, 1.8 | 5.3, 5.0 |

- Those: a session of random input from a state where the player walks about, its
  own code recompiled; 4,000 fields, and the time over 700 fields, the mean of
  three runs. Recompiled programs grow by 14%.
- What Ocarina of Time still interprets: 2.2% for too little time before the next
  event and delay slots, 1.0% not recompiled, 0.8% misses.
- Both games in play, two sessions of 2,500 fields each in lockstep with the
  interpreter, RDRAM and the caches compared: no difference. Star Fox 64, Paper
  Mario, Turok, GoldenEye and Banjo-Kazooie, 700 fields: no difference; CPU
  instructions recompiled: 94.3, 96.7, 92.8, 97.1, 96.6% (92.3, 94.8, 90.2,
  95.9, 93.7% before).
- n64-systemtest's base set, its CPU code recompiled, 700 fields in lockstep: no
  difference, 6 of 4689 fail as before.
- n64_random_tests: 2,988,241 instructions the same. A new function writes a line
  of its own that the code cache has not and pushes it out to RDRAM. The test
  fails if any of the checks is taken out: the page's counter, the time of
  either miss, of writing back, of the rest of the stretch, a stale line.
- CTest 10 of 10; the Python tests pass. Linux: GCC and Clang with warnings as
  errors; ASan with UBSan, and TSan: no reports, the same states.

## 2026-12-23 · What matching moved overlays would gain

Measured before building it; not built. A build with the code one playthrough
ran, then sessions of another: 6,000 fields of random input each from a state
where the player walks about. "Moved" adds the overlays' code that differs only
by its address and relocated immediates, at its new address: the most the
feature could reach.

| Instructions interpreted | another playthrough's code | and the moved | and all of its own |
|---|---|---|---|
| Ocarina of Time, two sessions | 12.5, 12.8% | 9.1, 9.3% | 8.5, 8.6% |
| Majora's Mask, two sessions | 10.8, 10.6% | 10.7, 10.6% | not measured |

- Time, 1,500 fields of Ocarina of Time, two runs each: 10.4 and 11.1 s without
  the moved code, 10.3 and 10.7 s with it. The feature itself would gain less:
  its code has to read the immediates at run time.
- With all code known the rest is data cache misses (Ocarina 2.6%, Majora 2.6%),
  lines the code cache has not (2.3, 3.2%), and too little time before the next
  event or a delay slot (2.5, 2.9%).
- Not checked: later parts of the games, and other games with overlays.

## 2026-12-23 · The RDP's timing

`rdp.c`: a primitive takes what a console was measured to need, by its mode,
the pixels that pass, the banks its images lie in and the VI beside it. A list
sent by the RSP starts at the RSP's time, not the CPU's.

- Thar0's RDP-Timing-Tests, their 100 rectangles against the console times
  published with them: 0.3% off on average, 2.3% at most (the VI on); the VI
  off, under 2%. The model was fitted to these same numbers.
- n64_tests: 9 of them kept as a check, and that a list waits for the one
  before. CTest 10 of 10; the Python tests pass.
- A list's mean length in 19 games, before and now, fields 700 to 1,500: ms
  Majora's Mask 8.1, 12.2; Ocarina of Time 10.2, 14.7; Super Mario 64 16.2, 16.6;
  GoldenEye 14.3, 16.5; Yoshi's Story 5.9, 13.5; Castlevania 10.1, 17.3; Turok
  19.1, 23.2. Turok shows fewer pictures for it (403, 326), Ocarina of Time too
  (771, 720), GoldenEye a little (410, 400); the others the same within 1%.
- Majora's Mask's file select is said to run at 60 pictures a second on a
  console, with 10.7 to 16 ms of RDP work (wScottSh/ares, issue 11): the same here.
- 19 games, 1,500 fields with input, beside the build of before, by eye: the
  same scenes, no drawing faults.
- Star Fox 64, Paper Mario, Turok, GoldenEye and Banjo-Kazooie recompiled, 700
  fields in lockstep with the interpreter: no difference. n64-systemtest: 6, 3
  and 9 fail, as before.
- Four games go on from a save state as if they had not stopped. Linux: GCC and
  Clang with warnings as errors; ASan with UBSan, and TSan: no reports, the same
  states. The host's time per field is unchanged in five games.
- No console's times are published for triangles, short spans, fill, copy,
  texture loads and 32-bit images: assumed from the rectangles' and cen64's.

## 2026-12-23 · The RSP's and the cartridge's timing

`rsp_time.c`: a scalar and a vector instruction go in one cycle where they
can; loaded and vector registers, stores after loads and taken branches make
the next instruction wait, by ares's rules. The interpreter and recompiled
code share it. A PI DMA takes what the cartridge's header asks for (1 MB: 0.20 s,
0.11 s before), the CPU waits 20 cycles for an RCP register and 250 for a
word of the cartridge (0 and 125 before). Save states of before are refused
(version 4).

- The 6105's IPL3 has the RSP count while the first 1 MB is loaded, not while it
  is summed, as this log had it. The count was given; now it comes out at
  0x4dc9b, a console between 0x4c000 and 0x4ffff. The loop takes 7 cycles in
  the new timing, 4 before.
- n64-systemtest's timing set: 3 of 1616 fail, all loads with the VI on; the
  RSP's SLL passes. All 9 of the cycle set fail. Base: 6 of 4689, as before.
- n64_tests: new checks of the cycles of 12 instruction sequences and of a
  branch to an even and an odd word, of 4 DMA times, and of the pipeline kept in
  a save state. CTest 10 of 10; the Python tests pass.
- n64_random_tests: 2,759,117 instructions the same as the interpreter, the
  RSP's clock and pipeline compared too.
- Star Fox 64, Paper Mario, Turok, GoldenEye and Banjo-Kazooie recompiled, 700
  fields in lockstep with the interpreter: no difference. CPU instructions
  recompiled: 92.3, 94.8, 90.1, 95.9, 93.7%.
- 19 games, 1,500 fields with input, beside the build of before, by eye: no
  drawing faults. The scripted buttons meet some games at another moment
  (Ocarina of Time is at its first text, Kirby 64, Majora's Mask, F-Zero X, Mario
  Kart 64 and Wave Race 64 some fields apart).
- GoldenEye, Mystical Ninja, Paper Mario and Perfect Dark go on from a save
  state for 350 fields as if they had not stopped.
- Linux: GCC and Clang with warnings as errors; ASan with UBSan, and TSan, on
  n64_tests, n64_random_tests and two games: no reports, the same states.
- ms a field, before and now: interpreted, GoldenEye 8.4, 8.1; Paper Mario
  1.8, 1.8; Banjo-Kazooie 7.6, 7.7 to 9.0; Turok 7.5, 8.4; Star Fox 64 7.2,
  7.8; recompiled, 3.5, 3.3; 1.6, 1.6; 7.3, 7.5; 5.5, 6.0; 5.2, 5.7.
- Not measured on a console by any test here: the RSP's rules beyond SLL and
  IPL3's loop, the times of a register and a cartridge read.

## 2026-12-23 · The VR4300's pipeline timing

`cpu/vr4300/`: an instruction that names what the last one loaded, or the
FPU's last result, waits a cycle; the FPU's times by operand; an exception
takes 3 or 4 cycles more, a COP0 write 2, ERET 2, a likely branch's skipped
slot 1. Count's interrupt shows a cycle later, and Random counts as the test
has it. Save states of before are refused (version 3).

- n64-systemtest's timing set: 4 of 1616 fail, 912 before: 3 loads with the VI
  on (42 cycles, a console 43.25; 33 and 36) and the RSP's SLL. All 9 of the
  cycle set still fail: 7 change code the pipeline has fetched, 2 leave the
  next instruction's coprocessor number in Cause. Base: 6 of 4689, as before.
- vr4300_tests: 9 of 9, with a new check of 13 pairs of instructions.
  dillonb's n64-tests: 26 of 26. The Python tests pass.
- Star Fox 64, Paper Mario, Turok, GoldenEye and Banjo-Kazooie recompiled, 700
  fields in lockstep with the interpreter. At first all five differed: a load
  before an instruction left to the interpreter waited twice. n64_random_tests
  had missed it; it now uses loaded values at once, fails without the fix, and
  with it runs 2,759,117 instructions the same. The five: no difference; CPU
  instructions recompiled 92.6, 94.9, 90.6, 96.1, 93.8%.
- n64_random_tests got into an endless loop of two overlays' lines, so it now
  drops the code cache now and then.
- 19 games, 1,500 fields with input, beside the build of before: the same
  scenes, by eye; F-Zero X lines up other opponents, Perfect Dark's name entry
  is a letter behind.
- GoldenEye, Mystical Ninja, Paper Mario and Perfect Dark go on from a save
  state for 350 fields as if they had not stopped.
- Linux: GCC and Clang with warnings as errors; ASan with UBSan, and TSan, on
  n64_tests, n64_random_tests and two games: no reports, the same states.
- ms a field, before and now: interpreted, Majora's Mask 7.5, 7.6; Ocarina of
  Time 6.8, 6.9; Banjo-Kazooie 9.7, 9.4; Turok 9.2, 9.4; GoldenEye 13.0, 13.5;
  recompiled, Banjo-Kazooie 7.2, 7.5; GoldenEye 7.4, 7.4; Paper Mario 2.4,
  2.4; Star Fox 64 4.1, 4.3; Turok 7.9, 7.9.
- IPL3 of the 6105 leaves the RSP's count at 0x6aa95, one more than before: the
  CPU's stalls are not what is missing, and the count stays given.
- Not measured on a console by any test, so assumed: an interrupt's time (as
  other exceptions), LWC1 and LDC1 before the FPU (as the CPU's loads), and
  MUL being quick when either operand is a power of two. An uncached write
  still takes no time once the write buffer is full.

## 2026-12-23 · The Expansion Pak is found

`n64.c`: the boot leaves the RAM's size where IPL3 does (0x318, or 0x3f0 with
the 6105). IPL3 skips that part, as RDRAM is set up already, and games read 0.

- Perfect Dark's first screen: "N64 Expansion Pak detected", not detected
  before. The other 18 games draw as before at field 900, by eye.
- n64-systemtest (base): 6 of 4689 fail, as before.

## 2026-12-23 · The VR4300's caches

`cpu/vr4300/`: every cached access goes through a code cache of 16 KB and a
written-back data cache of 8 KB; a miss takes 48 or 41 cycles, a line written
back 40, a read of uncached RDRAM 32. Save states of before are refused
(version 2).

- n64-systemtest (base): 6 of 4689 tests fail, 52 before; all 46 of the
  caches pass. Its timing set: 912 of 1616 fail, 944 before; a miss and an
  uncached load are within a console's range with the VI off, and all 12 times
  of the CACHE operations are right.
- dillonb's n64-tests: 26 of 26. vr4300_tests: 8 of 8, with a new check of
  stale data and stale code.
- n64_random_tests, now with the CACHE operations and overlays that are not
  always written back: 2,446,242 instructions, the same as the interpreter.
- 19 games, 900 fields with input: each draws its scenes as before, by eye,
  now at other fields. The states of before no longer compare.
- Star Fox 64, Paper Mario, Turok, GoldenEye and Banjo-Kazooie recompiled,
  700 fields in lockstep with the interpreter, both caches compared too: no
  difference. CPU instructions recompiled: 92.6, 94.9, 90.7, 96.0, 93.8%.
- GoldenEye, Mystical Ninja, Paper Mario and Perfect Dark go on from a save
  state for 350 fields as if they had not stopped.
- Linux: GCC and Clang with warnings as errors; ASan with UBSan, and TSan, on
  n64_tests, n64_random_tests and two games: no reports, the same states.
- ms a field, before and now: interpreted, Majora's Mask 6.8, 7.5; Ocarina of
  Time 6.7, 6.6; Banjo-Kazooie 9.0, 9.7; Turok 7.6, 9.3; GoldenEye 13.2, 11.4;
  recompiled, Banjo-Kazooie 4.7, 5.4; GoldenEye 5.3, 5.3; Paper Mario 1.5,
  1.7; Star Fox 64 1.5, 3.1; Turok 4.3, 5.9 (the last two at other scenes).
- IPL3 of the 6105 leaves the RSP's count at 0x6aa94, a console between
  0x4c000 and 0x4ffff: the count stays given.
- Not checked: an uncached write's time (none is taken), and a cached access
  outside RDRAM, which hangs a console and here goes to the bus.

## 2026-12-23 · The RSP's microcode recompiled

`runtime/rsp_code.c`, `recomp/rsp_recomp.c` (new): microcode is traced and
recompiled with the CPU's code, with the interpreter's instruction bodies.

- n64_random_tests: random microcode (a main loop, three overlays, COP0 in
  delay slots, halts) with the random CPU code: 42,675 slices, 6,307,869
  instructions, the same as the interpreter; 2.9% of the RSP's were
  interpreted. With a wrong link address generated on purpose, the first task
  differs.
- Star Fox 64, Paper Mario, Turok, GoldenEye and Banjo-Kazooie, traced and
  recompiled, 700 fields with input in lockstep with the interpreter: no
  difference. RSP instructions recompiled: 92.6, 94.3, 94.5, 93.6, 94.9%.
- The interpreter is unchanged: 19 games, 900 fields, the same states and
  sound; n64-systemtest (base): 52 of 4689 tests fail, as before.
- Linux: GCC with warnings as errors, and Clang with ASan and UBSan: n64_tests
  and n64_random_tests pass. GoldenEye and Mystical Ninja in the interpreter,
  under GCC (900 fields), ASan and UBSan (300) and TSan (200): the same
  states, no reports.
- ms a field, interpreted and recompiled, whole and (RSP): Banjo-Kazooie 6.8,
  4.7 (2.5, 1.2); GoldenEye 9.1, 5.1 (1.6, 0.8); Paper Mario 2.2, 1.5 (0.3,
  0.2); Star Fox 64 2.6, 1.5 (0.8, 0.4); Turok 6.1, 4.3 (2.6, 1.6).
- Not checked: recompiled games on Linux or under the sanitizers, Arm64, and
  the window with a recompiled game.

## 2026-12-22 · The RSP's vector unit, eight lanes at once

`runtime/rsp_ops.h` (new, from `rsp.c`): each vector instruction works on
the whole register in the compiler's vector types; aligned loads and stores
move a register at once.

- 20 million random instructions (COP2, LWC2, SWC2 and the scalar unit, on
  random and edge values): registers, accumulator, flags and DMEM the same as
  the version that went lane by lane. With one comparison of VCH changed on
  purpose, 5343 differ. A smaller run is now in n64_tests, by its hash.
- 19 games, 900 fields with input: the same states and sound, byte for byte.
- n64-systemtest (base): 52 of 4689 tests fail, as before.
- ms a field for the RSP, interpreted, before and now: Turok 5.7, 2.6;
  Perfect Dark 5.2, 2.5; Banjo-Kazooie 4.1, 2.2; Ocarina of Time 3.0, 1.3;
  Majora's Mask 2.9, 1.3; GoldenEye 2.6, 1.5; Super Mario 64 2.6, 1.2;
  Paper Mario 0.5, 0.3.
- Not checked: NEON, and the plain code for a CPU with neither.

## 2026-12-22 · Mapped memory, faster

`cpu/vr4300/vr4300.c`: the pages the TLB translated lately are kept, so
code and data in mapped memory (GoldenEye, Perfect Dark) do not search its
32 entries for every access.

- 19 games, 900 fields with input: the state after every 100 fields and all
  of the sound are the same bytes as without it.
- n64-systemtest (base): 52 of 4689 tests fail, as before; the random code
  with a moving TLB, and recompiled Star Fox 64 and Paper Mario over 1000
  fields: no difference. New check: a TLBWI, another ASID and a page that is
  not writable each end what was kept.
- ms a field for the CPU and the rest, interpreted: GoldenEye 7.0, now 4.4;
  Perfect Dark 7.0, now 5.0. The whole field over eight games: 2.7 to
  11.8 ms (GoldenEye 10.5; it took 43.5 before this day's changes).
- Not checked: Linux and macOS for this change.

## 2026-12-22 · The VI's filters on several threads

`runtime/vi.c`: bands of 16 lines, on the RDP's threads. The gamma dither's
noise now starts again at each line, so its dots differ from before.

- 19 games, 700 fields with input: every picture is the same as the ones
  of the loop without threads (with the same change of noise); 16 of the
  games use the gamma dither.
- n64_tests' picture still has angrylion's hash. ThreadSanitizer,
  AddressSanitizer and UBSan over three games on Linux: nothing.
- ms a field: 1.6 to 3.3 before, 0.4 to 0.7 with 8 threads.
- Not checked: macOS, Arm64.

## 2026-12-22 · The RDP on several threads

`runtime/rdp.c` (a faster pixel path; primitives wait in a queue until their
pixels can be seen, then threads draw them by line), `runtime/pool.c`.

- 19 games, 900 fields with input: the state after every 100 fields and all
  of the sound are the same bytes as before both changes, on Windows
  (MinGW GCC); three of them the same bytes on Linux (GCC).
- The random display lists still give angrylion's hashes. New check: lists
  that load textures from where they have just drawn give the same RDRAM,
  hidden bits, TMEM and last pixel whether queued or drawn one by one; it
  fails when a load does not draw the queue first.
- ThreadSanitizer (200 fields), AddressSanitizer and UBSan (300) over
  GoldenEye, Mystical Ninja and Banjo-Kazooie on Linux: nothing.
- Recompiled Star Fox 64 and Paper Mario, `--play --diff`, 1000 fields: no
  difference.
- ms a field for the RDP, 400 fields with input from field 600 (32 logical
  processors, four games at once): before, with the faster pixels, with 8
  threads: GoldenEye 21.3, 15.0, 3.0; Majora's Mask 15.1, 10.2, 2.2;
  Ocarina of Time 12.8, 10.1, 2.1; Banjo-Kazooie 9.4, 7.3, 1.1; Turok 9.0,
  5.4, 1.5; Perfect Dark 6.5, 4.8, 1.0; Super Mario 64 5.0, 3.5, 0.5; Paper
  Mario 4.1, 2.9, 0.7. One thread is as fast with the queue as without it.
- The whole field then, interpreted: 4.3 to 14.9 ms; 16.7 is full speed.
- A primitive whose first blend reads the last pixel's memory cannot be split
  and is drawn alone: 0.14% of Perfect Dark's, 0.01% of Majora's Mask's,
  none in the other 17 games.
- Not checked: macOS, Arm64, a slower computer, the web build (one thread
  there).

## 2026-12-22 · Idle loops

`idle()` in `cpu/vr4300/vr4300.c` knew only "b self; nop" in kseg0. Paper
Mario waits in "j self" (71% of its instructions), GoldenEye and Perfect
Dark in "b self" in memory mapped by the TLB (80 to 83%).

- 19 games, 900 fields with input, interpreted: the state after every 100
  fields and all of the sound are the same as before, byte for byte.
- Seconds for those 900 fields (20 at once), before and after: Paper Mario
  18.0, 8.2; Perfect Dark 29.8, 14.4; GoldenEye 35.4, 21.4; the others gain
  little or nothing.
- Recompiled Paper Mario and Star Fox 64, `--play --diff`, 1000 fields: no
  difference; 97.0 and 92.6% of the instructions recompiled.
- n64-systemtest (base): 52 of 4689 tests fail, as before. CTest 10 of 10,
  with a new check that a skipped loop ends as a stepped one.
- Not checked: Linux, macOS; a recompiled GoldenEye or Perfect Dark.

## 2026-12-22 · P7: the build contract

`systems/n64/CMakeLists.txt` (`n64_recompile`), `recomp/main.c` (the ROM,
`.incbin`), `frontend.c` (the ROM inside, `NAME.misses`), `n64_headless`
(no ROM given, `--coverage`).

- `-DROMS` with Star Fox 64, Yoshi's Story, Mario Kart 64 and Ocarina of
  Time, brackets, a comma and an apostrophe in their names: traced for
  6000 fields each, recompiled and linked in 2 min 12 s (16 jobs).
  `NAME_headless --play --diff`, 1000 fields: no difference; 92.6, 93.1,
  96.1 and 95.8% of the instructions recompiled.
- `AUTO_HINTS=OFF`, `EMBED_ROM=OFF`, Star Fox 64: 0% recompiled; 900 fields
  in the window from a recording wrote `star_fox_64.misses`; built again,
  92.6% and no difference over the same fields; a second session found
  nothing new and left the file as it was.
- The window with the ROM inside: Mario Kart 64's program alone in a folder
  ran, and wrote its save, settings and misses there. A `NAME.misses` that
  is no trace is left as it is, with a message.
- `--coverage` first counted the skipped rounds of idle loops as recompiled
  (89% with no recompiled code); they are now in neither number.
- `n64recomp`: a file name with quotes, a backslash, `$`, `%` and an accent
  (Linux): the ROM is in the object, byte for byte. A file that is not a ROM
  and a missing one are refused.
- `tests/n64/test_recomp.py` on Windows (GCC); the same lockstep and the
  CTests on Linux with GCC and Clang, warnings as errors.
- ms a field, 800 fields with input, interpreted and recompiled: Star Fox 64
  5.9, 5.3; Yoshi's Story 4.6, 4.2; Mario Kart 64 6.2, 5.2; Ocarina of Time
  13.1, 12.4. The RSP and the RDP are most of it.
- Not checked: macOS and Arm64 (their sections for `.incbin` are written but
  not built), a 64 MB game, the release kit (P8).

## 2026-12-22 · P6: save states

`runtime/state.c`; `n64_run_frame` (n64.c) got a limit.

- A state after 700 fields with input, then 300 more: loaded in the same
  machine 30 fields on, and in another one, against a machine that never
  stopped. All 19 games of P5 end with the same machine (every byte of the
  next state, so RDRAM, registers and picture) and the same sound; again
  with the state after 450 fields. Star Fox 64, Ocarina of Time and Super
  Mario 64 the same with recompiled code.
- `tests/state_hashes.py`, with dillonb's `basic.z64`: MinGW's and Linux
  GCC's builds save the same bytes. The game is in `fuzz/run.sh` too.
- Values changed at random in the registers of eight games, and what the
  checks accept run a field or two under ASan and UBSan. It found a sound
  buffer at an odd address (a read past RDRAM) and a line of the VI years
  away (a hang), both now refused; then 37,641 tries, 29,076 accepted, none
  bad. `fuzz_state_n64` (Clang): about 1,300 runs, nothing found; a 13 MB
  state makes it slow.
- Found on the way: a VI whose picture starts past its last line never ended
  `n64_run_frame`, which would hang the window. A field now takes two
  fields' time at most; none of 1000 fields of each of the 19 games
  reaches it.
- `n64_tests`: there and back; six altered states and another game's
  refused, the machine unchanged. n64-systemtest: 52 failures, as before.
- The window: Ocarina of Time, F2 wrote its state and F4 kept it running;
  the file loads in `retrocast --headless`. Saving or loading takes about
  30 ms, the file is 13 MB (RDRAM and its ninth bits, not packed).
- Not checked: Arm64 and big or 32-bit machines, the web page.

## 2026-12-22 · P5: the window

`systems/n64/frontend.c`, `runtime/save.c`, `runtime/detect.c`; the pads
and the EEPROM in `pif.c`, the save chips' bus, the 48 kHz sound and the
reset in `n64.c`; the C buttons in the shared frontend (`PAD_C_*`).

- `n64_tests`: which chip a game has (12 headers), EEPROM (its block
  numbers wrap, busy for 6 ms), SRAM and its banks, both kinds of FlashRAM
  (ID, program, erase, status), the Controller Pak's two CRCs, a ramp
  through the AI at 24 kHz read back at 48 kHz.
- `retrocast --headless --play`, 1500 fields each: Star Fox 64, Super Mario
  64, Banjo-Kazooie, Yoshi's Story (past the halt of P4) and Ocarina of
  Time (4000). In the same way without the frontend: Super Mario 64 (PAL),
  Mario Kart 64, Wave Race 64, GoldenEye 007, Kirby 64, Perfect Dark
  (EEPROM), F-Zero X, Super Smash Bros. (SRAM), Majora's Mask, Pokemon Snap
  (the first FlashRAM), Paper Mario (the later one), Castlevania, Turok,
  Mystical Ninja (the pak). All reach their menus or play, with sound.
- Two faults found on the way. An EEPROM's answer left its first byte as it
  was: Super Mario 64 stayed black. Ocarina of Time wrote over its own code
  after some hundreds of fields: its RSP boot code does so on purpose, about
  once in 128 tasks, when registers the 6105's IPL3 leaves are not a
  console's. They need IPL2's words in IMEM, now there, and how long the
  CPU's checksum took, now given (`n64_rsp_break`): it ends too soon with no
  cache misses timed. The game now takes its good path (the word at 0x60b0).
- The window, with a recording: Majora's Mask made a file, and showed it
  when opened again; Mystical Ninja wrote its note in the pak without
  repairing the format; Ocarina of Time and Castlevania wrote theirs.
- A reset (Star Fox 64, Ocarina of Time, recompiled): 400 fields after it
  as 400 from power-on, in RDRAM, registers, cycles, picture and sound.
- Recompiled against interpreted (`--diff`), 800 fields: Star Fox 64, Super
  Mario 64, Ocarina of Time and Yoshi's Story the same. n64-systemtest: 52
  failures, as before. ASan and UBSan clean on `n64_tests` and 300 fields
  of four games.
- The interpreter in `n64_headless`, 600 fields, ms a field (16.7 is full
  speed): Star Fox 64 3.7, Super Mario 64 8.2, Ocarina of Time 9.0,
  Banjo-Kazooie 15.8.
- 13 systems built with it: their CTests, the shared Python tests and the
  Atari 2600's and 5200's pass (the other two that read sticks).
- Not checked: a real gamepad, the sound by ear, the web page in a browser,
  Dezaemon 3D's banks in the game, Arm64, the rest of the library.

## 2026-12-22 · P4: the recompiler

`cpu/vr4300/`: traces (`vr4300_regions.c`), the emitter (`vr4300_recomp.c`,
`vr4300_block.h`), matching by words at run time (`vr4300_code.c`);
`systems/n64/recomp/main.c`. The interpreter's side changed with it: RDRAM
read directly, Count, Compare and Random worked out when needed, "b self"
idle loops skipped to the next event, the RSP in slices of 128 cycles, the
FPU's rounding and flags through MXCSR on x86-64.

- The new interpreter against P3's, five games, 600 fields: before the
  RSP's slices, registers, RDRAM, SP memory and cycles the same every 50
  fields. With them the RSP's DMA counts from its own clock, so states
  move by some cycles; of 24 pictures (four games, every 100 fields) 23
  are the same, the other (Ocarina of Time, field 600) differs in 1583 of
  460800 bytes, all in one spot of 78 by 17 pixels; its cause was not
  looked for.
- Recompiled against interpreted (`--diff`, after every field: CPU, RSP,
  SP memory, the RCP's registers and events, RDRAM), 1500 fields with
  scripted input: Star Fox 64, Super Mario 64, Ocarina of Time and
  Banjo-Kazooie the same; Yoshi's Story over 600 (it halts, P5). Traced
  for 600 fields; interpreted of all instructions, skipped idle loops
  included: 0.7 %, 0.8 %, 1.2 % and 2.4 %.
- n64-systemtest's base set, recompiled in lockstep: the same, 52
  failures, as in P3. dillonb's 26 ROMs pass.
- `n64_random_tests`: random code, 42315 slices the same. Eight bugs
  planted one at a time (cycles not given back, a wrong EPC in a delay
  slot, words not compared, stores not counted, stores into the own page,
  a stale mapping, ...) all make it fail.
- ASan and UBSan (GCC, WSL): the random code, Star Fox 64 for 120 fields
  with `--diff --misses`, six broken trace files: no reports.
- Speed, 600 fields (10 s) on one core, MinGW GCC 16.2, no input:

  | Game | P3 | Interpreter now | Recompiled |
  |---|---|---|---|
  | Star Fox 64 | 9.4 s | 2.2 s | 1.9 s |
  | Ocarina of Time | 12.8 s | 5.3 s | 4.7 s |
  | Super Mario 64 | 15.8 s | 6.8 s | 5.8 s |
  | Banjo-Kazooie | 19.8 s | 9.4 s | 8.8 s |

  Recompiled code itself is 0.1 to 0.4 s of it (gprof); the rest is the
  RSP, the RDP and the VI's filters.
- Not checked: a game with TLB-mapped code (only the random test has it),
  Arm64, PAL, a sweep of the library.

## 2026-12-22 · P3, part 3: the RDP and the VI's filters

`systems/n64/runtime/rdp.c`: every RDP command drawn on the CPU (spans and
coverage, perspective, LOD, the texture unit, the combiner, noise and
dither, depth, the blender, copy and fill, the loads), and
`vi.c`: the VI's anti-aliasing, divot and dither filters, scaling, gamma
and its dither. Adapted from ParaLLEl-RDP's shaders. The reference is
Mupen64Plus-Next with angrylion's renderer: each side runs the same ROM,
which feeds the RDP and stops, and the memory they leave is compared.

- Real frames: the display lists of 27 frames (Banjo-Kazooie, Ocarina of
  Time, Star Fox 64, Super Mario 64 and Yoshi's Story, fields 90 to 1700)
  drawn again on both, 7 MB of RDRAM compared: 24 are the same in every
  byte. The other three (Ocarina of Time 800 and 1700, Star Fox 64 800) use
  random noise as dither; with twelve other seeds, all but 5 of their
  64452 differing pixels change with the noise, and its spread matches on
  every channel of Star Fox 64's.
- Random lists, one primitive each in random modes (noise left out):

  | Mode | Lists | Differ | By more than a pixel |
  |---|---|---|---|
  | 1 cycle | 8704 | 5 | 4 |
  | 2 cycles | 9984 | 64 | 22 |
  | 2 cycles, alpha compare | 3840 | 70 | 50 |
  | Copy | 2217 | 9 | 9 |
  | Copy from a YUV texture | 343 | 321 | 320 |

  Known misses: texel 1's alpha in the alpha compare at a line's last
  pixel, texel 1 with mipmaps in one cycle, a primitive's first pixel with
  anti-aliasing and depth compare, and copying YUV.
- Beyond the shaders, from comparing outputs: in two cycles the alpha
  compare and the last blend's shade alpha belong to the next pixel, and
  the first blend sees the last pixel's memory and depth slopes.
- The VI: three frames in 18 modes each (the filters, gamma, scaling,
  windows): the same in every pixel where no noise is asked for; gamma
  dither's spread matches. This found the VI's control register dropping
  its dither filter bit.
- n64-systemtest's base set: 4637 of 4689 pass (4630 before), no RDP test
  fails. Left: 46 the caches, 5 MI's repeat mode, 1 RDRAM register.
- 600 fields of the five games: all but Yoshi's Story reach their
  pictures. It halts by itself near field 280: its `osEepromProbe` finds
  no 16 Kbit EEPROM (P5). With one faked in a scratch copy it draws its
  title and its story.
- `n64_tests`: 64 random lists of three primitives, 1 and 2 cycles and
  copy; the hashes are those of angrylion's own framebuffers and picture.
  All 9 CTests pass with MinGW GCC 16.2 and `-DWERROR=ON`; GCC in WSL
  with ASan and UBSan: `n64_tests`, the five games (100 fields each) and
  180 lists of random words, without reports.
- Speed, interpreters and renderer on one core, 600 fields (10 s): Yoshi's
  Story 7.0 s, Star Fox 64 9.4 s, Ocarina of Time 12.8 s, Super Mario 64
  15.6 s, Banjo-Kazooie 19.5 s.
- Not checked: PAL, a sweep of the library, the RDP's timing.

## 2026-12-22 · P3, part 2: the RSP

`systems/n64/runtime/rsp.c`: the scalar unit with its delay slots, the
vector unit (multiplies and the 48-bit accumulator, compares and clips,
the reciprocals and roots from computed tables, every load and store), and
BREAK. It runs beside the CPU, instruction by instruction, at 62.5 MHz.
The SP's DMA now takes time (8 bytes a cycle, row by row) and queues a
second transfer, as the busy and full flags show.

- n64-systemtest's base set: 4630 of 4689 pass (4334 before). No RSP or SP
  test fails. The 59 failures: 46 the caches, 7 the RDP (tests the suite
  could not reach before now run), 5 MI's repeat mode, 1 RDRAM register.
- Super Mario 64, Star Fox 64, Banjo-Kazooie, Ocarina of Time and Yoshi's
  Story, USA, 600 fields each: every one runs its tasks to BREAK.
  Banjo-Kazooie's sound comes out of its own microcode (395461 of 406272
  samples nonzero; not listened to or compared). None gets past waiting
  for the RDP.
- `n64_tests`: a small RSP program (vector add and multiply, a
  reciprocal, a delay slot, a load across DMEM's end, BREAK). All 9 CTests
  pass with MinGW GCC 16.2 and `-DWERROR=ON`; GCC 15 with ASan and UBSan in
  WSL: n64-systemtest and the five games (200 fields each) without reports.
- Timing not checked: every RSP instruction takes one cycle (roadmap).
  The suite's timing set has no RSP tests; it fails 946 of 1616 on the
  CPU's own timing (memory, the FPU, register stalls).
- Speed, interpreters only: 600 fields in 8 to 9.5 s with the five games
  run at once, about real time.

## 2026-12-22 · P3, part 1: the machine without the RSP and RDP

`systems/n64/runtime/`: the physical memory map, MI's interrupts, the PI
(its DMA in ares's blocks, the bus latch, a CPU write in flight), the SI
and the PIF's RAM with the joybus (one standard pad), the VI's lines,
interrupt and a plain scanout (no filters yet), the AI's two buffers, RI
and RDRAM's registers, SP memory and its DMA (the RSP stays halted), and
the ISViewer port. The boot leaves the console as IPL2 does and runs the
game's own IPL3; the CIC comes from IPL2's checksum of the boot code.

- Super Mario 64 (6102), Star Fox 64 (6101), Banjo-Kazooie (6103),
  Ocarina of Time (6105, its challenge through PIF RAM) and Yoshi's Story
  (6106), USA: each boots through its IPL3 into the game and starts the
  RSP within 200 fields (`n64_headless ROM --frames 200`).
- n64-systemtest's base set (`n64_headless n64-systemtest-base.z64
  --until "Slowest tests"`) runs to its end: 4334 of 4689 pass. The 355
  failures: 293 RSP, 5 SP and 5 RDP (the RSP and RDP are next), 46 the
  caches (roadmap), 5 MI's repeat mode and 1 RDRAM register read (IPL3's
  RDRAM setup, which the boot skips).
- Fixed in the VR4300 by the machine's tests: EntryLo keeps a 20-bit PFN
  in the TLB; Random runs through all 64 values when Wired is above 31;
  LWL/LWR/SWL/SWR faults name the address itself; a narrow store passes
  the whole register to the bus, which the RCP sees.
- The CPU runner no longer runs n64-systemtest: the suite needs the
  machine. `vr4300_tests` and dillonb's 26 ROMs still pass.
- `n64_tests` (CTest `n64_machine`): byte orders, refusals, the joybus.
  All 9 CTests pass with MinGW GCC 16.2 and `-DWERROR=ON`; GCC 15 with
  ASan and UBSan in WSL: n64-systemtest and the five games (60 fields
  each) without reports.
- Speed, interpreter only: Super Mario 64 waiting for the RSP runs 1.7
  times real time on one core.

## 2026-12-22 · P2: the VR4300

`cpu/vr4300/`: MIPS III with 64-bit registers, delay slots and likely
branches, COP0 (exceptions and their vectors, Count/Compare, Random, the
32-entry TLB with 32- and 64-bit addressing, the latch unused registers
read), COP1 (single and double, the integer conversions, the 16
comparisons, the FR modes, the flags, enables and the unimplemented
operation) and COP2's latch. The instructions are one inline function of
the instruction word (`vr4300_ops.h`); the rest is out of line
(`vr4300.c`).

- `vr4300_tests`: 5 of 5 built-in checks (delay slots and likely
  branches, an overflow in a delay slot, a TLB refill, the timer
  interrupt, FPU results and flags).
- dillonb's n64-tests (`tests/fetch_test_roms.py --n64`, the `latest`
  release pinned by SHA-256): 26 of 26 ROMs pass, each by its own `r30`.
  The runner boots them as the boot code leaves the console (1 MB of the
  cartridge copied to the entry point) on a bare bus with the PI's DMA.
- n64-systemtest's base set, project64's release `v3.0.0-1d87f63`
  (run by hand: `vr4300_tests systemtest n64-systemtest-base.z64`, booted
  as libdragon's IPL3 boots it: the ELF found in the cartridge, its
  segments copied to RDRAM, the RAM size and the ELF's offset left in
  DMEM). 771 tests run before it waits for the RSP to halt; 604 pass. The
  167 failures: 121 need the machine (the cartridge and its DMA, PIF RAM,
  MI, RDRAM's registers, the RSP and RDP: P3) and 46 the caches (roadmap).
  No other CPU test fails. Fixed on the way: a branch in a delay slot
  counts from the outer target and an exception in that slot gives the
  inner branch as EPC; COP0 functions the VR4300 lacks do nothing (only
  RFE is reserved); BC1 with a condition above 3 is unimplemented; CACHE
  checks the word alignment; 32-bit addressing takes the segment from the
  low half, checks the upper half only above 0x80000000 and matches the
  TLB on the rest; user mode's reverse endian.
- The cycle and timing set (`n64-systemtest-base-cycle-timing.z64`): 802
  run, 1119 failures, as expected before the machine and cycle counts.
- All three runs built with GCC 15 under AddressSanitizer and UBSan in
  WSL: the same results, no reports.
- Windows MinGW GCC 16.2 Release, `-DSYSTEMS=n64 -DWERROR=ON`: all 8
  CTests pass (`vr4300`, `vr4300_dillon` and the shared ones).
- The FPU uses the host's IEEE operations in the console's rounding mode
  and maps the host's flags to the VR4300's rules; the comparisons,
  conversions to integers and the flush of subnormal results are computed.

## 2026-12-22 · P1: the approach

- Read N64Recomp's documentation and the n64-systemtest and dillonb
  n64-tests sources: how the recompiler takes symbols, translates
  instructions, handles delay slots, jump tables, indirect calls and
  relocatable overlays; how each test ROM reports its result (`r30`; text
  through the ISViewer port at `0x13FF0020`).
- No code yet: the decisions are in [approach](approach.md).
