#!/bin/bash
# Runs each fuzz target in BUILD (a -DTESTS=ON -DSANITIZE=ON -DFUZZ=ON build) for
# SECONDS, seeded with tests/roms and the arcade sets of tests/fuzz/seeds.py:
# tests/fuzz/run.sh BUILD [SECONDS]. Under Clang that is libFuzzer, which
# mutates the seeds and writes any input that crashes to crash-* here; under
# GCC each target replays the seeds once. Exit 1 if any target crashed.
# FUZZ_CORPUS=DIR keeps what libFuzzer finds in DIR/<target> for the next run.
build=$1 seconds=${2:-60} failed=0
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
root=$(cd "$(dirname "$0")/../.." && pwd)
seeds=$(mktemp -d)
python3 "$root/tests/fuzz/seeds.py" "$seeds" || exit 1
for t in "$build"/fuzz_*; do
    name=$(basename "$t")
    corpus=${FUZZ_CORPUS:+$FUZZ_CORPUS/$name} folder=$(mktemp -d)
    corpus=${corpus:-$(mktemp -d)}
    mkdir -p "$corpus"
    cp "$seeds/qsound.zip" "$seeds/5200.rom" "$folder/"
    dirs=("$root/tests/roms")
    [ -d "$seeds/$name" ] && dirs+=("$seeds/$name")
    if "$t" -help=1 2>&1 | grep -q libFuzzer; then
        FUZZ_FOLDER=$folder "$t" -max_total_time="$seconds" -timeout=10 -rss_limit_mb=4096 -max_len=1048576 \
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
