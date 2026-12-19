#include "shaders_gpu_test.h"

/* a gap around each pixel from 3x, none at 2x */
static void run(void) {
    static Uint32 px[8 * 8];
    SDL_memset(px, 0xFF, sizeof px);
    SDL_Surface *s = shader_draw(px, 8, 8, 8);
    const double cell = brightness(s, 4 * 8 + 2, 4 * 8 + 2, 4, 4);
    CHECK(cell > 250);
    CHECK(brightness(s, 4 * 8, 4 * 8, 1, 8) < 0.9 * cell);  /* its left edge */
    CHECK(brightness(s, 4 * 8, 4 * 8, 8, 1) < 0.9 * cell);  /* its top edge */
    SDL_DestroySurface(s);
    s = shader_draw(px, 8, 8, 2);
    CHECK(brightness(s, 0, 0, 16, 16) > 250);
    SDL_DestroySurface(s);
}

const ShaderTest shader_test_lcd = {.run = run};
