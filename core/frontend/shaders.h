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

/* Before drawing the picture `src` of texture `tex` at `sx` x `sy` output
 * pixels per texel: puts shader `which` on the renderer and sets the
 * texture's sampling for it. shaders_end after the draw. */
void shaders_begin(SDL_Renderer *ren, int which, SDL_Texture *tex, const SDL_FRect *src, float sx, float sy);
void shaders_end(SDL_Renderer *ren);

#endif
