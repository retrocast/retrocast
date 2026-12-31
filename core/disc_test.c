/* disc_test DIR DISCS: core/disc.c on small discs written into DIR: a file per track, one file for all, every kind of
 * track, gaps that only the sheet states, and sheets that must be refused; then on the CHD images in DISCS
 * (tests/discs), whole and damaged; exit 1 on any failure. */
#include "disc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "zip.h"

static char dir[512];
static int failures;
#define CHECK(x) do { if (!(x)) printf("FAIL line %d: %s\n", __LINE__, #x), failures++; } while (0)

static const char *in_dir(const char *name) {
    static char path[2][600];
    static int k;
    snprintf(path[k ^= 1], sizeof path[0], "%s/%s", dir, name);
    return path[k];
}

/* `sectors` of `size` bytes; the byte at p of sector i is i * 7 + p + seed */
static void image(const char *name, int seed, int sectors, int size) {
    static uint8_t data[40 * 2352];
    for (int i = 0; i < sectors * size; i++) data[i] = (uint8_t)(i / size * 7 + i % size + seed);
    CHECK(file_save(in_dir(name), data, (size_t)(sectors * size)));
}

static Disc *sheet(const char *text, char *err, size_t errlen) {
    CHECK(file_save(in_dir("disc_test.cue"), text, strlen(text)));
    err[0] = 0;
    return disc_open(in_dir("disc_test.cue"), err, errlen);
}

static void refused(const char *text, const char *why) {
    char err[512];
    Disc *d = sheet(text, err, sizeof err);
    if (d || !strstr(err, why)) printf("FAIL: expected \"%s\", got %s \"%s\"\n", why, d ? "a disc" : "", err), failures++;
    disc_close(d);
}

static void file_limit(void) {
    char text[DISC_TRACKS_MAX * 64 + 64], err[512];
    size_t used = 0;
    for (int track = 1; track <= DISC_TRACKS_MAX; track++) {
        int written = snprintf(text + used, sizeof text - used,
                               "FILE disc_test1.bin BINARY\nTRACK %02d AUDIO\nINDEX 01 00:00:00\n", track);
        if (written < 0 || (size_t)written >= sizeof text - used) {
            CHECK(0 && "file-limit sheet fits in its buffer");
            return;
        }
        used += (size_t)written;
    }

    Disc *d = sheet(text, err, sizeof err);
    CHECK(d);
    if (d) {
        int tracks;
        disc_tracks(d, &tracks);
        CHECK(tracks == DISC_TRACKS_MAX);
        disc_close(d);
    }

    snprintf(text + used, sizeof text - used, "FILE disc_test1.bin MOTOROLA\n");
    refused(text, "too many files");
}

/* The disc of tests/discs/make.py, each time in another codec. */
static void chd(const char *discs, const char *codec) {
    static uint8_t all[190 * DISC_AUDIO_SECTOR];
    char path[600], err[512] = "";
    int n;
    snprintf(path, sizeof path, "%s/%s.chd", discs, codec);
    Disc *d = disc_open(path, err, sizeof err);
    if (!d) { printf("FAIL: %s\n", err), failures++; return; }
    const DiscTrack *t = disc_tracks(d, &n);
    CHECK(n == 3 && !t[0].data && t[1].data && t[2].data && t[0].end == 10 && t[1].pregap == 10 && t[1].start == 13);
    CHECK(t[2].pregap == 31 && t[2].start == 181 && disc_end(d) == 190);
    for (int s = disc_end(d) - 1; s >= 0; s--) {  /* backwards: each hunk is met anew */
        uint8_t *out = all + s * DISC_AUDIO_SECTOR;
        CHECK(!(disc_track_at(d, s)->data ? disc_read_data(d, s, out) : disc_read_audio(d, s, out)));
    }
    if (zip_crc32(all, sizeof all) != 0xFBC2666C) printf("FAIL: %s: other bytes than the disc's\n", codec), failures++;
    disc_close(d);

    /* cut short, and a byte wrong here and there: refused, or a sector that says so */
    size_t size;
    uint8_t *file = file_read(path, &size);
    for (int i = 0; file && i < 60; i++) {
        const size_t at = size / 60 * (size_t)i;
        file[at] ^= 0x55;
        CHECK(file_save(in_dir("disc_test.chd"), file, i & 1 ? size : at));
        file[at] ^= 0x55;
        if (!(d = disc_open(in_dir("disc_test.chd"), err, sizeof err))) continue;
        for (int s = 0; s < disc_end(d); s++) disc_read_data(d, s, all), disc_read_audio(d, s, all);
        disc_close(d);
    }
    free(file);
    remove(in_dir("disc_test.chd"));
}

