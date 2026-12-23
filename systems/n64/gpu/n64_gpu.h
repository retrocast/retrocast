/* A graphics card for the scaled pass, whatever API reaches it. */
#ifndef N64_GPU_H
#define N64_GPU_H

#include "scaled.h"

/* For n64_scale_gpu, at 2 or 4 times the console's resolution. driver: SDL's name of an API, or NULL. NULL: no card can.
 * rdp_gpu.c with SDL, rdp_web.c in the browser page. */
scaled_gpu *n64_gpu(unsigned times, const char *driver);

#endif
