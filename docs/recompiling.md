# Recompiling a game

Recompiling turns a game into a native program. The game's CPU code
becomes C; the hardware around it is the same runtime the interpreter uses.

```
cmake -S . -B build -DROMS="path/to/Game One.nes;path/to/Game Two (E) [!].gb"
cmake --build build --config Release   # makes build/game_one and build/game_two, each with a _headless twin
build/game_one                         # the ROM is built in: no path needed
```

## How it finds the code

1. The system of each file is read from its bytes, as `retrocast` does
   (`cmake/detect_system.cmake`, the same rules).
2. The build plays each game in the interpreter for `AUTO_HINTS_FRAMES`
   (6000) frames of scripted play and recompiles every address it ran.
   `-DAUTO_HINTS=OFF` skips this and starts from the reset entry.
3. Code it still didn't find (jump tables, code in RAM) runs in the
   interpreter. Each system's README lists more ways to reach code.

## Don't share these builds

The whole ROM is built into the program, because graphics and data are read
through pointers no analysis can bound. **The program contains the game.**
With `-DEMBED_ROM=OFF` the program asks for the ROM file instead, but the
generated code still holds the game's code bytes, so those builds aren't
for sharing either.

## Checking a build

| Command | Does |
|---|---|
| `build/game_one_headless --diff` | runs the interpreter in lockstep and reports the first difference |
| `build/game_one_headless --coverage` | the share of CPU cycles spent in recompiled code |

Both use the ROM inside the program. The PC Engine's takes `-` in the ROM's
place, the Atari 5200's and 7800's `--embedded`; the Neo Geo's still reads
the set's folder. Add the scripted play from the system's README to get past
the title screen.

## Paths and names

- Relative `ROMS` paths are relative to the folder `cmake` runs from (else
  the source folder), and are stored as absolute paths.
- On Windows with Git Bash, give Windows paths (`pwd -W`).
- Target names drop the `(...)` and `[...]` tags from the file name:
  `Game Two (E) [!].gb` becomes `game_two`.
