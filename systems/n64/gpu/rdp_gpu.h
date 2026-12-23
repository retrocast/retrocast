/* The scaled pass on a graphics card, with SDL's GPU API: rdp.hlsl's compute
 * shaders give the bytes the processor's functions do (docs/renderer.md). */
#ifndef N64_RDP_GPU_H
#define N64_RDP_GPU_H

#include <SDL3/SDL.h>

#include "scaled.h"

/* A scaled copy 2^log2 times the console's, on this device; owned: closing
 * destroys the device too. NULL: SDL_GetError. */
scaled_gpu *rdp_gpu_open(SDL_GPUDevice *device, unsigned log2, bool owned);

/* For the tests: between the processor's plane and the card's, bytes from..to of the plane; waits. */
bool rdp_gpu_put(scaled_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to);
bool rdp_gpu_get(scaled_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to);

#endif
