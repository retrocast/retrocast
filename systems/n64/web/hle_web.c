/* Fast graphics (hle.h) in the browser page, with WebGL 2: hle_web.js does the work. */
#include "hle_web.h"

#include <emscripten.h>
#include <stddef.h>

_Static_assert(sizeof(hle_vertex) == 44 && offsetof(hle_vertex, shade) == 24 && offsetof(hle_vertex, test) == 40 && sizeof(hle_draw) == 88 &&
               offsetof(hle_draw, st1) == 56 && sizeof(hle_pipeline) == 36 && offsetof(hle_pipeline, two) == 24 && sizeof(hle_view) == 40, "hle_web.js has these");

EM_JS(int, hle_js_open, (unsigned times, unsigned lines), { return Module.hle.open(times, lines); })
EM_JS(void, hle_js_pipeline, (hle_card *c, unsigned id, const hle_pipeline *p), { Module.hle.pipeline(id, p); })
EM_JS(void, hle_js_texture, (hle_card *c, unsigned id, unsigned level, unsigned levels, const uint8_t *rgba, unsigned width, unsigned height),
      { Module.hle.texture(id, level, levels, rgba, width, height); })
EM_JS(void, hle_js_image, (hle_card *c, unsigned id, unsigned width, unsigned height), { Module.hle.image(id, width, height); })
EM_JS(void, hle_js_read, (hle_card *c, unsigned id, uint8_t *rgba), { Module.hle.read(id, rgba); })
EM_JS(void, hle_js_draws, (hle_card *c, const hle_draw *d, unsigned draws, const hle_vertex *v, unsigned vertices), { Module.hle.draw(d, draws, v, vertices); })
EM_JS(void, hle_js_show, (hle_card *c, unsigned image, const hle_view *v), { Module.hle.show(image, v); })
EM_JS(void, hle_js_shown, (hle_card *c, const uint32_t *rgb, unsigned width, unsigned height), { Module.hle.picture(rgb, width, height); })
EM_JS(void, hle_js_closed, (hle_card *c), { Module.hle.close(); })
EM_JS(int, hle_web_back, (void), { return Module.hle.back; })

hle_card *hle_web(unsigned times, unsigned lines)
{
    static hle_card card = {hle_js_pipeline, hle_js_texture, hle_js_image, hle_js_read, hle_js_draws, hle_js_show, hle_js_shown, hle_js_closed, NULL};
    return hle_js_open(times, lines) ? &card : NULL;
}
