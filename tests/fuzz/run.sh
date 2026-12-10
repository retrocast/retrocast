#!/bin/bash
# Runs each fuzz target in BUILD (a -DTESTS=ON -DSANITIZE=ON build) for
# SECONDS, seeded with tests/roms: tests/fuzz/run.sh BUILD [SECONDS].
# Under Clang that is libFuzzer, which mutates the seeds and writes any
# input that crashes to crash-* here; under GCC each target replays the
# seeds once. Exit 1 if any target crashed.
build=$1 seconds=${2:-60} failed=0
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
root=$(cd "$(dirname "$0")/../.." && pwd)
for t in "$build"/fuzz_*; do
    name=$(basename "$t")
    corpus=$(mktemp -d)
    if "$t" -help=1 2>&1 | grep -q libFuzzer; then
        "$t" -max_total_time="$seconds" -timeout=10 -rss_limit_mb=4096 -max_len=1048576 \
             -print_final_stats=1 "$corpus" "$root/tests/roms" > "$name.log" 2>&1
    else
        find "$root/tests/roms" -type f -size -8M -print0 | xargs -0 "$t" > "$name.log" 2>&1
    fi
    code=$?
    rm -rf "$corpus"
    echo "$name: exit $code"
    [ $code = 0 ] || { failed=1; tail -40 "$name.log"; }
done
exit $failed
