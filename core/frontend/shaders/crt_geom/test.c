#include "shaders_gpu_test.h"

/* the curve leaves the corners black, and the middles of the edges lit */
static void run(void) {
    static Uint32 px[32 * 32];
    SDL_memset(px, 0xFF, sizeof px);
    SDL_Surface *s = shader_draw(px, 32, 32, 8);
    const int far = 256 - 3;
    CHECK(brightness(s, 0, 0, 3, 3) < 5 && brightness(s, far, 0, 3, 3) < 5);
    CHECK(brightness(s, 0, far, 3, 3) < 5 && brightness(s, far, far, 3, 3) < 5);
    CHECK(brightness(s, 8, 120, 16, 16) > 60 && brightness(s, 232, 120, 16, 16) > 60);
    SDL_DestroySurface(s);
    check_scanlines();
}

const ShaderTest shader_test_crt_geom = {.run = run};
