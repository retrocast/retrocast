/* CHD files (chd.h), adapted from MAME 0.289's chd.cpp, chdcodec.cpp, huffman.cpp and cdrom.cpp.
 * license:BSD-3-Clause; copyright-holders: Aaron Giles (MAME). */
#include "chd.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "unpack.h"
#include "zip.h"

enum { HEADER = 124, HUNK_MAX = 512 << 10, SECTORS = 101 * 60 * 75, RAW = 2352, SUBCODE = 96 };
enum { PLAIN = 4, SELF, PARENT, RLE_SMALL, RLE_LARGE, SELF_0, SELF_1, PARENT_SELF, PARENT_0, PARENT_1, ZERO };  /* a hunk's kind; below PLAIN a codec */

typedef struct {
    uint64_t offset;
    uint32_t length;
    uint16_t crc;
    uint8_t kind;
} Hunk;

struct Chd {
    FILE *f;
    uint64_t size, notes;
    uint32_t hunk_bytes, hunks, cached;  /* the hunk in data */
    int32_t sectors;
    char codec[4][5];
    Hunk *map;
    uint8_t *data, *packed, *parts;      /* a hunk each: as read, as stored, and its sectors before their subcode */
};

static uint64_t be(const uint8_t *p, int n) {
    uint64_t v = 0;
    while (n--) v = v << 8 | *p++;
    return v;
}

static uint16_t crc16(const uint8_t *p, size_t n) {
    static uint16_t table[256];
    if (!table[1])
        for (unsigned i = 0; i < 256; i++) {
            unsigned c = i << 8;
            for (int k = 0; k < 8; k++) c = c << 1 ^ (c & 0x8000 ? 0x1021 : 0);
            table[i] = (uint16_t)c;
        }
    uint16_t c = 0xFFFF;
    while (n--) c = (uint16_t)(c << 8 ^ table[c >> 8 ^ *p++]);
    return c;
}

static int read_at(Chd *c, uint64_t at, void *out, size_t n) {
    return at > c->size || n > c->size - at || fseek(c->f, (long)at, SEEK_SET) || fread(out, 1, n, c->f) != n ? -1 : 0;
}

/* ---- the map ---- */

typedef struct {
    const uint8_t *in;
    uint64_t bits, at;
    int bad;
} Stream;

static uint32_t take(Stream *s, int n) {
    uint32_t v = 0;
    if (s->bits - s->at < (uint64_t)n) return s->bad = 1, 0;
    for (; n; n--, s->at++) v = v << 1 | (s->in[s->at >> 3] >> (7 - (s->at & 7)) & 1);
    return v;
}

/* The hunks' kinds are in a Huffman code of 16 symbols, up to 8 bits each. */
static int read_code(Stream *s, uint8_t look[256][2]) {
    uint8_t bits[16];
    for (int i = 0; i < 16;) {
        const uint8_t n = (uint8_t)take(s, 4);
        int repeat = 1;
        uint8_t v = n;
        if (n == 1 && (v = (uint8_t)take(s, 4)) != 1) repeat = (int)take(s, 4) + 3;
        if (v > 8 || repeat > 16 - i) return -1;
        while (repeat--) bits[i++] = v;
    }
    memset(look, 0, 256 * 2);
    unsigned at = 0;
    for (int n = 8; n; n--)  /* the longest codes come first */
        for (int i = 0; i < 16; i++) {
            if (bits[i] != n) continue;
            const unsigned wide = 1u << (8 - n);
            if (at % wide || at + wide > 256) return -1;
            for (unsigned k = 0; k < wide; k++) look[at + k][0] = (uint8_t)i, look[at + k][1] = (uint8_t)n;
            at += wide;
        }
    return s->bad ? -1 : 0;
}
static unsigned next_kind(Stream *s, uint8_t look[256][2]) {
    unsigned v = 0;
    for (int i = 0; i < 8; i++) v = v << 1 | (s->at + (uint64_t)i < s->bits ? s->in[(s->at + (uint64_t)i) >> 3] >> (7 - ((s->at + (uint64_t)i) & 7)) & 1 : 0);
    const int n = look[v][1];
    if (!n || s->bits - s->at < (uint64_t)n) return s->bad = 1, 0;
    s->at += (uint64_t)n;
    return look[v][0];
}

