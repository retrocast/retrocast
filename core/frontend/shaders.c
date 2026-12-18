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
static int active;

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
    made_for = ren;
    SDL_memset(states, 0, sizeof states);  /* shortcut: the last renderer's states and shaders leak (a few bytes per new window); free them if windows are remade often */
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
        if (!states[i]) SDL_ReleaseGPUShader(device, shader);
        /* else kept: the state holds only a pointer, and SDL builds its pipeline at draw time */
    }
}

void shaders_begin(SDL_Renderer *ren, int which, SDL_Texture *tex, const SDL_FRect *src, float sx, float sy) {
    make_states(ren);
    SDL_GPURenderState *s = which > SHADER_NONE && which < SHADER_COUNT ? states[which] : NULL;
    /* the shaders blend between texels themselves; without one, SDL's pixel-art sampling */
    SDL_SetTextureScaleMode(tex, s ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_PIXELART);
    if (!s) return;
    float w, h;
    SDL_GetTextureSize(tex, &w, &h);
    const float u[8] = {w, h, sx, sy, src->x / w, src->y / h, src->w / w, src->h / h};  /* the shaders' Context */
    SDL_SetGPURenderStateFragmentUniforms(s, 0, u, sizeof u);
    SDL_SetGPURenderState(ren, s);
    active = 1;
}

void shaders_end(SDL_Renderer *ren) {
    if (active) SDL_SetGPURenderState(ren, NULL), active = 0;
}
