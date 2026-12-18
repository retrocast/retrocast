/* The window's display shaders (shaders/<name>/shader.hlsl, compiled by
 * tools/gen/shaders.py) on SDL's GPU renderer. Only the picture on screen
 * goes through them: states, recordings, headless runs and reference
 * checks never do. Without a GPU renderer every shader draws as none. */
#ifndef CORE_SHADERS_H
#define CORE_SHADERS_H

#include <SDL3/SDL.h>

/* Each shader's folder, in the menu's order (settings.c's names follow it). */
#define SHADER_LIST(X) X(sharp) X(crt) X(lcd) X(crt_lottes) X(crt_geom) X(zfast_crt) X(omniscale)
#define SHADER_ENUM(name) SHADER_##name,
enum { SHADER_NONE, SHADER_LIST(SHADER_ENUM) SHADER_COUNT };
#undef SHADER_ENUM

/* The window's renderer: SDL's GPU renderer on gpu_driver ("vulkan",
 * "direct3d12", "metal"; NULL or "auto": SDL's choice), able to take our
 * shaders, or SDL's default when that can't start (or SDL_RENDER_DRIVER
 * names one). */
SDL_Renderer *shaders_renderer(SDL_Window *win, const char *gpu_driver);

/* Draws the picture `src` of texture `tex` into `dst` through shader
 * `which` (none: SDL's pixel-art scaling). grid (shaders_grid): the texels
 * one game pixel is, across and down, and where the blocks start; the
 * picture is shrunk to the game's pixels first, so a shader sees them as
 * they are. */
void shaders_draw(SDL_Renderer *ren, int which, SDL_Texture *tex, const SDL_FRect *src, const SDL_FRect *dst, const int grid[4]);

/* The block each game pixel is drawn as in this frame (px: XRGB, `stride`
 * texels a row; the picture w x h at x0, y0): grid[0] 4, 3, 2 or 1 texels
 * across, grid[1] 2 or 1 down (at most `most`), the largest every whole block fits, and
 * grid[2], grid[3] the first block's offset in the picture. A SNES at 256
 * wide gives 2 x 2, at 512 (hi-res) 1 across. */
void shaders_grid(const uint32_t *px, int stride, int x0, int y0, int w, int h, const int most[2], int grid[4]);

/* Frees what the shaders made for ren (their states, shaders and texture):
 * before SDL_DestroyRenderer, while its GPU device is there. */
void shaders_quit(SDL_Renderer *ren);

#endif
