/* An Atari 7800 cartridge, from the file's bytes (core/detect.h): the A78
 * header, or a headerless dump (No-Intro's .bin) whose last page has what the
 * BIOS checks before it starts a game in 7800 mode: $FFF8 = $FF and $FFF9 with
 * 7 in its low nibble, its high nibble the signed region's first page ($4000
 * on). 119 of the 123 No-Intro dumps have it and none of 735 2600 dumps of a
 * 4 KB multiple; other whole 4 KB pages stay weak (.a78 decides). */
#include "detect.h"
#include <string.h>

static int score(const uint8_t *d, size_t n) {
    if (n >= 128 && !memcmp(d + 1, "ATARI7800", 9)) return 100;
    if (!n || n % 4096 || n > 4194304) return 0;
    return d[n - 8] == 0xff && (d[n - 7] & 15) == 7 && d[n - 7] >= 0x40 ? 60 : 10;
}

const SystemDetector a78_detector = {"a78", "Atari 7800", ".a78", score, NULL};
