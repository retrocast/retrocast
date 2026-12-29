/* Which system a file is for, from its bytes. Each system has a detector
 * (systems/<id>/runtime/detect.c) scoring the file's bytes 0-100:
 *   100  a header the console itself checks (NES "NES\x1A", the Game Boy's
 *        logo and header checksum, the Genesis "SEGA" at $100)
 *   1-50 a guess from the size and contents (the Atari 2600 has no header)
 * detect_system picks the best. The extension only breaks ties: a system
 * listing it scores +20. CMake's ROMS list uses the same rules
 * (cmake/detect_system.cmake; tests/test_detect.py checks they agree). */
#ifndef CORE_DETECT_H
#define CORE_DETECT_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *id;     /* as recordings name the system: "nes", "gb", "md", "a26" */
    const char *name;   /* for messages: "NES / Famicom Disk System" */
    const char *exts;   /* the file extensions, space separated: ".nes .fds" */
    int (*score)(const uint8_t *data, size_t size);
    /* Optional (NULL: the system has no discs): the same for a CD's first DETECT_SECTORS data sectors. */
    int (*disc)(const uint8_t *data, size_t size);
} SystemDetector;

enum { DETECT_SURE = 90, DETECT_MIN = 30, DETECT_EXT_BONUS = 20, DETECT_SECTORS = 16 };

/* The index of the system `data` (from `path`, for its extension) is for,
 * among n detectors; -1 with a message in err when none fits or two fit
 * equally well (then: --system). */
int detect_system(const SystemDetector *const *dets, int n, const uint8_t *data, size_t size,
                  const char *path, char *err, size_t errlen);
/* Each detector's score for data, the extension's bonus included (what detect_system weighs), into scores[n]:
 * for a frontend that asks which system when detect_system cannot tell. */
void detect_scores(const SystemDetector *const *dets, int n, const uint8_t *data, size_t size, const char *path,
                   int *scores);

/* The same for the game at path, a file or a CD image (core/disc.h); -1 also when it cannot be read. Each score
 * into scores[n] when that is not NULL (all 0 for what cannot be read). */
int detect_file(const SystemDetector *const *dets, int n, const char *path, int *scores, char *err, size_t errlen);

#endif
