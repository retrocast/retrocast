/* Decoders for the formats a CHD image's parts are packed in (chd.c), beside zip.h's inflate: each takes in[n] and
 * must fill out to exactly size bytes. 0, or -1 when the data is damaged. They read nothing outside in, write
 * nothing outside out, and out is the only history they look back into. */
#ifndef CORE_UNPACK_H
#define CORE_UNPACK_H

#include <stddef.h>
#include <stdint.h>

/* Raw LZMA, without the .lzma header: lc 3, lp 0, pb 2, no end mark. */
int lzma_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size);
/* FLAC frames without the stream's header, 16-bit stereo; out as big-endian samples, left first. *used: the bytes read. */
int flac_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size, size_t *used);
/* One Zstandard frame (RFC 8878), without a dictionary; its checksum is not looked at. */
int zstd_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size);

#endif
