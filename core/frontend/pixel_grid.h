/* How many texels one pixel of the game is, for the display shaders: the window's (shaders.h) and the browser
 * page's (web/). No SDL. */
#ifndef CORE_PIXEL_GRID_H
#define CORE_PIXEL_GRID_H

#include <stdint.h>

/* The block each game pixel is drawn as in this frame (px: XRGB, `stride`
 * texels a row; the picture w x h at x0, y0): grid[0] 4, 3, 2 or 1 texels
 * across, grid[1] 2 or 1 down (at most `most`), the largest every whole block fits, and
 * grid[2], grid[3] the first block's offset in the picture. A SNES at 256
 * wide gives 2 x 2, at 512 (hi-res) 1 across. */
void shaders_grid(const uint32_t *px, int stride, int x0, int y0, int w, int h, const int most[2], int grid[4]);

/* The grid over a game's frames: a finer one is taken at once, a coarser one after a second of it. Starts as
 * {{1, 1, 0, 0}, {1, 1}}. */
typedef struct {
    int grid[4], coarser[2], coarser_frames[2];
} PixelGrid;
void pixel_grid_follow(PixelGrid *p, const uint32_t *px, int stride, int x0, int y0, int w, int h, const int most[2]);

#endif