int main(int argc, char **argv) {
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : ".");
    char err[512];
    uint8_t audio[DISC_AUDIO_SECTOR], data[DISC_DATA_SECTOR];
    int n;
    image("disc_test1.bin", 1, 10, 2352);
    image("disc_test2.bin", 2, 20, 2352);
    image("disc_test3.bin", 3, 5, 2048);

    /* a file per track, as Redump's: audio, data with its gap in the file, data with one the sheet states */
    Disc *d = sheet("\xEF\xBB\xBF" "CATALOG 0000000000000\r\nFILE \"some folder\\disc_test1.bin\" BINARY\r\n  TRACK 01 AUDIO\r\n"
                    "    INDEX 01 00:00:00\r\nFILE \"disc_test2.bin\" BINARY\r\n  TRACK 02 MODE1/2352\r\n    FLAGS DCP\r\n"
                    "    INDEX 00 00:00:00\r\n    INDEX 01 00:00:08\r\nfile disc_test3.bin binary\r\n"
                    "  track 03 mode1/2048\r\n    PREGAP 00:02:00\r\n    INDEX 01 00:00:00\r\n", err, sizeof err);
    if (!d) return printf("FAIL: %s\n", err), 1;
    const DiscTrack *t = disc_tracks(d, &n);
    CHECK(n == 3 && !t[0].data && t[1].data && t[2].data && t[2].number == 3);
    CHECK(t[0].pregap == 0 && t[0].start == 0 && t[0].end == 10);
    CHECK(t[1].pregap == 10 && t[1].start == 18 && t[1].end == 30);
    CHECK(t[2].pregap == 30 && t[2].start == 180 && t[2].end == 185 && disc_end(d) == 185);
    CHECK(disc_track_at(d, 9) == t && disc_track_at(d, 10) == t + 1 && disc_track_at(d, 184) == t + 2);
    CHECK(!disc_track_at(d, 185) && !disc_track_at(d, -1));
    CHECK(!disc_read_audio(d, 9, audio) && audio[0] == 9 * 7 + 1 && audio[2351] == (uint8_t)(9 * 7 + 2351 + 1));
    CHECK(!disc_read_data(d, 18, data) && data[0] == 8 * 7 + 16 + 2 && data[2047] == (uint8_t)(8 * 7 + 16 + 2047 + 2));
    CHECK(!disc_read_data(d, 184, data) && data[0] == 4 * 7 + 3);
    CHECK(!disc_read_data(d, 100, data) && !data[0] && !data[2047]);
    CHECK(disc_read_audio(d, 18, audio) == -1 && !audio[1] && disc_read_data(d, 0, data) == -1 && disc_read_data(d, 185, data) == -1);
    disc_close(d);

    /* one file for all, with sectors of two sizes, and audio with its bytes swapped */
    image("disc_test4.bin", 4, 30, 2352);
    d = sheet("FILE disc_test4.bin MOTOROLA\nTRACK 1 MODE2/2336\nPREGAP 00:02:00\nINDEX 1 00:00:00\nTRACK 2 AUDIO\nINDEX 0 00:00:06\n"
              "INDEX 1 00:00:09\nINDEX 2 00:00:12\nPOSTGAP 00:00:04", err, sizeof err);
    if (!d) return printf("FAIL: %s\n", err), 1;
    t = disc_tracks(d, &n);
    CHECK(n == 2 && t[0].start == 0 && t[0].end == 6 && t[1].pregap == 6 && t[1].start == 9);
    CHECK(t[1].end == 6 + (30 * 2352 - 6 * 2336) / 2352 + 4);
    CHECK(!disc_read_data(d, 1, data) && data[0] == (uint8_t)(2336 + 8 + 4));
    CHECK(!disc_read_audio(d, 6, audio) && audio[1] == (uint8_t)(5 * 7 + (6 * 2336) % 2352 + 4) && audio[0] == (uint8_t)(audio[1] + 1));
    disc_close(d);

    refused("", "no tracks");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\n", "no tracks");
    refused("TRACK 01 AUDIO\nINDEX 01 00:00:00\n", "before the first FILE");
    refused("FILE nothing.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", "not beside it");
    refused("FILE disc_test1.bin\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", "FILE without its type");
    refused("FILE \"disc_test1.bin\" WAVE\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", "only BINARY");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 CDG\nINDEX 01 00:00:00\n", "not read: CDG");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:10\n", "shorter than the sheet");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:60:00\n", "wrong INDEX");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:05\nTRACK 02 AUDIO\nINDEX 01 00:00:04\n", "wrong INDEX");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\nTRACK 03 AUDIO\nINDEX 01 00:00:04\n", "out of order");
    refused("FILE disc_test1.bin BINARY\nTRACK 01 AUDIO\nPREGAP 99:59:74\nINDEX 01 00:00:00\nPOSTGAP 00:10:00\n", "longer than a CD");
    refused("FILE disc_test1.bin BINARY\nFILE disc_test2.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", "without tracks");
    file_limit();
    for (int i = 0; argc > 2 && i < 4; i++) chd(argv[2], (const char *const[]){"cdlz", "cdzl", "cdfl", "cdzs"}[i]);
    CHECK(!disc_open(in_dir("no such file.chd"), err, sizeof err) && strstr(err, "no such file"));
    CHECK(!disc_open(in_dir("no such sheet.cue"), err, sizeof err) && strstr(err, "no such sheet"));

    for (const char *const *p = (const char *const[]){"disc_test.cue", "disc_test1.bin", "disc_test2.bin", "disc_test3.bin", "disc_test4.bin", NULL}; *p; p++)
        remove(in_dir(*p));
    if (!failures) printf("disc: ok\n");
    return failures != 0;
}
