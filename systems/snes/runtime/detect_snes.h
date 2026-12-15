#ifndef DETECT_SNES_H
#define DETECT_SNES_H

#include "detect.h"
#include <stdbool.h>

extern const SystemDetector snes_detector;

/* Return the single identifiable SNES image in a ZIP. When explicitly opening
 * SNES, also accept a unique image with a usable but inconclusive header.
 * The caller frees the result. */
uint8_t *snes_zip_cartridge(const uint8_t *data, size_t size, size_t *rom_size,
                            int *score, bool explicitly_selected);

#endif
