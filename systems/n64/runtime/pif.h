/* The PIF's RAM: what happens when the CPU or the SI writes or reads it. */
#ifndef N64_PIF_H
#define N64_PIF_H

#include "n64.h"

void pif_written(N64 *n);   /* after a write: its command byte (63) */
void pif_read(N64 *n);      /* before a read: the joybus, if one was asked for */

#endif
