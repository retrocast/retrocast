#!/bin/bash
# Runs each fuzz target in BUILD (a -DTESTS=ON -DSANITIZE=ON -DFUZZ=ON build) for
# SECONDS, seeded with tests/roms and the arcade sets of tests/fuzz/seeds.py:
# tests/fuzz/run.sh BUILD [SECONDS]. Under Clang that is libFuzzer, which
# mutates the seeds and writes any input that crashes to crash-* here; under
# GCC each target replays the seeds once. Exit 1 if any target crashed.
# fuzz_state_<sys> needs a game of the system: the one named in game_for
# below, or it is skipped. FUZZ_CORPUS=DIR keeps what libFuzzer finds in DIR/<target> for the next run.
# FUZZ_SHARD=I/N runs only the targets whose name hashes (cksum) to I mod N, for parallel jobs.
build=$1 seconds=${2:-60} failed=0
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
root=$(cd "$(dirname "$0")/../.." && pwd)
# a game for each state target: a test ROM, a seed set, or a made-up game of seeds.py
game_for() {
    case $1 in
        nes) echo "$root/tests/roms/nestest.nes" ;;
        gb) find "$root/tests/roms/gb" -name '*.gb' 2>/dev/null | sort | sed -n 1p ;;  # reads it all: head would close the pipe on sort
        genesis) echo "$root/tests/roms/genesis/VDPFIFOTesting.bin" ;;
        atari5200) echo "$root/tests/roms/atari5200/acid5200/acid5200.rom" ;;
        cps1) echo "$seeds/fuzz_cps1/ffight.zip" ;;
        cps2) echo "$seeds/fuzz_cps2/ssf2t.zip" ;;
        neogeo) echo "$seeds/fuzz_neogeo/mslug.zip" ;;
        atari2600) echo "$seeds/games/game.a26" ;;
        atari7800) echo "$seeds/games/game.a78" ;;
        mastersystem) echo "$seeds/games/game.sms" ;;
        gamegear) echo "$seeds/games/game.gg" ;;
        pce) echo "$seeds/games/game.pce" ;;
        sg1000) echo "$seeds/games/game.sg" ;;
        colecovision) echo "$seeds/games/game.col" ;;
        msx) echo "$seeds/games/game.rom" ;;
        n64) echo "$root/tests/roms/n64/dillon/basic.z64" ;;
        snes) echo "$seeds/games/game.sfc" ;;
    esac
}
seeds=$(mktemp -d)
roms=$(find "$root/tests/roms" -type f | wc -l)  # the seed set: merged again when it changes
python3 "$root/tests/fuzz/seeds.py" "$seeds" || exit 1
for t in "$build"/fuzz_*; do
    name=$(basename "$t")
    # by a hash of the name, not its place: adding a target moves no other between shards (and their corpora)
    if [ -n "$FUZZ_SHARD" ] && (( $(printf %s "$name" | cksum | cut -d' ' -f1) % ${FUZZ_SHARD#*/} != ${FUZZ_SHARD%/*} )); then
        [ -z "$FUZZ_CORPUS" ] || rm -rf "${FUZZ_CORPUS:?}/$name" "$FUZZ_CORPUS/$name.seeded"  # another shard's: not saved twice
        continue
    fi
    corpus=${FUZZ_CORPUS:+$FUZZ_CORPUS/$name} folder=$(mktemp -d)
    corpus=${corpus:-$(mktemp -d)}
    mkdir -p "$corpus"
    cp "$seeds/qsound.zip" "$seeds/5200.rom" "$seeds/games/msx.rom" "$seeds/games/coleco.rom" "$folder/"  # the BIOSes, found beside the game
    dirs=("$root/tests/roms")
    [ -d "$seeds/$name" ] && dirs+=("$seeds/$name")
    unset FUZZ_GAME FUZZ_SEEDS
    if [[ $name == fuzz_state_* ]]; then
        game=$(game_for "${name#fuzz_state_}")
        if [ ! -f "$game" ]; then echo "$name: skipped (no game)"; rm -rf "$folder"; continue; fi
        cp "$game" "$folder/"
        export FUZZ_GAME="$folder/$(basename "$game")" FUZZ_SEEDS="$folder/seeds"
        mkdir "$FUZZ_SEEDS"
        dirs=("$FUZZ_SEEDS")  # a state, not games
    fi
    if "$t" -help=1 2>&1 | grep -q libFuzzer; then
        opts=(-timeout=10 -rss_limit_mb=4096 -max_len=1048576)
        # libFuzzer runs every seed before its time limit counts: tests/roms' 5,000 files took 12
        # minutes for some loaders. They are merged into the corpus (the ones that add coverage)
        # when tests/roms changes, marked beside it, and later runs start from the corpus.
        if [[ $name != fuzz_state_* ]]; then
            if [ "$(cat "$corpus.seeded" 2>/dev/null)" != "$roms" ]; then
                FUZZ_FOLDER=$folder "$t" -merge=1 "${opts[@]}" "$corpus" "${dirs[@]}" > "$name.merge.log" 2>&1
                if grep -q -E "ERROR: (AddressSanitizer|libFuzzer|UndefinedBehaviorSanitizer)|runtime error:" "$name.merge.log"; then
                    echo "$name: a seed crashed"; failed=1; tail -40 "$name.merge.log"
                else
                    echo "$roms" > "$corpus.seeded"
                    echo "$name: seeded, $(find "$corpus" -type f | wc -l) files in its corpus"
                fi
            fi
            dirs=("${dirs[@]:1}")
        fi
        FUZZ_FOLDER=$folder "$t" -max_total_time="$seconds" "${opts[@]}" \
             -print_final_stats=1 "$corpus" "${dirs[@]}" > "$name.log" 2>&1
    else
        find "$corpus" "${dirs[@]}" -type f -size -8M -print0 | FUZZ_FOLDER=$folder xargs -0 "$t" > "$name.log" 2>&1
    fi
    code=$?
    [ -n "$FUZZ_CORPUS" ] || rm -rf "$corpus"
    rm -rf "$folder"
    echo "$name: exit $code"
    [ $code = 0 ] || { failed=1; tail -40 "$name.log"; }
done
rm -rf "$seeds"
exit $failed
