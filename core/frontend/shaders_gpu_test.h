/* A shader's own checks: shaders/<name>/test.c (optional; CMake finds it)
 * defines shader_test_<name>, and shaders_gpu_test.c runs it after the
 * checks every shader gets. Check what the shader is for (its scanlines, its
 * curve), not exact pixels: GPUs round differently, and shaders are tuned. */
#ifndef CORE_SHADERS_GPU_TEST_H
#define CORE_SHADERS_GPU_TEST_H

#include <SDL3/SDL.h>

typedef struct {
    void (*run)(void);
    int plain_at_whole_zoom;  /* the shared check at 8x: it must be the same picture as no shader, not a different one */
} ShaderTest;

/* The shader's drawing of px (XRGB, w x h), zoomed, as RGB24; or the one without a shader. The caller destroys
 * it. Never NULL: a failure to draw ends the program. */
SDL_Surface *shader_draw(const Uint32 *px, int w, int h, float zoom);
SDL_Surface *plain_draw(const Uint32 *px, int w, int h, float zoom);

/* The mean of r, g and b over a part of it, 0..255 */
double brightness(const SDL_Surface *s, int x, int y, int w, int h);
/* How many r, g and b values differ by more than 8 */
long differences(const SDL_Surface *a, const SDL_Surface *b);

/* For CRT shaders: on white at 8x, each line is darker between two lines than at its middle. */
void check_scanlines(void);

void shader_check(int ok, const char *what, int line);
#define CHECK(c) shader_check(!!(c), #c, __LINE__)

#endif
