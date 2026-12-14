/* A HuCard image, from the file's bytes (core/detect.h). It has no header of
 * its own: whole 8 KB banks (or a copier's 512 bytes before them) whose reset
 * vector, in bank 0, points into $E000-$FFFF, as stored or with the bits of
 * each byte reversed. Too weak alone; the .pce extension confirms it. */
#include "detect.h"

static int score(const uint8_t *d, size_t n) {
    if (n % 0x2000 == 512) d += 512, n -= 512;
    if (!n || n % 0x2000 || n > 0x400000) return 0;
    return d[0x1FFF] >= 0xE0 || (d[0x1FFF] & 7) == 7 ? 20 : 0;
}

const SystemDetector pce_detector = {"pce", "PC Engine / TurboGrafx-16", ".pce .sgx", score};
