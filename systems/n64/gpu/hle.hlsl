/* Fast graphics (runtime/hle.h) in the window: hle_gpu.c's shaders, which do what web/hle_web.js's do.
 * tools/gen/shaders.py compiles them. */

/* -- where -- */

cbuffer Corner : register(b0, space1) {
    float2 size;                                 // 2 / the image's, in the console's pixels
    float nearer;                                // added to the depth: a decal's, for what is far
};
struct Vertex {
    float4 at : TEXCOORD0;
    float2 st : TEXCOORD1;
    float4 shade : TEXCOORD2, prim : TEXCOORD3, env : TEXCOORD4, fog : TEXCOORD5, more : TEXCOORD6;
};
struct Inside {
    float4 position : SV_Position;
    float2 st : TEXCOORD0;
    float4 shade : TEXCOORD1;                    // the RDP's is linear on the screen: times w (k) here, and divided by it there
    float k : TEXCOORD2;
    float4 prim : TEXCOORD3, env : TEXCOORD4, fog : TEXCOORD5, more : TEXCOORD6;
};
Inside corner(Vertex v) {
    Inside o;
    const float w = v.at.w, z = v.at.z / w;
    const float much = nearer * (z < .5 ? 16 : z < .75 ? 8 : z < .875 ? 4 : 1);  // as rdp.c's depth_test
    o.position = float4(v.at.x * size.x - w, w - v.at.y * size.y, v.at.z + much * w, w);
    o.st = v.st;
    o.shade = v.shade * w;
    o.k = w;
    o.prim = v.prim, o.env = v.env, o.fog = v.fog, o.more = v.more;
    return o;
}

/* A part of a texture on a part of what is drawn to, both 0 to 1 from the top left: left, top, right, bottom */
cbuffer Place : register(b0, space1) { float4 from, to; float depth; };
struct Placed { float4 position : SV_Position; float2 st : TEXCOORD0; };
Placed place(uint id : SV_VertexID) {
    Placed o;
    const float2 p = float2(id & 1, id >> 1), at = lerp(to.xy, to.zw, p);
    o.position = float4(at.x * 2 - 1, 1 - at.y * 2, depth, 1);
    o.st = lerp(from.xy, from.zw, p);
    return o;
}

/* -- what -- */

Texture2DArray picture : register(t0, space2);   // textures of one size share one (hle_gpu.c)
SamplerState sampling : register(s0, space2);
Texture2DArray picture1 : register(t1, space2);
SamplerState sampling1 : register(s1, space2);

/* One shader for all that the combiner and the blender can do: their inputs are sums, and `w` says how much of what (hle_gpu.c's `weights`) */
static const int STEP = 27, BLEND = 54, FLAGS = 60;
cbuffer Pipeline : register(b0, space3) { float4 w[64]; };
cbuffer Draw : register(b1, space3) { float4 st1, lod; float2 layers; float seed; };  // seed: another for each draw's noise
static float4 numbers;                           // 1, the levels' fraction, the primitive's, noise
static const float LESS = 255. / 256, MOST = 31. / 32;  // the RDP multiplies by 256ths, and its blender by 32nds, of which 255 are too few

float3 rgb(float4x4 m, Inside v, int i) { return mul(w[i], m).rgb + v.prim.rgb * w[i + 1].x + v.env.rgb * w[i + 1].y + dot(numbers, w[i + 2]); }
float alpha(float4 m, Inside v, int i) { return dot(m, w[i]) + v.prim.a * w[i + 1].x + v.env.a * w[i + 1].y + dot(numbers, w[i + 2]); }
float4 step_of(int i, Inside v, float4 c, float4 texel, float4 texel1, float4 shade) {
    const float4x4 m = float4x4(c, texel, texel1, shade);
    const float4 a = float4(c.a, texel.a, texel1.a, shade.a);
    return float4((rgb(m, v, i) - rgb(m, v, i + 6)) * (rgb(m, v, i + 12) + alpha(a, v, i + 24)) * LESS + rgb(m, v, i + 18),
                  (alpha(a, v, i + 3) - alpha(a, v, i + 9)) * alpha(a, v, i + 15) * LESS + alpha(a, v, i + 21));
}

/* As rdp.c's: new for each draw, or a shape that grows through it would show a pattern that stands still (Kirby 64) */
float grain(uint x, uint y, uint p) {
    for (int i = 0; i < 3; ++i) {
        const uint a = (x >> 8 ^ y) * 1103515245u, b = (y >> 8 ^ p) * 1103515245u, c = (p >> 8 ^ x) * 1103515245u;
        x = a, y = b, p = c;
    }
    return float(x >> 16 & 255) / 256;
}

