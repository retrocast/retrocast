#include "disc.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chd.h"
#include "file.h"

enum { CUE_MAX = 1 << 20, STANDARD_GAP = 2 * DISC_RATE, SECTORS_MAX = 100 * 60 * DISC_RATE };

/* Where a track's sectors are: `count` of them from sector `lba` on, at `offset` in `file` (a CHD: its sector). */
typedef struct {
    int file, size, skip;  /* bytes a sector takes in the file, and those before its data */
    int32_t lba, count;
    long offset;
} Source;

struct Disc {
    int tracks, files;
    Chd *chd;  /* or NULL: a sheet and its files */
    int32_t end;
    DiscTrack track[DISC_TRACKS_MAX];
    Source source[DISC_TRACKS_MAX];
    FILE *file[DISC_TRACKS_MAX];
    long bytes[DISC_TRACKS_MAX];
    int swapped[DISC_TRACKS_MAX];  /* MOTOROLA: audio samples with their high byte first */
};

/* A track as the sheet states it; times are sectors into its file, -1 when not given. */
typedef struct {
    int32_t index0, index1, last, pregap, postgap;
} Sheet;

static const struct { const char *name; int data, size, skip; } KINDS[] = {
    {"AUDIO", 0, 2352, 0},       {"MODE1/2048", 1, 2048, 0}, {"MODE1/2352", 1, 2352, 16},
    {"MODE2/2048", 1, 2048, 0},  {"MODE2/2336", 1, 2336, 8}, {"MODE2/2352", 1, 2352, 24},
};

static int32_t time_of(const char *s) {  /* mm:ss:ff, or -1 */
    int m, sec, f, n = 0;
    if (sscanf(s, "%2d:%2d:%2d%n", &m, &sec, &f, &n) != 3 || s[n]) return -1;
    return m < 0 || sec < 0 || sec > 59 || f < 0 || f >= DISC_RATE ? -1 : (m * 60 + sec) * DISC_RATE + f;
}

