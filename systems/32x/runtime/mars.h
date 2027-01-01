#ifndef RETROCAST_MARS_H
#define RETROCAST_MARS_H

#include "md.h"

typedef struct Mars Mars;

typedef struct {
    const uint8_t *data;
    size_t size;
} MarsImage;

/* Firmware order is the 68000 vector ROM, master SH-2 ROM, slave SH-2 ROM. */
Mars *mars_open(MarsImage cart, const MarsImage firmware[3], char *err, size_t errlen);
void mars_close(Mars *mars);
Md *mars_genesis(Mars *mars);

#endif
