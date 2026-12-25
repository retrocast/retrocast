#ifndef N64_HLE_WEB_H
#define N64_HLE_WEB_H

#include "hle.h"

/* The page's card for fast graphics: a picture of so many lines (240, PAL 288), at so many times the console's resolution;
 * NULL: it has no WebGL 2. */
hle_card *hle_web(unsigned times, unsigned lines);

#endif