/* FILE "name" BINARY: opens it. The file is looked for beside the sheet, whatever folder the name has. */
static int open_file(Disc *d, const char *cue, char *args, char *err, size_t errlen) {
    char *type = strrchr(args, ' '), *name = args, *quote = strrchr(args, '"');
    if (!type || type < quote) return snprintf(err, errlen, "FILE without its type"), -1;
    *type++ = 0;
    if (*args == '"' && quote != args) name++, *quote = 0;
    for (char *p = name; *p; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    if (d->files == DISC_TRACKS_MAX) return snprintf(err, errlen, "too many files"), -1;
    d->swapped[d->files] = !text_casecmp(type, "MOTOROLA");
    if (text_casecmp(type, "BINARY") && !d->swapped[d->files])
        return snprintf(err, errlen, "its tracks are %.16s files; only BINARY (.bin) ones are read", type), -1;
    int folder = 0;
    for (int i = 0; cue[i]; i++)
        if (cue[i] == '/' || cue[i] == '\\') folder = i + 1;
    char path[2048];
    if (snprintf(path, sizeof path, "%.*s%s", folder, cue, name) >= (int)sizeof path)
        return snprintf(err, errlen, "the path is too long"), -1;
    const long long size = file_size(path);
    FILE *f = size < 0 ? NULL : fopen(path, "rb");
    if (!f) return snprintf(err, errlen, "%.300s, which it lists, is not beside it", name), -1;
    d->file[d->files] = f;
    if (size > (long long)SECTORS_MAX * DISC_AUDIO_SECTOR) return snprintf(err, errlen, "%.300s is larger than a CD", name), -1;
    d->bytes[d->files++] = (long)size;
    return 0;
}

static int read_sheet(Disc *d, const char *cue, char *text, Sheet *sheet, char *err, size_t errlen) {
    int in_file = 0;  /* tracks of the current file so far */
    if (!strncmp(text, "\xEF\xBB\xBF", 3)) text += 3;
    for (char *line = text, *next; line; line = next) {
        if ((next = strpbrk(line, "\r\n"))) *next++ = 0;
        line += strspn(line, " \t");
        for (size_t n = strlen(line); n && (line[n - 1] == ' ' || line[n - 1] == '\t');) line[--n] = 0;
        char *args = line + strcspn(line, " \t");
        if (*args) *args++ = 0;
        args += strspn(args, " \t");
        Sheet *s = d->tracks ? &sheet[d->tracks - 1] : NULL;
        if (!text_casecmp(line, "FILE")) {
            if (d->files && !in_file) return snprintf(err, errlen, "a FILE without tracks"), -1;
            if (s && s->index1 < 0) return snprintf(err, errlen, "track %d has no INDEX 01", d->track[d->tracks - 1].number), -1;
            if (open_file(d, cue, args, err, errlen)) return -1;
            in_file = 0;
        } else if (!text_casecmp(line, "TRACK")) {
            int number, n = 0, kind = -1;
            if (sscanf(args, "%2d %n", &number, &n) != 1 || !n || number < 1) return snprintf(err, errlen, "a TRACK without its number"), -1;
            for (int i = 0; i < (int)(sizeof KINDS / sizeof *KINDS); i++)
                if (!text_casecmp(args + n, KINDS[i].name)) kind = i;
            if (kind < 0) return snprintf(err, errlen, "track %d is of a kind not read: %.32s", number, args + n), -1;
            if (!d->files) return snprintf(err, errlen, "a TRACK before the first FILE"), -1;
            if (s && s->index1 < 0) return snprintf(err, errlen, "track %d has no INDEX 01", d->track[d->tracks - 1].number), -1;
            if (s ? number != d->track[d->tracks - 1].number + 1 : 0) return snprintf(err, errlen, "track %d is out of order", number), -1;
            const int32_t from = in_file++ ? s->last : 0;
            sheet[d->tracks] = (Sheet){-1, -1, from, 0, 0};
            d->track[d->tracks] = (DiscTrack){.number = number, .data = KINDS[kind].data};
            d->source[d->tracks++] = (Source){.file = d->files - 1, .size = KINDS[kind].size, .skip = KINDS[kind].skip};
        } else if (!text_casecmp(line, "INDEX")) {
            int number, n = 0;
            if (!s || !in_file) return snprintf(err, errlen, "an INDEX before its TRACK"), -1;
            const int32_t at = sscanf(args, "%2d %n", &number, &n) == 1 && n ? time_of(args + n) : -1;
            if (at < s->last || number < 0 || (number == 0 && s->index1 >= 0) || (number == 1 && s->index1 >= 0))
                return snprintf(err, errlen, "track %d has a wrong INDEX", d->track[d->tracks - 1].number), -1;
            if (number == 0) s->index0 = at;
            if (number == 1) s->index1 = at;
            s->last = at;
        } else if (!text_casecmp(line, "PREGAP") || !text_casecmp(line, "POSTGAP")) {
            const int32_t length = time_of(args);
            if (!s || length < 0) return snprintf(err, errlen, "a wrong %s", line), -1;
            if (line[1] == 'R' || line[1] == 'r') s->pregap = length;
            else s->postgap = length;
        }  /* CATALOG, FLAGS, ISRC, REM, TITLE and the like: not needed */
    }
    if (!d->tracks || sheet[d->tracks - 1].index1 < 0) return snprintf(err, errlen, "no tracks"), -1;
    return 0;
}

/* Puts the tracks one after another on the disc. */
static int lay_out(Disc *d, const Sheet *sheet, char *err, size_t errlen) {
    int32_t lba = 0;
    long offset = 0;
    for (int i = 0; i < d->tracks; i++) {
        const Sheet *s = &sheet[i];
        Source *src = &d->source[i];
        DiscTrack *t = &d->track[i];
        const int first_in_file = !i || d->source[i - 1].file != src->file;
        const int last_in_file = i + 1 == d->tracks || d->source[i + 1].file != src->file;
        /* what a file has before its first index belongs to that track's gap */
        const int32_t from = first_in_file ? 0 : s->index0 >= 0 ? s->index0 : s->index1;
        if (first_in_file) offset = 0;
        const long room = (d->bytes[src->file] - offset) / src->size;
        int32_t count = (int32_t)room;
        if (!last_in_file) count = (sheet[i + 1].index0 >= 0 ? sheet[i + 1].index0 : sheet[i + 1].index1) - from;
        if (count > room || count <= s->index1 - from)
            return snprintf(err, errlen, "track %d: its file is shorter than the sheet says", t->number), -1;
        t->pregap = lba;
        /* the first track's standard gap is before sector 0 */
        lba += i ? s->pregap : s->pregap > STANDARD_GAP ? s->pregap - STANDARD_GAP : 0;
        src->lba = lba;
        src->count = count;
        src->offset = offset;
        t->start = lba + s->index1 - from;
        offset += (long)count * src->size;
        lba += count + s->postgap;
        t->end = lba;
        if (lba > SECTORS_MAX) return snprintf(err, errlen, "it is longer than a CD"), -1;
    }
    d->end = lba;
    return 0;
}

/* The tracks of a CHD, as its notes state them. Each starts at a multiple of 4 sectors in the file. */
static int read_chd(Disc *d, char *err, size_t errlen) {
    static const struct { const char *name; int kind; } TYPES[] = {
        {"AUDIO", 0}, {"MODE1", 1}, {"MODE1_RAW", 2}, {"MODE2_FORM1", 3}, {"MODE2", 4}, {"MODE2_FORM_MIX", 4}, {"MODE2_RAW", 5}};
    int32_t lba = 0, offset = 0;
    char note[256];
    for (;; d->tracks++) {
        int number, count, pregap = 0, postgap = 0, kind = -1;
        char type[16], pregap_type[16] = "";
        if (chd_note(d->chd, "CHT2", d->tracks, note, sizeof note) && chd_note(d->chd, "CHTR", d->tracks, note, sizeof note)) break;
        const int got = sscanf(note, "TRACK:%3d TYPE:%15s SUBTYPE:%*s FRAMES:%7d PREGAP:%7d PGTYPE:%15s PGSUB:%*s POSTGAP:%7d", &number, type, &count,
                               &pregap, pregap_type, &postgap);
        if (got < 3 || d->tracks == DISC_TRACKS_MAX || number != (d->tracks ? d->track[d->tracks - 1].number + 1 : number) || number < 1)
            return snprintf(err, errlen, "its list of tracks is damaged"), -1;
        for (int i = 0; i < (int)(sizeof TYPES / sizeof *TYPES); i++)
            if (!strcmp(type, TYPES[i].name)) kind = TYPES[i].kind;
        if (kind < 0) return snprintf(err, errlen, "track %d is of a kind not read: %s", number, type), -1;
        const int held = pregap_type[0] == 'V';  /* the gap is in the file, else only stated */
        if (count < 1 || pregap < 0 || postgap < 0 || count > chd_sectors(d->chd) - offset || (held && pregap >= count) || pregap > SECTORS_MAX || postgap > SECTORS_MAX)
            return snprintf(err, errlen, "track %d is not in the file", number), -1;
        DiscTrack *t = &d->track[d->tracks];
        t->number = number, t->data = KINDS[kind].data, t->pregap = lba;
        /* the first track's standard gap is before sector 0 */
        if (!held) lba += d->tracks ? pregap : pregap > STANDARD_GAP ? pregap - STANDARD_GAP : 0;
        d->source[d->tracks] = (Source){.skip = KINDS[kind].skip, .lba = lba, .count = count, .offset = offset};
        t->start = lba + (held ? pregap : 0);
        t->end = lba += count + postgap;
        offset += (count + 3) / 4 * 4;
        if (lba > SECTORS_MAX) return snprintf(err, errlen, "it is longer than a CD"), -1;
    }
    d->swapped[0] = 1;  /* its audio has the high byte first */
    d->end = lba;
    return d->tracks ? 0 : (snprintf(err, errlen, "no CD tracks in it"), -1);
}

static int is_chd(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot && !text_casecmp(dot, ".chd");
}
int disc_named(const char *path) {
    const char *dot = strrchr(path, '.');
    return is_chd(path) || (dot && !text_casecmp(dot, ".cue"));
}

static Disc *open_chd(const char *path, char *err, size_t errlen) {
    Chd *chd = chd_open(path, err, errlen);
    if (!chd) return NULL;
    Disc *d = calloc(1, sizeof *d);
    char why[128] = "out of memory";
    if (!d) return chd_close(chd), snprintf(err, errlen, "%s", why), NULL;
    d->chd = chd;
    if (!read_chd(d, why, sizeof why)) return d;
    snprintf(err, errlen, "%s: %s", path, why);
    disc_close(d);
    return NULL;
}

Disc *disc_open(const char *path, char *err, size_t errlen) {
    if (is_chd(path)) return open_chd(path, err, errlen);
    const long long size = file_size(path);
    if (size > CUE_MAX) return snprintf(err, errlen, "%s: not a .cue sheet", path), NULL;
    char *text = (char *)file_read(path, NULL);
    if (!text) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), NULL;
    Disc *d = calloc(1, sizeof *d);
    Sheet sheet[DISC_TRACKS_MAX];
    char why[512] = "out of memory";
    if (!d || read_sheet(d, path, text, sheet, why, sizeof why) || lay_out(d, sheet, why, sizeof why)) {
        snprintf(err, errlen, "%s: %s", path, why);
        disc_close(d);
        d = NULL;
    }
    free(text);
    return d;
}