/* 0, 1 when it needs another file, or -1. */
static int read_packed_map(Chd *c, uint64_t where) {
    uint8_t head[16], look[256][2];
    if (read_at(c, where, head, sizeof head)) return -1;
    const uint32_t bytes = (uint32_t)be(head, 4);
    if (bytes > c->size) return -1;
    uint8_t *in = malloc(bytes + 1u), *flat = malloc((size_t)c->hunks * 12);
    int bad = !in || !flat || read_at(c, where + 16, in, bytes);
    Stream s = {in, (uint64_t)bytes * 8, 0, 0};
    if (!bad) bad = read_code(&s, look);
    const int length_bits = head[12], self_bits = head[13], parent_bits = head[14];
    if (length_bits > 32 || self_bits > 32 || parent_bits > 32) bad = 1;
    unsigned kind = 0;
    uint32_t again = 0;
    for (uint32_t i = 0; i < c->hunks && !bad; i++) {
        if (again) {
            again--;
        } else {
            const unsigned k = next_kind(&s, look);
            if (k == RLE_SMALL) again = 2 + next_kind(&s, look);
            else if (k == RLE_LARGE) again = 18 + (next_kind(&s, look) << 4), again += next_kind(&s, look);
            else kind = k;
        }
        c->map[i].kind = (uint8_t)kind;
        bad = s.bad;
    }
    uint64_t at = be(head + 4, 6), self = 0;
    int parent = 0;
    for (uint32_t i = 0; i < c->hunks && !bad; i++) {
        Hunk *h = &c->map[i];
        uint64_t offset = at;
        if (h->kind <= PLAIN) {
            h->length = h->kind == PLAIN ? c->hunk_bytes : take(&s, length_bits);
            h->crc = (uint16_t)take(&s, 16);
            at += h->length;
            /* a packed hunk is never larger than a plain one */
            if (h->length > c->hunk_bytes || at > c->size) bad = 1;
        } else if (h->kind == SELF || h->kind == SELF_0 || h->kind == SELF_1) {
            if (h->kind == SELF) self = take(&s, self_bits);
            if (h->kind == SELF_1) self++;
            h->kind = SELF, offset = self;
            if (self >= i) bad = 1;  /* only an earlier one: no loops */
        } else {
            parent = 1;
            break;
        }
        h->offset = offset;
        uint8_t *f = flat + (size_t)i * 12;
        f[0] = h->kind, f[1] = (uint8_t)(h->length >> 16), f[2] = (uint8_t)(h->length >> 8), f[3] = (uint8_t)h->length;
        for (int k = 0; k < 6; k++) f[4 + k] = (uint8_t)(offset >> (40 - 8 * k));
        f[10] = (uint8_t)(h->crc >> 8), f[11] = (uint8_t)h->crc;
        bad |= s.bad;
    }
#ifndef FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION  /* no fuzzer guesses it */
    if (!bad && !parent) bad = crc16(flat, (size_t)c->hunks * 12) != be(head + 10, 2);
#endif
    for (uint32_t i = 0; i < c->hunks && !bad && !parent; i++)
        if (c->map[i].kind == SELF) c->map[i] = c->map[c->map[i].offset];
    free(in), free(flat);
    return bad ? -1 : parent;
}

static int read_plain_map(Chd *c, uint64_t where) {
    for (uint32_t i = 0; i < c->hunks; i++) {
        uint8_t b[4];
        if (read_at(c, where + (uint64_t)i * 4, b, 4)) return -1;
        c->map[i] = (Hunk){be(b, 4) * c->hunk_bytes, c->hunk_bytes, 0, be(b, 4) ? PLAIN : ZERO};
    }
    return 0;
}

/* ---- a hunk ---- */

