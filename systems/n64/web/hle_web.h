#ifndef N64_HLE_WEB_H
#define N64_HLE_WEB_H

#include "hle.h"

/* The page's card for fast graphics, one at a time: a picture of so many lines (240, PAL 288), at so many times the console's resolution;
 * NULL: it has no WebGL 2. */
hle_card *hle_web(unsigned times, unsigned lines);

/* The browser took the card away and has given it back empty: close this one, and open another. */
int hle_web_back(void);

#endif
