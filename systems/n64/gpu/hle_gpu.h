/* A graphics card for fast graphics (hle.h) in the window, with SDL's GPU API; the browser page's is web/hle_web.h. */
#ifndef N64_HLE_GPU_H
#define N64_HLE_GPU_H

#include "hle.h"

/* At so many times the console's resolution, for a picture of 640 dots and so many lines (240, PAL 288), each that many times.
 * driver: SDL's name of an API, or NULL. NULL: no card can. */
hle_card *hle_gpu(unsigned times, unsigned lines, const char *driver);
/* The picture shown last, 0x00RRGGBB. False: it is the machine's own (n->picture). */
bool hle_gpu_picture(hle_card *c, uint32_t *rgb);
/* It stopped working: what it shows and reads is black from then on */
bool hle_gpu_failed(const hle_card *c);

#endif
