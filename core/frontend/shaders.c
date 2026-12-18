#include "shaders.h"

/* shaders/<name>/shader.{spv,dxil,msl}, written into C arrays by CMake (embed_file) */
#define SHADER_CODE(name)                                                                     \
    extern const unsigned char shader_##name##_spv[], shader_##name##_dxil[], shader_##name##_msl[]; \
    extern const unsigned shader_##name##_spv_size, shader_##name##_dxil_size, shader_##name##_msl_size;
SHADER_LIST(SHADER_CODE)

typedef struct {
    const unsigned char *spv, *dxil, *msl;
    const unsigned *spv_size, *dxil_size, *msl_size;
} Code;
#define CODE(name) {shader_##name##_spv, shader_##name##_dxil, shader_##name##_msl, \
                     &shader_##name##_spv_size, &shader_##name##_dxil_size, &shader_##name##_msl_size}
#define CODE_AT(name) [SHADER_##name] = CODE(name),
static const Code CODES[SHADER_COUNT] = {SHADER_LIST(CODE_AT)};

static SDL_Renderer *made_for;  /* the renderer the states below belong to */
static SDL_GPURenderState *states[SHADER_COUNT];
static SDL_GPUShader *shaders[SHADER_COUNT];  /* kept with their states: a state holds only a pointer, and SDL builds its pipeline at draw time */

SDL_Renderer *shaders_renderer(SDL_Window *win, const char *gpu_driver) {
    SDL_Renderer *ren = NULL;
    if (!SDL_GetHint(SDL_HINT_RENDER_DRIVER)) {  /* a driver the player named wins */
        SDL_PropertiesID p = SDL_CreateProperties();
        SDL_SetPointerProperty(p, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, win);
        SDL_SetStringProperty(p, SDL_PROP_RENDERER_CREATE_NAME_STRING, "gpu");
        SDL_SetBooleanProperty(p, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_SPIRV_BOOLEAN, true);
        SDL_SetBooleanProperty(p, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_DXIL_BOOLEAN, true);
        SDL_SetBooleanProperty(p, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_MSL_BOOLEAN, true);
        int named = gpu_driver && SDL_strcmp(gpu_driver, "auto");
        SDL_SetHint(SDL_HINT_GPU_DRIVER, named ? gpu_driver : NULL);  /* SDL_GPU_DRIVER in the environment still wins */
        ren = SDL_CreateRendererWithProperties(p);
        if (!ren && named) {  /* that one isn't here: SDL's choice */
            SDL_Log("GPU driver %s: %s", gpu_driver, SDL_GetError());
            SDL_SetHint(SDL_HINT_GPU_DRIVER, NULL);
            ren = SDL_CreateRendererWithProperties(p);
        }
        SDL_DestroyProperties(p);
        if (!ren) SDL_Log("GPU renderer: %s; no display shaders", SDL_GetError());
    }
    return ren ? ren : SDL_CreateRenderer(win, NULL);
}

/* The states for ren, made once: none when it is not the GPU renderer. */
static void make_states(SDL_Renderer *ren) {
    if (made_for == ren) return;
    if (made_for) shaders_quit(made_for);
    made_for = ren;
    SDL_GPUDevice *device = SDL_GetGPURendererDevice(ren);
    if (!device) return;
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    for (int i = 1; i < SHADER_COUNT; i++) {
        const Code *c = &CODES[i];
        SDL_GPUShaderCreateInfo info;
        SDL_zero(info);
        if (formats & SDL_GPU_SHADERFORMAT_SPIRV) info.format = SDL_GPU_SHADERFORMAT_SPIRV, info.code = c->spv, info.code_size = *c->spv_size;
        else if (formats & SDL_GPU_SHADERFORMAT_DXIL) info.format = SDL_GPU_SHADERFORMAT_DXIL, info.code = c->dxil, info.code_size = *c->dxil_size;
        else if (formats & SDL_GPU_SHADERFORMAT_MSL) info.format = SDL_GPU_SHADERFORMAT_MSL, info.code = c->msl, info.code_size = *c->msl_size;
        else return;
        info.entrypoint = info.format == SDL_GPU_SHADERFORMAT_MSL ? "main0" : "main";  /* SPIRV-Cross renames main */
        info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_samplers = 1, info.num_uniform_buffers = 1;
        SDL_GPUShader *shader = SDL_CreateGPUShader(device, &info);
        if (!shader) {
            SDL_Log("shader %d: %s", i, SDL_GetError());
            continue;
        }
        SDL_GPURenderStateCreateInfo create;
        SDL_zero(create);
        create.fragment_shader = shader;
        states[i] = SDL_CreateGPURenderState(ren, &create);
        if (!states[i]) SDL_Log("shader %d: %s", i, SDL_GetError());
        if (states[i]) shaders[i] = shader;
        else SDL_ReleaseGPUShader(device, shader);
    }
}

