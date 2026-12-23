/* The scaled pass's drawings as a compute shader (docs/renderer.md): the
 * same bytes as rdp_draw_scaled. Only one mode so far (rdp_gpu_takes). */
#ifndef N64_RDP_GPU_H
#define N64_RDP_GPU_H

#include <SDL3/SDL.h>

#include "rdp_job.h"

typedef struct rdp_gpu rdp_gpu;

/* A scaled copy 2^log2 times the console's, on this device. NULL: SDL_GetError. */
rdp_gpu *rdp_gpu_open(SDL_GPUDevice *device, unsigned log2);
void rdp_gpu_close(rdp_gpu *g);
/* Does the shader have what this primitive needs? */
bool rdp_gpu_takes(const job *j);
/* Draw it all, in order; false: SDL_GetError. The GPU is not waited for. */
bool rdp_gpu_draw(rdp_gpu *g, const drawing *d);
/* Between the processor's plane and the GPU's, bytes from..to of the plane; waits. */
bool rdp_gpu_put(rdp_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to);
bool rdp_gpu_get(rdp_gpu *g, const rdp_plane *p, uint32_t from, uint32_t to);

#endif
