/* input_log_test [DIR]: recordings written and read back (core/input_log.h),
 * versions 2, 3 and 4 (the sticks), in DIR (default: the current one).
 * Exit 1 on a failure. */
#include "input_log.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void round_trip(const char *path, int pads, int analog) {
    const InputFrame frames[2] = {{{PAD_A | PAD_LEFT, 0x0802, 0x0010, 0x0f00}, 0, {{-127, 127}, {5, -1}, {0, 0}, {-60, 99}}},
                                  {{0, PAD_START, 0, 0}, INPUT_RESET, {{0, 0}, {127, -127}, {1, 2}, {3, 4}}}};
    FILE *f = input_log_create(path, "a52", pads, analog);
    CHECK(f != NULL);
    if (!f) return;
    for (int i = 0; i < 2; i++) input_log_write(f, frames[i], pads, analog);
    fclose(f);
    InputLog log;
    CHECK(input_log_load(path, &log) == 0 && log.count == 2 && !strcmp(log.system, "a52"));
    for (int i = 0; i < 2 && log.frames; i++) {
        const int n = analog || pads > 2 ? 4 : 2;
        CHECK(log.frames[i].flags == frames[i].flags);
        for (int p = 0; p < 4; p++) {
            CHECK(log.frames[i].pad[p] == (p < n ? frames[i].pad[p] : 0));
            for (int a = 0; a < 2; a++) CHECK(log.frames[i].stick[p][a] == (analog ? frames[i].stick[p][a] : 0));
        }
    }
    input_log_free(&log);
    remove(path);
}

static int applied;
static char seen[128];
static int note(const char *key, const char *value) {
    applied++;
    strcat(seen, key), strcat(seen, ":"), strcat(seen, value), strcat(seen, ";");
    return 1;
}

/* Live setting changes ride on the frame they come before; broken ones are refused. */
static void settings(const char *path) {
    const char *two[] = {"left_difficulty=a", "tv_type=bw"};
    FILE *f = input_log_create(path, "a26", 2, 0);
    InputFrame fr = {{PAD_A}, 0, {{0}}};
    input_log_write(f, fr, 2, 0);
    input_log_write_settings(f, fr, 2, 0, two, 2);
    input_log_write(f, fr, 2, 0);
    fclose(f);
    InputLog log;
    CHECK(input_log_load(path, &log) == 0 && log.count == 3 && log.n_settings == 2);
    CHECK(log.frames && log.frames[1].pad[0] == PAD_A && (log.frames[1].flags & INPUT_SETTINGS));
    input_log_settings(&log, 0, note);
    CHECK(applied == 0);
    input_log_settings(&log, 1, note);
    CHECK(applied == 2 && !strcmp(seen, "left_difficulty:a;tv_type:bw;"));
    input_log_free(&log);
    static const unsigned char bad[][20] = {
        {'R', 'C', 'I', 'N', 2, 'a', '2', '6', 0, 0, 0, 0, 0, 0x80},                  /* no count */
        {'R', 'C', 'I', 'N', 2, 'a', '2', '6', 0, 0, 0, 0, 0, 0x80, 1, 3, 'a', 'b'},  /* cut short */
        {'R', 'C', 'I', 'N', 2, 'a', '2', '6', 0, 0, 0, 0, 0, 0x80, 1, 2, 'a', 'b'},  /* no '=' */
    };
    static const size_t len[] = {14, 18, 18};
    for (int i = 0; i < 3; i++) {
        f = fopen(path, "wb");
        fwrite(bad[i], 1, len[i], f);
        fclose(f);
        CHECK(input_log_load(path, &log) == -1);
    }
    remove(path);
}

int main(int argc, char **argv) {
    char path[1024];
    snprintf(path, sizeof path, "%s/input_log_test.rcin", argc > 1 ? argv[1] : ".");
    round_trip(path, 2, 0);  /* version 2 */
    round_trip(path, 4, 0);  /* version 3 */
    round_trip(path, 2, 1);  /* version 4: four pads and their sticks */
    settings(path);
    if (failures) return 1;
    puts("input_log: all checks passed");
    return 0;
}