/* The error correction bytes of a sector, which are left out where they follow from the rest. */
static void correction(uint8_t *sector, int columns, int rows, int column_step, int row_step, int to) {
    const int size = columns * rows, blank = sector[15] == 2;  /* mode 2: its header counts as zeroes */
    for (int c = 0; c < columns; c++) {
        unsigned a = 0, b = 0;
        for (int r = 0, i = (c >> 1) * column_step + (c & 1); r < rows; r++) {
            const uint8_t v = blank && i < 4 ? 0 : sector[12 + i];
            a ^= v, b ^= v;
            a = a << 1 ^ (a & 0x80 ? 0x11D : 0);
            if ((i += row_step) >= size) i -= size;
        }
        /* the value x with x * 3 = (a * 2) ^ b in the field: the multiply by 1/3, a bit at a time */
        const unsigned want = (a << 1 ^ (a & 0x80 ? 0x11D : 0)) ^ b;
        unsigned x = 0;
        for (int bit = 0, by = 244; bit < 8; bit++) {  /* 244 is 1/3 */
            if (want >> bit & 1) x ^= (unsigned)by;
            by = by << 1 ^ (by & 0x80 ? 0x11D : 0);
        }
        sector[to + c] = (uint8_t)x, sector[to + columns + c] = (uint8_t)(x ^ b);
    }
}

static int inflate_all(const uint8_t *in, size_t n, uint8_t *out, size_t size) { return inflate_raw(in, n, out, size) == (long)size ? 0 : -1; }

/* A CD codec: the sectors and their subcode are packed apart. */
static int unpack(Chd *c, const char *codec, size_t n) {
    static const uint8_t SYNC[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};
    const uint32_t count = c->hunk_bytes / CHD_CD_SECTOR, flags = (count + 7) / 8, size_bytes = c->hunk_bytes < 65536 ? 2 : 3;
    const uint8_t *in = c->packed;
    uint8_t *subcode = c->parts + (size_t)count * RAW;
    if (!strcmp(codec, "cdfl")) {
        size_t used;
        if (flac_unpack(in, n, c->parts, (size_t)count * RAW, &used) || inflate_all(in + used, n - used, subcode, (size_t)count * SUBCODE)) return -1;
    } else {
        int (*const by)(const uint8_t *, size_t, uint8_t *, size_t) = !strcmp(codec, "cdlz") ? lzma_unpack : !strcmp(codec, "cdzs") ? zstd_unpack : inflate_all;
        const size_t head = flags + size_bytes;
        if (n < head) return -1;
        const size_t first = (size_t)be(in + flags, (int)size_bytes);
        if (first > n - head || by(in + head, first, c->parts, (size_t)count * RAW) ||
            (by == zstd_unpack ? zstd_unpack : inflate_all)(in + head + first, n - head - first, subcode, (size_t)count * SUBCODE)) return -1;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *sector = c->data + (size_t)i * CHD_CD_SECTOR;
        memcpy(sector, c->parts + (size_t)i * RAW, RAW);
        memcpy(sector + RAW, subcode + (size_t)i * SUBCODE, SUBCODE);
        if (strcmp(codec, "cdfl") && in[i / 8] >> (i % 8) & 1) {
            memcpy(sector, SYNC, sizeof SYNC);
            correction(sector, 86, 24, 2, 86, 0x81C);
            correction(sector, 52, 43, 86, 88, 0x8C8);
        }
    }
    return 0;
}

static int load(Chd *c, uint32_t hunk) {
    if (c->cached == hunk) return 0;
    const Hunk *h = &c->map[hunk];
    c->cached = UINT32_MAX;
    if (h->kind == ZERO) {
        memset(c->data, 0, c->hunk_bytes);
    } else {
        if (read_at(c, h->offset, h->kind == PLAIN ? c->data : c->packed, h->length)) return -1;
        if (h->kind != PLAIN && unpack(c, c->codec[h->kind], h->length)) return -1;
        if (c->codec[0][0] && crc16(c->data, c->hunk_bytes) != h->crc) return -1;
    }
    return c->cached = hunk, 0;
}

int chd_read(Chd *c, int32_t sector, int skip, uint8_t *out, size_t n) {
    const uint32_t each = c->hunk_bytes / CHD_CD_SECTOR;
    if (sector < 0 || sector >= c->sectors || skip < 0 || (size_t)skip + n > CHD_CD_SECTOR || load(c, (uint32_t)sector / each)) return -1;
    memcpy(out, c->data + (size_t)((uint32_t)sector % each) * CHD_CD_SECTOR + (size_t)skip, n);
    return 0;
}

