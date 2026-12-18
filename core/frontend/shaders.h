/* The window's display shaders (shaders/*.frag.hlsl, compiled by
 * tools/gen/shaders.py) on SDL's GPU renderer. Only the picture on screen
 * goes through them: states, recordings, headless runs and reference
 * checks never do. Without a GPU renderer every shader draws as none. */
#ifndef CORE_SHADERS_H
#define CORE_SHADERS_H

#include <SDL3/SDL.h>

enum { SHADER_NONE, SHADER_SHARP, SHADER_CRT, SHADER_LCD, SHADER_COUNT };

/* The window's renderer: SDL's GPU renderer, able to take our shaders,
 * or SDL's default when that can't start (or SDL_RENDER_DRIVER names one). */
SDL_Renderer *shaders_renderer(SDL_Window *win);

/* Before drawing the picture texture `tex` at `sx` x `sy` output pixels per
 * texel: puts shader `which` on the renderer and sets the texture's sampling
 * for it. shaders_end after the draw. */
void shaders_begin(SDL_Renderer *ren, int which, SDL_Texture *tex, float sx, float sy);
void shaders_end(SDL_Renderer *ren);

#endif
