/* The SG-1000 and the ColecoVision, from the file's bytes (core/detect.h).
 * An SG-1000 cartridge has no header: a size up to 48 KB in 8 KB steps is a
 * weak guess, too weak to beat a headerless Master System ROM; the .sg or
 * .sc extension decides. A ColecoVision cartridge starts with $AA55 or
 * $55AA (the BIOS checks it). */
#include "detect.h"

static int sg_score(const uint8_t *d, size_t n) {
    (void)d;
    return n && n % 0x2000 == 0 && n <= 0xC000 ? 15 : 0;
}

const SystemDetector sg_detector = {"sg", "SG-1000 / SC-3000", ".sg .sc", sg_score};

static int coleco_score(const uint8_t *d, size_t n) {
    return n >= 2 && n <= 0x8000 && ((d[0] == 0xAA && d[1] == 0x55) || (d[0] == 0x55 && d[1] == 0xAA)) ? 80 : 0;  /* as sg_is_coleco */
}

const SystemDetector coleco_detector = {"col", "ColecoVision", ".col", coleco_score};
