/* The MSX, from the file's bytes (core/detect.h): a cartridge has "AB" at
 * its start, or at 16 KB for a 48 KB plain ROM whose first page is empty
 * (the BIOS looks for it in each page). */
#include "detect.h"
#include "msx.h"

static int score(const uint8_t *d, size_t n) {
    if (n > 0x400000) return 0;
    if (n >= 2 && d[0] == 'A' && d[1] == 'B') return 60;
    return n > 0x4001 && d[0x4000] == 'A' && d[0x4001] == 'B' ? 50 : 0;
}

const SystemDetector msx_detector = {"msx", "MSX", ".rom .mx1 .mx2", score};
