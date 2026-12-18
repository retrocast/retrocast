// CRT (zfast): a light, fast CRT: sharpened scaling, scanlines that thin
// with brightness and a fine monochrome mask. Ported from libretro's
// crt/shaders/zfast_crt/zfast_crt_impl.inc (FINEMASK) with its default
// parameters, original notice below.
/*
    zfast_crt_standard - A simple, fast CRT shader.

    Copyright (C) 2017 Greg Hogan (SoltanGris42)

    This program is free software; you can redistribute it and/or modify it
    under the terms of the GNU General Public License as published by the Free
    Software Foundation; either version 2 of the License, or (at your option)
    any later version.
*/
cbuffer Context : register(b0, space3) {
    float2 tex_size;  // the texture, in texels
    float2 scale;     // output pixels per texel, per axis
    float4 src;       // the picture within the texture, in uv: x, y, width, height
};
Texture2D u_texture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);  // linear

struct PSInput { float4 v_color : TEXCOORD0; float2 v_uv : TEXCOORD1;  /* as SDL's vertex shader names them on D3D12 */ };

static const float BLURSCALEX = 0.30, LOWLUMSCAN = 6.0, HILUMSCAN = 8.0;
static const float BRIGHTBOOST = 1.25, MASK_DARK = 0.25, MASK_FADE = 0.8;

float4 main(PSInput input) : SV_Target {
    // "Quilez scaling", sharper
    float2 p = input.v_uv * tex_size;
    float2 i = floor(p) + 0.5;
    float2 f = p - i;
    p = (i + 4.0 * f * f * f) / tex_size;
    p.x = lerp(p.x, input.v_uv.x, BLURSCALEX);
    float Y = f.y * f.y, YY = Y * Y;

    float whichmask = frac(floor((input.v_uv.x - src.x) * tex_size.x * scale.x) * -0.4999);
    float mask = 1.0 - (whichmask < 0.5 ? MASK_DARK : 0.0);
    float3 colour = u_texture.Sample(u_sampler, p).rgb;

    float scanLineWeight = BRIGHTBOOST - LOWLUMSCAN * (Y - 2.05 * YY);
    float scanLineWeightB = 1.0 - HILUMSCAN * (YY - 2.8 * YY * Y);
    float3 c = colour * lerp(scanLineWeight * mask, scanLineWeightB, dot(colour, 0.3333 * MASK_FADE));
    return float4(c, 1.0) * input.v_color;
}