int32_t chd_sectors(const Chd *c) { return c->sectors; }

int chd_note(Chd *c, const char *tag, int index, char *out, size_t outlen) {
    uint64_t at = c->notes;
    for (int seen = 0; at && seen < 1000; seen++) {  /* a list; a broken one may be a ring */
        uint8_t head[16];
        if (read_at(c, at, head, sizeof head)) return -1;
        if (!memcmp(head, tag, 4) && !index--) {
            size_t n = (size_t)be(head + 5, 3);
            if (n >= outlen) n = outlen - 1;
            if (read_at(c, at + 16, out, n)) return -1;
            return out[n] = 0, 0;
        }
        at = be(head + 8, 8);
    }
    return -1;
}

/* ---- opening ---- */

static const char *read_header(Chd *c) {
    uint8_t h[HEADER];
    if (read_at(c, 0, h, 16) || memcmp(h, "MComprHD", 8)) return "not a CHD file";
    if (be(h + 12, 4) < 5) return "it is of an old CHD version: chdman copy makes a new one of it";
    if (be(h + 12, 4) != 5 || be(h + 8, 4) != HEADER || read_at(c, 0, h, HEADER)) return "of a CHD version not read";
    const uint64_t bytes = be(h + 32, 8);
    c->notes = be(h + 48, 8);
    c->hunk_bytes = (uint32_t)be(h + 56, 4);
    if (be(h + 60, 4) != CHD_CD_SECTOR || !c->hunk_bytes || c->hunk_bytes % CHD_CD_SECTOR || c->hunk_bytes > HUNK_MAX) return "not a CD's image";
    if (!bytes || bytes % CHD_CD_SECTOR || bytes > (uint64_t)SECTORS * CHD_CD_SECTOR) return "not of a CD's size";
    c->sectors = (int32_t)(bytes / CHD_CD_SECTOR);
    c->hunks = (uint32_t)((bytes + c->hunk_bytes - 1) / c->hunk_bytes);
    for (int i = 0; i < 20; i++)
        if (h[104 + i]) return "it needs another CHD, its parent: chdman copy with that one makes a whole one";
    for (int i = 0; i < 4; i++) {
        memcpy(c->codec[i], h + 16 + i * 4, 4);
        if (c->codec[i][0] && strcmp(c->codec[i], "cdlz") && strcmp(c->codec[i], "cdzl") && strcmp(c->codec[i], "cdfl") && strcmp(c->codec[i], "cdzs"))
            return "packed in a way not read";
    }
    c->map = calloc(c->hunks, sizeof *c->map);
    c->data = malloc(c->hunk_bytes), c->packed = malloc(c->hunk_bytes), c->parts = malloc(c->hunk_bytes);
    if (!c->map || !c->data || !c->packed || !c->parts) return "out of memory";
    const int bad = c->codec[0][0] ? read_packed_map(c, be(h + 40, 8)) : read_plain_map(c, be(h + 40, 8));
    if (bad > 0) return "it needs another CHD, its parent: chdman copy with that one makes a whole one";
    for (uint32_t i = 0; i < c->hunks && !bad; i++)
        if (c->map[i].kind < PLAIN && !c->codec[c->map[i].kind][0]) return "its map is damaged";
    return bad ? "its map is damaged" : NULL;
}

Chd *chd_open(const char *path, char *err, size_t errlen) {
    const long long size = file_size(path);
    if (size > INT32_MAX) return snprintf(err, errlen, "%s: larger than a CD", path), NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return snprintf(err, errlen, "%s: %s", path, strerror(errno)), NULL;
    Chd *c = calloc(1, sizeof *c);
    if (!c) return fclose(f), snprintf(err, errlen, "out of memory"), NULL;
    c->f = f, c->size = size < 0 ? 0 : (uint64_t)size, c->cached = UINT32_MAX;
    const char *why = read_header(c);
    if (!why) return c;
    snprintf(err, errlen, "%s: %s", path, why);
    chd_close(c);
    return NULL;
}

void chd_close(Chd *c) {
    if (!c) return;
    fclose(c->f);
    free(c->map), free(c->data), free(c->packed), free(c->parts);
    free(c);
}