void disc_close(Disc *d) {
    if (!d) return;
    for (int i = 0; i < DISC_TRACKS_MAX; i++)
        if (d->file[i]) fclose(d->file[i]);
    chd_close(d->chd);
    free(d);
}

const DiscTrack *disc_tracks(const Disc *d, int *n) {
    *n = d->tracks;
    return d->track;
}

int32_t disc_end(const Disc *d) { return d->end; }

const DiscTrack *disc_track_at(const Disc *d, int32_t lba) {
    if (lba >= 0)
        for (int i = 0; i < d->tracks; i++)
            if (lba < d->track[i].end) return &d->track[i];
    return NULL;
}

static int read_sector(Disc *d, int32_t lba, int data, uint8_t *out, size_t size) {
    memset(out, 0, size);
    const DiscTrack *t = disc_track_at(d, lba);
    if (!t || t->data != data) return -1;
    const Source *s = &d->source[t - d->track];
    if (lba < s->lba || lba >= s->lba + s->count) return 0;  /* a gap that is not in the file */
    FILE *f = d->file[s->file];
    if (d->chd ? chd_read(d->chd, (int32_t)s->offset + lba - s->lba, s->skip, out, size) != 0 : fseek(f, s->offset + (long)(lba - s->lba) * s->size + s->skip, SEEK_SET) || fread(out, 1, size, f) != size) {
        memset(out, 0, size);
        return -1;
    }
    if (!data && d->swapped[s->file])
        for (size_t i = 0; i < size; i += 2) {
            const uint8_t high = out[i];
            out[i] = out[i + 1], out[i + 1] = high;
        }
    return 0;
}

int disc_read_audio(Disc *d, int32_t lba, uint8_t out[DISC_AUDIO_SECTOR]) { return read_sector(d, lba, 0, out, DISC_AUDIO_SECTOR); }
int disc_read_data(Disc *d, int32_t lba, uint8_t out[DISC_DATA_SECTOR]) { return read_sector(d, lba, 1, out, DISC_DATA_SECTOR); }
