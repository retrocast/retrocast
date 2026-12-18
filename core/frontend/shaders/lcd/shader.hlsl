// LCD: game pixels as cells with a thin dark gap between them, as on the
// Game Boy's and Game Gear's screens. The gap is about one output pixel
// wide and fades out at small zooms.
cbuffer Context : register(b0, space3) {
    float2 tex_size;  // the texture, in texels
    float2 scale;     // output pixels per texel, per axis
    float4 src;       // the picture within the texture, in uv: x, y, width, height
};
Texture2D u_texture : register(t0, space2);
SamplerState u_sampler : register(s0, space2);

struct PSInput { float4 v_color : TEXCOORD0; float2 v_uv : TEXCOORD1;  /* as SDL's vertex shader names them on D3D12 */ };

float4 main(PSInput input) : SV_Target {
    float2 texel = input.v_uv * tex_size;
    float2 base = floor(texel);
    float4 c = u_texture.Sample(u_sampler, (base + 0.5) / tex_size) * input.v_color;
    float2 edge = min(texel - base, base + 1.0 - texel) * scale;  // output pixels to the cell's edge
    float2 cell = smoothstep(0.0, 1.0, edge);
    float grid = cell.x * cell.y;
    float amount = saturate(min(scale.x, scale.y) - 2.0);  // none at 2x, full from 3x
    c.rgb *= lerp(1.0, lerp(0.65, 1.0, grid), amount);
    return c;
}
