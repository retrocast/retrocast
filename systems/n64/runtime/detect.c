/* The Nintendo 64, from the file's bytes (core/detect.h): the first word,
 * which the console's boot reads as the cartridge bus's timing, in any of
 * the three byte orders dumps come in. */
#include <string.h>

#include "detect.h"

static int score(const uint8_t *d, size_t n) {
    if (n < 0x1000) return 0;
    return !memcmp(d, "\x80\x37\x12\x40", 4) || !memcmp(d, "\x37\x80\x40\x12", 4) || !memcmp(d, "\x40\x12\x37\x80", 4) ? 100 : 0;
}

const SystemDetector n64_detector = {"n64", "Nintendo 64", ".z64 .n64 .v64", score, NULL};
