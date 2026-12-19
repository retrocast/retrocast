#include "shaders_gpu_test.h"

/* at 2.5x, black and white columns: each has solid pixels, and as much white as black in all */
static void run(void) {
    static Uint32 px[16 * 16];
    for (int i = 0; i < 16 * 16; i++) px[i] = i % 2 ? 0xFFFFFF : 0;
    SDL_Surface *s = shader_draw(px, 16, 16, 2.5f);
    int black = 0, white = 0, between = 0;
    for (int x = 0; x < 40; x++) {
        const double b = brightness(s, x, 20, 1, 1);
        if (b < 5) black++;
        else if (b > 250) white++;
        else between++;
    }
    CHECK(black >= 12 && white >= 12 && between > 0);
    CHECK(SDL_fabs(brightness(s, 0, 0, 40, 40) - 127.5) < 8);
    SDL_DestroySurface(s);
}

const ShaderTest shader_test_sharp = {.run = run, .plain_at_whole_zoom = 1};
