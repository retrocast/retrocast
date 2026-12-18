// Sharp bilinear: each game pixel a solid block, with only the one output
// pixel at its edge blended, so blocks stay even at any zoom (8:7 pixels,
// fit scaling) without the blur of plain bilinear.
cbuffer Context : register(b0, space3) {
    float2 tex_size;  // the texture, in texels
    float2 scale;     // output pixels per texel, per axis
    float4 src;       // the picture within the texture, in uv: x, y, width, height
};
Texture2D u_texture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);  // linear

struct PSInput { float4 v_color : TEXCOORD0; float2 v_uv : TEXCOORD1;  /* as SDL's vertex shader names them on D3D12 */ };

float4 main(PSInput input) : SV_Target {
    float2 texel = input.v_uv * tex_size;
    float2 base = floor(texel);
    float2 centre = texel - base - 0.5;
    float2 region = 0.5 - 0.5 / max(scale, 1.0);  // the flat part of each texel
    float2 f = (centre - clamp(centre, -region, region)) * max(scale, 1.0) + 0.5;
    return u_texture.Sample(u_sampler, (base + f) / tex_size) * input.v_color;
}
