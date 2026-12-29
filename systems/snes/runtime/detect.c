#include "detect_snes.h"
#include "snes.h"
#include "zip.h"

#include <stdlib.h>
#include <string.h>

static int cartridge_score(const uint8_t *data, size_t size)
{
    bool hirom;
    const uint8_t *h = snes_cart_header(&data, &size, &hirom);
    if (!h) return 0;
    bool normal_mode = (snes_cart_map_mode(h) & 0xef) == (hirom ? 0x21 : 0x20) ||
                       (!hirom && (snes_cart_sa1(h) || snes_cart_sdd1(h)));
    unsigned printable = 0, letters = 0;
    for (unsigned i = 0; i < 21; ++i) {
        unsigned c = h[i];
        bool text = (c >= 32 && c <= 126) || (c >= 0xa1 && c <= 0xdf);
        printable += text || c == 0;
        letters += text && c != ' ';
    }
    unsigned inverse = h[28] | (unsigned)h[29] << 8;
    unsigned checksum = h[30] | (unsigned)h[31] << 8;
    if (letters < 3) return 0;
    if (printable >= 15 && checksum && checksum != 65535 && (checksum ^ inverse) == 65535)
        return normal_mode && printable >= 19 ? DETECT_SURE : 70;
    return normal_mode && printable >= 19 && h[23] >= 5 && h[23] <= 13 &&
        h[24] <= 7 && h[25] <= 20 ? 50 : 0;
}

uint8_t *snes_zip_cartridge(const uint8_t *data, size_t size, size_t *rom_size,
                            int *score, bool explicitly_selected)
{
    *score = 0;
    Zip zip;
    if (zip_open(&zip, data, size)) return NULL;
    uint8_t *rom = NULL, *weak_rom = NULL;
    size_t weak_size = 0;
    bool weak_ambiguous = false;
    bool complete = true;
    size_t budget = 32u * 1024u * 1024u;
    for (int i = 0; i < zip.count; ++i) {
        const ZipEntry *entry = &zip.entries[i];
        size_t bytes = entry->size;
        if (bytes < 32768 || bytes > SNES_ROM_LIMIT) continue;
        if (bytes > budget) { complete = false; break; }
        budget -= bytes;
        uint8_t *image = malloc(bytes);
        if (!image) { complete = false; break; }
        if (zip_read(&zip, entry, image)) { free(image); continue; }
        int confidence = cartridge_score(image, bytes);
        if (!confidence) {
            if (explicitly_selected && !rom && !weak_ambiguous) {
                const uint8_t *body = image;
                size_t length = bytes;
                bool hirom;
                if (snes_cart_header(&body, &length, &hirom)) {
                    if (!weak_rom) { weak_rom = image; weak_size = bytes; continue; }
                    weak_ambiguous = true;
                }
            }
            free(image);
            continue;
        }
        if (confidence > *score) *score = confidence;
        if (rom) {
            free(image);
            complete = false;
            break;
        }
        rom = image;
        *rom_size = bytes;
    }
    zip_close(&zip);
    if (complete && !rom && weak_rom && !weak_ambiguous) {
        *rom_size = weak_size;
        return weak_rom;
    }
    free(weak_rom);
    if (!complete) { free(rom); return NULL; }
    return rom;
}

static int score(const uint8_t *data, size_t size)
{
    if (size >= 4 && !memcmp(data, "PK\x03\x04", 4)) {
        size_t length;
        int confidence;
        free(snes_zip_cartridge(data, size, &length, &confidence, false));
        return confidence;
    }
    return cartridge_score(data, size);
}

const SystemDetector snes_detector = {"snes", "SNES / Super Famicom", ".sfc .smc .swc .fig .zip", score, NULL};