float4 pixel(Inside v) : SV_Target {
    const float4 shade = v.shade / v.k, flags = w[FLAGS], least = w[FLAGS + 1], kind = w[FLAGS + 2];  // least: alpha at least the vertices', a number, noise; kind: levels, detail, sharpen
    const float noise = flags.w > 0 ? grain(uint(v.position.x), uint(v.position.y), uint(seed)) : 0;
    const float2 across = ddx(v.st), down = ddy(v.st);
    const float2 at = v.st - .5 * v.more.z * (across + down), at1 = at * st1.xy + st1.zw;  // a corner's (hle_vertex), or its middle's
    float4 texel, texel1 = 0, c = 0;
    numbers = float4(1 / LESS, 0, v.more.y, noise);
    if (w[FLAGS + 3].x > 0) {                    // the level of detail is the pixel's own
        const float2 x = abs(across) * lod.xy, y = abs(down) * lod.xy;
        const float away = floor(max(max(x.x, x.y), max(y.x, y.y)));  // 32nds of a texel to the next pixel
        const bool close = away < 32, own = kind.y + kind.z > 0;
        float level = close ? 0 : floor(log2(away / 32) + .0005);
        const bool last = close ? lod.z == 0 : level >= lod.z;
        numbers.y = away >= 16384 || (last && !own) ? 1 : close ? own ? max(away, lod.w) / 32 - kind.z : 0 : away / 32 / exp2(level) - 1;
        if (last) level = lod.z;
        if (kind.x > 0) {
            if (close && kind.y > 0) texel = picture.SampleLevel(sampling, float3(at, layers.x), 0);
            else texel = picture1.SampleLevel(sampling1, float3(at1, layers.y), level);
            texel1 = picture1.SampleLevel(sampling1, float3(at1, layers.y), last || (close && kind.z == 0) ? level : level + 1);
        } else {
            texel = picture.SampleLevel(sampling, float3(at, layers.x), 0);
            if (flags.y > 0) texel1 = picture1.SampleLevel(sampling1, float3(at1, layers.y), 0);
        }
    } else {
        texel = picture.SampleLevel(sampling, float3(at, layers.x), 0);
        if (flags.y > 0) texel1 = picture1.SampleLevel(sampling1, float3(at1, layers.y), 0);
    }
    if (flags.x > 0) c = step_of(0, v, c, texel, texel1, shade);
    c = step_of(STEP, v, c, texel, texel1, shade);
    /* 9 bits of the RDP's: below -128 it is all, from 384 on nothing. Mischief Makers fades to white with 0 - 255 + a dark texel */
    c = saturate(c + 4 * step(c, -.504) - 4 * step(1.504, c));
    if (w[FLAGS + 3].y > 0) {
        const float grit = least.w < 1 ? .002 : .0157;  // alpha's dither, 0 to 7 of 255, comes before the test: here its mean
        if (c.a < max(v.more.x * least.x - grit, least.y) || c.a < noise * least.z) discard;
    }
    float4 o = float4(c.rgb, 0);                 // and how much of the image's colour
    for (int i = BLEND; i < FLAGS; i += 3) {
        const float whole = i > BLEND && c.a > .998 ? 1 : c.a * (i > BLEND ? least.w : MOST);
        const float a = dot(float4(whole, v.fog.a * MOST, shade.a * MOST, 1), w[i + 2]), b = (1 - a) * w[i].w + w[i + 1].w;
        o = (o * w[i].x + float4(v.fog.rgb * w[i].z, w[i].y)) * a + (o * w[i + 1].x + float4(v.fog.rgb * w[i + 1].z, w[i + 1].y)) * b;
    }
    /* The 32nd of the image that is left behind an opaque pixel: 16 bits cut it off without dithering, but a bright pixel needs it to stay bright */
    if (o.a < kind.w) o.a *= min(o.r, min(o.g, o.b));
    return float4(o.rgb * flags.z, 1 - o.a);
}

cbuffer Plain : register(b0, space3) { float4 color; };
float4 plain(Placed p) : SV_Target { return color; }

float4 paint(Placed p) : SV_Target {             // color.x: the texture's layer
    const float4 c = picture.SampleLevel(sampling, float3(p.st, color.x), 0);
    if (c.a < .25) discard;
    return float4(c.rgb, step(.75, c.a));
}

/* row: how high one is, for the VI reads on into the next one, or starts in the one before; behind the last it is black (Star Wars Racer) */
cbuffer Shown : register(b0, space3) { float white, row; uint gamma; };
Texture2D image : register(t0, space2);
float4 shown(Placed p) : SV_Target {
    const float over = floor(p.st.x);
    const float3 c = image.SampleLevel(sampling, p.st + float2(-over, over * row), 0).rgb * (p.st.y < 1 + row ? white : 0);
    return float4(gamma ? sqrt(c + (gamma == 3 ? .002 : 0)) : c, 0);
}

/* Depths for the processor, in 24 bits: `image` is a depth buffer */
float4 deep(Placed p) : SV_Target {
    const uint z = uint(min(image.SampleLevel(sampling, p.st, 0).r * 16777215. + .5, 16777215.));  // the farthest would be rounded to one more
    return float4(z & 255, z >> 8 & 255, z >> 16 & 255, 255) / 255;
}
