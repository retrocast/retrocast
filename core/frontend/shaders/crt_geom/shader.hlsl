// CRT (Geom): a curved tube with rounded corners, Lanczos-sharp lines,
// beam-shaped scanlines and an aperture mask. Ported from libretro's
// crt/shaders/crt-geom.slang with its default parameters (no tilt, no
// interlacing), original notice below.
/*
    CRT-interlaced

    Copyright (C) 2010-2012 cgwg, Themaister and DOLLS

    This program is free software; you can redistribute it and/or modify it
    under the terms of the GNU General Public License as published by the Free
    Software Foundation; either version 2 of the License, or (at your option)
    any later version.

    (cgwg gave their consent to have the original version of this shader
    distributed under the GPL in this message:

    http://board.byuu.org/viewtopic.php?p=26075#p26075

    "Feel free to distribute my shaders under the GPL. After all, the
    barrel distortion code was taken from the Curvature shader, which is
    under the GPL."
    )
*/
cbuffer Context : register(b0, space3) {
    float2 tex_size;  // the texture, in texels
    float2 scale;     // output pixels per texel, per axis
    float4 src;       // the picture within the texture, in uv: x, y, width, height
};
Texture2D u_texture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);  // linear

struct PSInput { float4 v_color : TEXCOORD0; float2 v_uv : TEXCOORD1;  /* as SDL's vertex shader names them on D3D12 */ };

static const float CRTgamma = 2.4, monitorgamma = 2.2, d = 1.5, R = 2.0;
static const float cornersize = 0.03, cornersmooth = 1000.0;
static const float DOTMASK = 0.3, DOTMASK_brightboost = 0.0, scanline_weight = 0.3, lum = 0.0;
static const float2 sinangle = 0.0, cosangle = 1.0;  // no tilt
static const float2 aspect = 0.75;  // the slang's vec2(... ? (0.75, 1.0) : (1.0, 0.75)) is GLSL's comma operator: 0.75
static const float PI = 3.141592653589;
#define FIX(c) max(abs(c), 1e-5)

// c: in the picture, 0..1; kept inside it
float4 TEX2D(float2 c) {
    float2 size = src.zw * tex_size;
    float2 t = clamp(c * size, 0.5, size - 0.5);
    return pow(u_texture.Sample(u_sampler, src.xy + t / tex_size), CRTgamma);
}

float intersect(float2 xy) {
    float A = dot(xy, xy) + d * d;
    float B = 2.0 * (R * (dot(xy, sinangle) - d * cosangle.x * cosangle.y) - d * d);
    float C = d * d + 2.0 * R * d * cosangle.x * cosangle.y;
    return (-B - sqrt(B * B - 4.0 * A * C)) / (2.0 * A);
}
float2 bkwtrans(float2 xy) {
    float c = intersect(xy);
    float2 pt = (c * xy + R * sinangle) / R;
    float2 poc = pt / cosangle;
    float2 tang = sinangle / cosangle;
    float A = dot(tang, tang) + 1.0, B = -2.0 * dot(poc, tang), C = dot(poc, poc) - 1.0;
    float a = (-B + sqrt(B * B - 4.0 * A * C)) / (2.0 * A);
    float2 uv = (pt - a * sinangle) / cosangle;
    float r = FIX(R * acos(a));
    return uv * r / sin(r / R);
}
float2 fwtrans(float2 uv) {
    float r = FIX(sqrt(dot(uv, uv)));
    uv *= sin(r / R) / r;
    float x = 1.0 - cos(r / R);
    float D = d / R + x * cosangle.x * cosangle.y + dot(uv, sinangle);
    return d * (uv * cosangle - x * sinangle) / D;
}
float3 maxscale() {
    float2 c = bkwtrans(-R * sinangle / (1.0 + R / d * cosangle.x * cosangle.y));
    float2 a = 0.5 * aspect;
    float2 lo = float2(fwtrans(float2(-a.x, c.y)).x, fwtrans(float2(c.x, -a.y)).y) / aspect;
    float2 hi = float2(fwtrans(float2(+a.x, c.y)).x, fwtrans(float2(c.x, +a.y)).y) / aspect;
    return float3((hi + lo) * aspect * 0.5, max(hi.x - lo.x, hi.y - lo.y));
}

