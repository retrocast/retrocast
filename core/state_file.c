#include "state_file.h"

#include "file.h"  /* file_read, file_size */
#include "zip.h"   /* zip_crc32: PNG's CRC is the same */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

/* stb_image_write (public domain, vendored): the picture only, into memory */
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "stb_image_write.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* The chunk's data: system[8], then little-endian format, layout, version,
 * game and size, then the parts. system and format stay where they are in
 * every format: FORMAT is raised when anything after them changes. */
#define FORMAT 1
#define HEAD 28

/* How this build lays out a struct beyond the C standard: the states are raw
 * structs, so one loads only where they match. Not the CPU: x64 and arm64 lay
 * them out alike. Windows (long is 4 bytes, MS bit-fields), the pointer size
 * and the byte order differ. */
static uint32_t layout(void) {
    const uint16_t one = 1;
#ifdef _WIN32
    const uint32_t windows = 1;
#else
    const uint32_t windows = 0;
#endif
    return windows | (uint32_t)sizeof(void *) << 8 | (uint32_t)sizeof(long) << 16 | (uint32_t)(*(const uint8_t *)&one == 0) << 24;
}
#define LARGEST (1u << 30)      /* no state is near this: a bigger file is not one */

static const uint32_t *pic;
static int pic_w, pic_h, pic_cols, pic_lines, pic_dot;

void state_file_picture(const uint32_t *rgb, int width, int height, int cols, int lines, int dot) {
    pic = rgb, pic_w = width, pic_h = height, pic_cols = cols, pic_lines = lines, pic_dot = dot > 0 ? dot : 1;
}

static void put32be(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static uint32_t get32be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put32le(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static uint32_t get32le(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* The picture as a PNG (malloc'd), its visible part, a pixel per dot. */
static uint8_t *picture_png(int *len) {
    static const uint32_t black = 0;
    const uint32_t *rgb = &black;
    int w = 1, h = 1, stride = 1, dot = 1;
    if (pic && pic_cols / pic_dot >= 1 && pic_lines >= 1 && pic_cols <= pic_w && pic_lines <= pic_h) {
        w = pic_cols / pic_dot, h = pic_lines, stride = pic_w, dot = pic_dot;
        rgb = pic + (size_t)(pic_h - h) / 2 * (size_t)pic_w + (size_t)(pic_w - pic_cols) / 2;
    }
    uint8_t *bytes = malloc((size_t)w * (size_t)h * 3);
    if (!bytes) return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t c = rgb[(size_t)y * (size_t)stride + (size_t)x * (size_t)dot];
            uint8_t *o = bytes + ((size_t)y * (size_t)w + (size_t)x) * 3;
            o[0] = (uint8_t)(c >> 16), o[1] = (uint8_t)(c >> 8), o[2] = (uint8_t)c;
        }
    uint8_t *png = stbi_write_png_to_mem(bytes, w * 3, w, h, 3, len);
    free(bytes);
    return png;
}

static int save_file(const char *path, const uint8_t *a, size_t an, const uint8_t *b, size_t bn,
                     const uint8_t *c, size_t cn) {
    size_t length = strlen(path) + 32;
    char *temp = malloc(length);
    if (!temp) return -1;
#ifdef _WIN32
    unsigned long pid = GetCurrentProcessId();
#else
    unsigned long pid = (unsigned long)getpid();
#endif
    snprintf(temp, length, "%s.%lu.tmp", path, pid);
    FILE *f = fopen(temp, "wb");
    int bad = !f;
    if (f) {
        bad = fwrite(a, 1, an, f) != an || fwrite(b, 1, bn, f) != bn || fwrite(c, 1, cn, f) != cn;
        bad |= fclose(f) != 0;
#ifdef _WIN32
        if (!bad) bad = !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING);
#else
        if (!bad) bad = rename(temp, path) != 0;
#endif
        if (bad) remove(temp);
    }
    free(temp);
    return bad ? -1 : 0;
}

int state_file_save(const char *path, const char *system, uint32_t version, uint32_t game,
                    const StatePart *parts, int n) {
    size_t size = 0;
    for (int i = 0; i < n; i++) size += parts[i].size;
    if (size > LARGEST) return -1;
    int png_len;
    uint8_t *png = picture_png(&png_len);
    uint8_t *chunk = malloc(8 + HEAD + size + 4);  /* length, type, data, CRC */
    int bad = !png || !chunk || png_len < 12;
    if (!bad) {
        put32be(chunk, (uint32_t)(HEAD + size));
        memcpy(chunk + 4, "rcSt", 4);
        memset(chunk + 8, 0, 8);
        memcpy(chunk + 8, system, strnlen(system, 8));
        put32le(chunk + 16, FORMAT), put32le(chunk + 20, layout()), put32le(chunk + 24, version), put32le(chunk + 28, game),
            put32le(chunk + 32, (uint32_t)size);
        uint8_t *p = chunk + 8 + HEAD;
        for (int i = 0; i < n; i++) memcpy(p, parts[i].data, parts[i].size), p += parts[i].size;
        put32be(p, zip_crc32(chunk + 4, 4 + HEAD + size));
        /* before IEND, the PNG's last 12 bytes */
        bad = save_file(path, png, (size_t)png_len - 12, chunk, 8 + HEAD + size + 4, png + png_len - 12, 12);
    }
    STBIW_FREE(png);
    free(chunk);
    return bad ? -1 : 0;
}

/* The rcSt chunk's data in a PNG, its length in *len, or NULL. */
static const uint8_t *find_chunk(const uint8_t *f, size_t n, size_t *len) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    if (n < 8 || memcmp(f, sig, 8)) return NULL;
    for (size_t at = 8; n - at >= 12;) {
        size_t length = get32be(f + at);
        if (length > n - at - 12) return NULL;
        if (!memcmp(f + at + 4, "rcSt", 4)) {
            if (zip_crc32(f + at + 4, 4 + length) != get32be(f + at + 8 + length)) return NULL;
            *len = length;
            return f + at + 8;
        }
        at += 12 + length;
    }
    return NULL;
}

int state_file_load(const char *path, const char *system, uint32_t version, uint32_t game,
                    const StatePart *parts, int n, char *err, size_t errlen) {
    size_t size = 0, got = 0, len = 0;
    for (int i = 0; i < n; i++) size += parts[i].size;
    char name[8] = {0};
    memcpy(name, system, strnlen(system, 8));
    long long bytes = file_size(path);
    uint8_t *f = bytes >= 0 && bytes <= LARGEST ? file_read(path, &got) : NULL;
    const uint8_t *d = f ? find_chunk(f, got, &len) : NULL;
    const char *why = NULL;
    if (bytes < 0) why = "no state file";
    else if (!f) why = "cannot be read";
    else if (!d) why = "not a save state, or damaged";
    else if (len < 12 || memcmp(d, name, 8)) why = "a state of another system";
    else if (get32le(d + 8) != FORMAT || len < HEAD) why = "saved by another version of the program";
    else if (get32le(d + 12) != layout())
        why = "saved on another kind of computer (Windows and the others, 32 and 64 bits, lay a state out differently)";
    else if (get32le(d + 16) != version || get32le(d + 24) != size || len != HEAD + size)
        why = "saved by another version of the program";
    else if (get32le(d + 20) != game) why = "a state of another game";
    else
        for (size_t i = 0, at = HEAD; i < (size_t)n; at += parts[i].size, i++) memcpy(parts[i].data, d + at, parts[i].size);
    free(f);
    if (why) snprintf(err, errlen, "%s", why);
    return why ? -1 : 0;
}
