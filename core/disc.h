/* A CD image, read a sector at a time, for every system with a CD drive: a
 * .cue sheet with its .bin files (one per track, or one for all), or a .chd.
 * Nothing is loaded whole. When a sector arrives is the system's affair: its drive
 * keeps the time in the machine's clocks, and a read here takes none.
 *
 * Sectors are counted as the drives do (LBA): 0 is the first one after the
 * two seconds every disc starts with, 75 of them a second. */
#ifndef CORE_DISC_H
#define CORE_DISC_H

#include <stddef.h>
#include <stdint.h>

enum { DISC_AUDIO_SECTOR = 2352, DISC_DATA_SECTOR = 2048, DISC_TRACKS_MAX = 99, DISC_RATE = 75 };

typedef struct {
    int number;       /* 1-99 */
    int data;         /* 1: computer data; 0: audio */
    int32_t pregap;   /* its first sector: index 0, or start when it has no pregap */
    int32_t start;    /* index 1, as the disc's table of contents gives it */
    int32_t end;      /* the sector after its last one */
} DiscTrack;

typedef struct Disc Disc;

/* 1 when path has the extension of an image read here (.cue, .chd). */
int disc_named(const char *path);

/* NULL when it cannot be opened, or is not one we read: why in err. */
Disc *disc_open(const char *path, char *err, size_t errlen);
void disc_close(Disc *d);  /* NULL is fine */

/* The tracks in order, *n of them (at least one). */
const DiscTrack *disc_tracks(const Disc *d, int *n);
/* The track the sector is in, its pregap included; NULL outside the disc. */
const DiscTrack *disc_track_at(const Disc *d, int32_t lba);
/* The sector after the disc's last one (the lead-out). */
int32_t disc_end(const Disc *d);

/* One sector: 588 stereo samples, 16 bits, little-endian, left first; or the
 * 2,048 data bytes. 0, or -1 with out zeroed: outside the disc, a track of
 * the other kind, or the file could not be read. A gap that the sheet only
 * states is read as zeroes. */
int disc_read_audio(Disc *d, int32_t lba, uint8_t out[DISC_AUDIO_SECTOR]);
int disc_read_data(Disc *d, int32_t lba, uint8_t out[DISC_DATA_SECTOR]);

#endif