/* The texture the picture is shrunk into, one texel a game pixel, and the renderer it belongs to. */
static SDL_Texture *small;
static SDL_Renderer *small_for;

void shaders_draw(SDL_Renderer *ren, int which, SDL_Texture *tex, const SDL_FRect *src, const SDL_FRect *dst, const int grid[4]) {
    make_states(ren);
    SDL_GPURenderState *s = which > SHADER_NONE && which < SHADER_COUNT ? states[which] : NULL;
    SDL_FRect whole, blocks;
    if (s && (grid[0] > 1 || grid[1] > 1)) {  /* each game pixel a block: the shader gets the game's own pixels */
        const int gx = grid[0], gy = grid[1];
        int w = ((int)src->w - grid[2]) / gx, h = ((int)src->h - grid[3]) / gy;  /* whole blocks; a part at an edge is left out */
        blocks = (SDL_FRect){src->x + grid[2], src->y + grid[3], (float)(w * gx), (float)(h * gy)};
        float tw = 0, th = 0;
        if (small && small_for == ren) SDL_GetTextureSize(small, &tw, &th);
        if (small_for != ren || tw != w || th != h) {
            if (small && small_for == ren) SDL_DestroyTexture(small);  /* another renderer's went with it */
            small = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
            small_for = ren;
        }
        if (small) {
            SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
            SDL_Texture *target = SDL_GetRenderTarget(ren);  /* the window's, or a caller's */
            SDL_SetRenderTarget(ren, small);
            SDL_RenderTexture(ren, tex, &blocks, NULL);
            SDL_SetRenderTarget(ren, target);
            whole = (SDL_FRect){0, 0, (float)w, (float)h};
            tex = small, src = &whole;
        }
    }
    /* the shaders blend between texels themselves; without one, SDL's pixel-art sampling */
    SDL_SetTextureScaleMode(tex, s ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_PIXELART);
    if (s) {
        float w, h;
        SDL_GetTextureSize(tex, &w, &h);
        const float u[8] = {w, h, dst->w / src->w, dst->h / src->h,  /* the shaders' Context */
                            src->x / w, src->y / h, src->w / w, src->h / h};
        SDL_SetGPURenderStateFragmentUniforms(s, 0, u, sizeof u);
        SDL_SetGPURenderState(ren, s);
    }
    SDL_RenderTexture(ren, tex, src, dst);
    if (s) SDL_SetGPURenderState(ren, NULL);
}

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

void shaders_quit(SDL_Renderer *ren) {
    if (small && small_for == ren) SDL_DestroyTexture(small), small = NULL, small_for = NULL;
    if (made_for != ren) return;
    SDL_GPUDevice *device = SDL_GetGPURendererDevice(ren);
    for (int i = 0; i < SHADER_COUNT; i++) {
        if (states[i]) SDL_DestroyGPURenderState(states[i]);  /* before its shader */
        if (shaders[i]) SDL_ReleaseGPUShader(device, shaders[i]);
        states[i] = NULL, shaders[i] = NULL;
    }
    made_for = NULL;
}
