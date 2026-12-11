/* A save state's file: a PNG of the game's picture when it was saved, which
 * any image viewer shows, with the state in a private "rcSt" chunk that
 * viewers skip (docs/architecture.md, "Save states"). The chunk holds the
 * system, its state version, the game's hash, the file format, the build's struct layout
 * and the state's parts, and the PNG's own CRC checks it. The caller clears what a state does not keep
 * (pointers) and checks the values it loads. */
#ifndef CORE_STATE_FILE_H
#define CORE_STATE_FILE_H

#include <stddef.h>
#include <stdint.h>

/* A part of a state: its bytes, saved and loaded in order. A loaded state
 * must have exactly these sizes. */
typedef struct {
    void *data;
    size_t size;
} StatePart;

/* The picture the states saved next show: rgb (XRGB8888, width x height),
 * its visible cols x lines centred in it, dot columns a pixel (0 is taken as
 * 1). The frontend sets it before it saves; it must stay valid until then.
 * None (rgb NULL): a black pixel. */
void state_file_picture(const uint32_t *rgb, int width, int height, int cols, int lines, int dot);

/* system: up to 8 characters ("NES"); version: the system's state version,
 * raised when what it saves changes; game: the game's hash. 0, or -1; a
 * failed save keeps the old file. */
int state_file_save(const char *path, const char *system, uint32_t version, uint32_t game,
                    const StatePart *parts, int n);
/* 0, or -1 with why in err; the parts may then be partly written. */
int state_file_load(const char *path, const char *system, uint32_t version, uint32_t game,
                    const StatePart *parts, int n, char *err, size_t errlen);

#endif
