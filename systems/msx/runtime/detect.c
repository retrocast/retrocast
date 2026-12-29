/* The MSX, from the file's bytes (core/detect.h): a cartridge has "AB" at
 * its start, or at 16 KB for a 48 KB plain ROM whose first page is empty
 * (the BIOS looks for it in each page). */
#include "detect.h"
#include "mapper.h"
#include "zip.h"

unsigned msx_special_mapper(const uint8_t *rom, size_t size) {
    if (size == 0x20000) {
        uint32_t crc = zip_crc32(rom, size);
        if (crc == 0x084C5803 || crc == 0x2D93F9CC) return MSX_GAMEMASTER2;
    }
    if (size == 0x60000 && zip_crc32(rom, size) == 0xA884911C)
        return MSX_RTYPE;
    if (size == 0x80000) {
        uint32_t crc = zip_crc32(rom, size);
        if (crc == 0x71E94FCE || crc == 0x827919E4) return MSX_RTYPE;
    }
    if (size == 0x10000 && zip_crc32(rom, size) == 0x47273220)
        return MSX_CROSSBLAIM;
    return MSX_PLAIN;
}

static int score(const uint8_t *d, size_t n) {
    if (n > 0x400000) return 0;
    if (n >= 2 && d[0] == 'A' && d[1] == 'B') return 60;
    if (n > 0x4001 && d[0x4000] == 'A' && d[0x4001] == 'B') return 50;
    /* R-Type's header is in the bank wired into page 1 at reset. */
    return msx_special_mapper(d, n) == MSX_RTYPE ? 60 : 0;
}

const SystemDetector msx_detector = {"msx", "MSX", ".rom .mx1 .mx2", score, NULL};
