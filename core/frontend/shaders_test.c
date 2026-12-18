/* shaders_grid: the game pixel's size found from the picture's blocks. */
#include "shaders.h"

#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) printf("FAIL line %d: %s\n", __LINE__, #c), failures++; } while (0)

enum { W = 24, H = 8 };
static uint32_t px[W * H];

/* each game pixel gx x gy texels, its colour from its position (no two neighbours alike) */
static void fill(int gx, int gy) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) px[y * W + x] = (uint32_t)((x / gx) * 7 + (y / gy) * 131);
}

int main(int argc, char **argv) {
    (void)argc, (void)argv;
    int g[4];
    static const int any[2] = {4, 2};
#define GRID(x0, y0, w, h) shaders_grid(px, W, x0, y0, w, h, any, g)
    fill(1, 1), GRID(0, 0, W, H);
    CHECK(g[0] == 1 && g[1] == 1);
    fill(2, 2), GRID(0, 0, W, H);  /* a SNES at 256 */
    CHECK(g[0] == 2 && g[1] == 2 && g[2] == 0 && g[3] == 0);
    fill(4, 1), GRID(0, 0, W, H);  /* a PC Engine at 5.37 MHz */
    CHECK(g[0] == 4 && g[1] == 1);
    fill(3, 1), GRID(0, 0, W, H);
    CHECK(g[0] == 3 && g[1] == 1);
    fill(2, 2), px[5 * W + 9] ^= 1, GRID(0, 0, W, H);  /* one hi-res texel: full detail across */
    CHECK(g[0] == 1);
    fill(2, 1), GRID(2, 1, 20, 6);  /* the picture inside the buffer */
    CHECK(g[0] == 2 && g[1] == 1 && g[2] == 0);
    fill(2, 2), GRID(1, 1, 22, 6);  /* the blocks a texel into the picture (the SNES's 224 lines start at 15) */
    CHECK(g[0] == 2 && g[1] == 2 && g[2] == 1 && g[3] == 1);
    /* a system's most (SysInfo.block): a SNES title drawn in 4-wide blocks is still 2-wide pixels */
    fill(4, 2), shaders_grid(px, W, 0, 0, W, H, (const int[2]){2, 2}, g);
    CHECK(g[0] == 2 && g[1] == 2);
    fill(2, 2), shaders_grid(px, W, 0, 0, W, H, (const int[2]){1, 1}, g);  /* a system that never doubles */
    CHECK(g[0] == 1 && g[1] == 1);
    if (!failures) puts("shaders: all checks passed");
    return failures != 0;
}
