/* A CHD file (MAME's Compressed Hunks of Data, version 5), as chdman makes them from CDs: read a hunk at a time.
 * What the bytes are is the caller's affair (disc.c). */
#ifndef CORE_CHD_H
#define CORE_CHD_H

#include <stddef.h>
#include <stdint.h>

enum { CHD_CD_SECTOR = 2448 };  /* 2,352 bytes and 96 of subcode */

typedef struct Chd Chd;

/* NULL when it cannot be opened or is not a CD's CHD that we read: why in err. */
Chd *chd_open(const char *path, char *err, size_t errlen);
void chd_close(Chd *c);  /* NULL is fine */
/* Its sectors, the padding between tracks included. */
int32_t chd_sectors(const Chd *c);
/* n bytes at `skip` of a sector (within its CHD_CD_SECTOR): 0, or -1 with out untouched. */
int chd_read(Chd *c, int32_t sector, int skip, uint8_t *out, size_t n);
/* The text of the index-th note tagged tag ("CHT2"): 0, or -1 when there is none. */
int chd_note(Chd *c, const char *tag, int index, char *out, size_t outlen);

#endif
