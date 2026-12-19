#include "shaders_gpu_test.h"

/* a straight edge stays as it is, a diagonal one loses its stairs */
static void run(void) {
    static Uint32 px[16 * 16];
    for (int diagonal = 0; diagonal < 2; diagonal++) {
        for (int i = 0; i < 16 * 16; i++) px[i] = i % 16 < (diagonal ? i / 16 : 8) ? 0xFFFFFF : 0;
        SDL_Surface *s = shader_draw(px, 16, 16, 8), *plain = plain_draw(px, 16, 16, 8);
        if (diagonal) CHECK(differences(s, plain) > 0);
        else CHECK(differences(s, plain) == 0);
        SDL_DestroySurface(s), SDL_DestroySurface(plain);
    }
}

const ShaderTest shader_test_omniscale = {.run = run};
