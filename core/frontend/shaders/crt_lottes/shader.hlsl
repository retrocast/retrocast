// CRT (Lottes): an arcade monitor with soft scanlines, bloom, a little
// curvature and a VGA-style shadow mask. Ported from libretro's
// crt/shaders/crt-lottes.slang with its default parameters, original
// notice below.
//
// PUBLIC DOMAIN CRT STYLED SCAN-LINE SHADER
//
//   by Timothy Lottes
//
// This is more along the style of a really good CGA arcade monitor.
// With RGB inputs instead of NTSC.
// The shadow mask example has the mask rotated 90 degrees for less chromatic aberration.
//
// Left it unoptimized to show the theory behind the algorithm.
//
// It is an example what I personally would want as a display option for pixel art games.
// Please take and use, change, or whatever.
cbuffer Context : register(b0, space3) {
    float2 tex_size;  // the texture, in texels
    float2 scale;     // output pixels per texel, per axis
    float4 src;       // the picture within the texture, in uv: x, y, width, height
};
Texture2D u_texture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);  // linear

struct PSInput { float4 v_color : TEXCOORD0; float2 v_uv : TEXCOORD1;  /* as SDL's vertex shader names them on D3D12 */ };

static const float hardScan = -8.0, hardPix = -3.0, warpX = 0.031, warpY = 0.041;
static const float maskDark = 0.5, maskLight = 1.5, brightBoost = 1.0;
static const float hardBloomPix = -1.5, hardBloomScan = -2.0, bloomAmount = 0.15, shape = 2.0;

float ToLinear1(float c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
float3 ToLinear(float3 c) { return float3(ToLinear1(c.r), ToLinear1(c.g), ToLinear1(c.b)); }
float ToSrgb1(float c) { return c < 0.0031308 ? c * 12.92 : 1.055 * pow(c, 0.41666) - 0.055; }
float3 ToSrgb(float3 c) { return float3(ToSrgb1(c.r), ToSrgb1(c.g), ToSrgb1(c.b)); }

// pos: in the picture, 0..1. The nearest texel, kept inside the picture.
float3 Fetch(float2 pos, float2 off) {
    float2 size = src.zw * tex_size;
    float2 t = clamp(floor(pos * size + off), 0.0, size - 1.0) + 0.5;
    return ToLinear(brightBoost * u_texture.Sample(u_sampler, src.xy + t / tex_size).rgb);
}
float2 Dist(float2 pos) { pos *= src.zw * tex_size; return -((pos - floor(pos)) - 0.5); }
float Gaus(float pos, float s) { return exp2(s * pow(abs(pos), shape)); }

float3 Horz3(float2 pos, float off) {
    float3 b = Fetch(pos, float2(-1.0, off)), c = Fetch(pos, float2(0.0, off)), d = Fetch(pos, float2(1.0, off));
    float dst = Dist(pos).x;
    float wb = Gaus(dst - 1.0, hardPix), wc = Gaus(dst, hardPix), wd = Gaus(dst + 1.0, hardPix);
    return (b * wb + c * wc + d * wd) / (wb + wc + wd);
}
float3 Horz5(float2 pos, float off) {
    float3 a = Fetch(pos, float2(-2.0, off)), b = Fetch(pos, float2(-1.0, off)), c = Fetch(pos, float2(0.0, off));
    float3 d = Fetch(pos, float2(1.0, off)), e = Fetch(pos, float2(2.0, off));
    float dst = Dist(pos).x;
    float wa = Gaus(dst - 2.0, hardPix), wb = Gaus(dst - 1.0, hardPix), wc = Gaus(dst, hardPix);
    float wd = Gaus(dst + 1.0, hardPix), we = Gaus(dst + 2.0, hardPix);
    return (a * wa + b * wb + c * wc + d * wd + e * we) / (wa + wb + wc + wd + we);
}
float3 Horz7(float2 pos, float off) {
    float3 sum = 0.0;
    float wsum = 0.0, dst = Dist(pos).x;
    for (int i = -3; i <= 3; i++) {
        float w = Gaus(dst + i, hardBloomPix);
        sum += Fetch(pos, float2(i, off)) * w, wsum += w;
    }
    return sum / wsum;
}
float Scan(float2 pos, float off) { return Gaus(Dist(pos).y + off, hardScan); }
float BloomScan(float2 pos, float off) { return Gaus(Dist(pos).y + off, hardBloomScan); }

float3 Tri(float2 pos) {
    return Horz3(pos, -1.0) * Scan(pos, -1.0) + Horz5(pos, 0.0) * Scan(pos, 0.0) + Horz3(pos, 1.0) * Scan(pos, 1.0);
}
float3 Bloom(float2 pos) {
    return Horz5(pos, -2.0) * BloomScan(pos, -2.0) + Horz7(pos, -1.0) * BloomScan(pos, -1.0) +
           Horz7(pos, 0.0) * BloomScan(pos, 0.0) + Horz7(pos, 1.0) * BloomScan(pos, 1.0) +
           Horz5(pos, 2.0) * BloomScan(pos, 2.0);
}
float2 Warp(float2 pos) {
    pos = pos * 2.0 - 1.0;
    pos *= float2(1.0 + pos.y * pos.y * warpX, 1.0 + pos.x * pos.x * warpY);
    return pos * 0.5 + 0.5;
}
// The stretched VGA-style shadow mask (the slang's shadowMask 3); pos in output pixels.
float3 Mask(float2 pos) {
    float3 mask = maskDark;
    float x = frac((pos.x + pos.y * 3.0) * 0.166666666);
    if (x < 0.333) mask.r = maskLight;
    else if (x < 0.666) mask.g = maskLight;
    else mask.b = maskLight;
    return mask;
}

float4 main(PSInput input) : SV_Target {
    float2 picture = (input.v_uv - src.xy) / src.zw;  // 0..1 across the picture
    float2 pos = Warp(picture);
    float3 c = Tri(pos) + Bloom(pos) * bloomAmount;
    c *= Mask(floor(picture * src.zw * tex_size * scale));
    if (any(pos < 0.0) || any(pos > 1.0)) c = 0.0;  // bent off the screen
    return float4(ToSrgb(c), 1.0) * input.v_color;
}
