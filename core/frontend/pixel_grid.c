#include "pixel_grid.h"

/* gx x gy texels at a time, starting at ox, oy in the picture, all alike? */
static int blocks(const uint32_t *px, int stride, int x0, int y0, int w, int h, int gx, int gy, int ox, int oy) {
    for (int y = y0 + oy; y + gy <= y0 + h; y += gy)
        for (int x = x0 + ox; x + gx <= x0 + w; x += gx)
            for (int dy = 0; dy < gy; dy++)
                for (int dx = 0; dx < gx; dx++)
                    if (px[(y + dy) * stride + x + dx] != px[y * stride + x]) return 0;
    return 1;
}

void shaders_grid(const uint32_t *px, int stride, int x0, int y0, int w, int h, const int most[2], int grid[4]) {
    static const int ACROSS[] = {4, 3, 2, 1};  /* the PC Engine's dot clocks; 2 the SNES's and 7800's */
    grid[0] = grid[1] = 1, grid[2] = grid[3] = 0;
    for (int i = 0; i < 4 && grid[0] == 1; i++)
        for (int ox = 0; ox < ACROSS[i] && grid[0] == 1; ox++)
            if (ACROSS[i] > 1 && ACROSS[i] <= most[0] && blocks(px, stride, x0, y0, w, h, ACROSS[i], 1, ox, 0)) grid[0] = ACROSS[i], grid[2] = ox;
    for (int oy = 0; oy < 2 && most[1] >= 2 && grid[1] == 1; oy++)
        if (blocks(px, stride, x0 + grid[2], y0, w - grid[2], h, grid[0], 2, 0, oy)) grid[1] = 2, grid[3] = oy;
}

void pixel_grid_follow(PixelGrid *p, const uint32_t *px, int stride, int x0, int y0, int w, int h, const int most[2]) {
    int g[4];
    shaders_grid(px, stride, x0, y0, w, h, most, g);
    for (int a = 0; a < 2; a++) {
        if (g[a] < p->grid[a] || g[a] != p->coarser[a]) p->coarser[a] = g[a], p->coarser_frames[a] = 0;
        if (g[a] < p->grid[a] || (g[a] > p->grid[a] && ++p->coarser_frames[a] >= 60)) p->grid[a] = g[a];
        if (g[a] == p->grid[a]) p->grid[a + 2] = g[a + 2];  /* where the blocks start may move (a game's scroll) */
    }
}
