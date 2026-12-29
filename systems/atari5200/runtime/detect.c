/* An Atari 5200 cartridge, from the file's bytes (core/detect.h): a CART
 * header with a 5200 mapper, or a cartridge size (weak: .a52 or .5200 decides). */
#include "detect.h"
#include <string.h>

static int score(const uint8_t *d, size_t n) {
    static const uint8_t types[] = {4, 6, 7, 16, 19, 20, 71, 72, 73, 74, 159};
    if (n >= 4112 && !memcmp(d, "CART\0\0\0", 7))
        return memchr(types, d[7], sizeof types) ? 100 : 0;
    return n == 4096 || n == 8192 || n == 16384 || n == 32768 || n == 40960 ? 10 : 0;
}

const SystemDetector a52_detector = {"a52", "Atari 5200", ".a52 .5200 .car", score, NULL};