float4 scanlineWeights(float distance, float4 color) {
    float4 wid = 2.0 + 2.0 * pow(color, 4.0);
    float4 weights = distance / scanline_weight;
    return (lum + 1.4) * exp(-pow(weights * rsqrt(0.5 * wid), wid)) / (0.6 + 0.2 * wid);
}
float2 transform(float2 coord, float3 stretch) {
    coord = (coord - 0.5) * aspect * stretch.z + stretch.xy;
    return bkwtrans(coord) / aspect + 0.5;
}
float corner(float2 coord) {
    coord = min(coord, 1.0 - coord) * aspect;
    float2 cdist = cornersize;
    coord = cdist - min(coord, cdist);
    return saturate((cdist.x - sqrt(dot(coord, coord))) * cornersmooth);
}

float4 main(PSInput input) : SV_Target {
    float2 picture = (input.v_uv - src.xy) / src.zw;  // 0..1 across the picture
    float2 size = src.zw * tex_size;                  // the picture, in texels
    float2 xy = transform(picture, maxscale());
    float cval = corner(xy);

    float2 ratio_scale = xy * size - 0.5;
    float2 uv_ratio = frac(ratio_scale);
    xy = (floor(ratio_scale) + 0.5) / size;
    float2 one = 1.0 / size;

    // Lanczos2 across the line
    float4 coeffs = FIX(PI * float4(1.0 + uv_ratio.x, uv_ratio.x, 1.0 - uv_ratio.x, 2.0 - uv_ratio.x));
    coeffs = 2.0 * sin(coeffs) * sin(coeffs / 2.0) / (coeffs * coeffs);
    coeffs /= dot(coeffs, 1.0);
    float4 col = saturate(TEX2D(xy + float2(-one.x, 0.0)) * coeffs.x + TEX2D(xy) * coeffs.y +
                          TEX2D(xy + float2(one.x, 0.0)) * coeffs.z + TEX2D(xy + float2(2.0 * one.x, 0.0)) * coeffs.w);
    float4 col2 = saturate(TEX2D(xy + float2(-one.x, one.y)) * coeffs.x + TEX2D(xy + float2(0.0, one.y)) * coeffs.y +
                           TEX2D(xy + one) * coeffs.z + TEX2D(xy + float2(2.0 * one.x, one.y)) * coeffs.w);

    // the current and next lines' beams, oversampled 3x
    float4 weights = scanlineWeights(uv_ratio.y, col);
    float4 weights2 = scanlineWeights(1.0 - uv_ratio.y, col2);
    float filter_ = fwidth(ratio_scale.y);
    uv_ratio.y += 1.0 / 3.0 * filter_;
    weights = (weights + scanlineWeights(uv_ratio.y, col)) / 3.0;
    weights2 = (weights2 + scanlineWeights(abs(1.0 - uv_ratio.y), col2)) / 3.0;
    uv_ratio.y -= 2.0 / 3.0 * filter_;
    weights += scanlineWeights(abs(uv_ratio.y), col) / 3.0;
    weights2 += scanlineWeights(abs(1.0 - uv_ratio.y), col2) / 3.0;
    float3 mul_res = (col * weights + col2 * weights2).rgb * cval;

    // the aperture mask (mask_type 1: magenta and green columns)
    float2 out_px = picture * size * scale;
    float3 mask = floor(fmod(out_px.x, 2.0)) > 0.5 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 1.0);
    float fbright = (255.0 - 255.0 * 0.5) / (scale.x * scale.y);
    float aperture_average = lerp(1.0 - DOTMASK * (1.0 - DOTMASK_brightboost), 1.0, fbright);
    float3 clow = (1.0 - DOTMASK) * mul_res + DOTMASK * DOTMASK_brightboost * mul_res * mul_res;
    float ifbright = 1.0 / fbright;
    float3 chi = ifbright * aperture_average * mul_res - (ifbright - 1.0) * clow;
    float3 cout = lerp(clow, chi, mask);

    return float4(pow(max(cout, 0.0), 1.0 / monitorgamma), 1.0) * input.v_color;
}
