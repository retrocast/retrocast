/* The same inputs for headless runs and fast graphics comparisons. */
#ifndef N64_PLAY_H
#define N64_PLAY_H

#include "n64.h"

static void play(N64 *n, long f)
{
    bool on = f % 60 < 6;
    n->pad[0] = f < 200 || !on ? 0 : f / 60 % 2 ? 0x1000 : 0x8000;  /* Start, A */
    n->stick[0][1] = f % 400 > 250 ? 70 : 0;
}

#endif
