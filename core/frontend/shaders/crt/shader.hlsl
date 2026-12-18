// CRT: each line drawn as a beam whose height grows with its brightness,
// dark gaps between lines, and an RGB aperture mask. Flat (no curvature).
// The effect fades out at small zooms, where there is no room for it.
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
    // across: sharp bilinear; down: the line's centre
    float cx = texel.x - base.x - 0.5;
    float region = 0.5 - 0.5 / max(scale.x, 1.0);
    float fx = (cx - clamp(cx, -region, region)) * max(scale.x, 1.0) + 0.5;
    float4 c = u_texture.Sample(u_sampler, float2(base.x + fx, base.y + 0.5) / tex_size) * input.v_color;
    float3 lin = pow(max(c.rgb, 0.0), 2.2);

    // the beam: a Gaussian across the line, wider when brighter
    float dy = texel.y - base.y - 0.5;
    float3 sigma = lerp(0.22, 0.42, lin);
    float3 beam = exp(-dy * dy / (2.0 * sigma * sigma));
    float3 mean = sigma * 2.5066;  // the Gaussian's area, keeps the line's brightness
    float lines = saturate((scale.y - 1.5) / 1.5);
    lin *= lerp(1.0, beam / min(mean, 1.0), lines);

    // the mask: red, green and blue stripes, a third of the output pixels each
    float mx = fmod(floor(input.v_uv.x * tex_size.x * scale.x), 3.0);
    float3 mask = mx < 1.0 ? float3(1.0, 0.7, 0.7) : mx < 2.0 ? float3(0.7, 1.0, 0.7) : float3(0.7, 0.7, 1.0);
    lin *= lerp(1.0, mask * 1.25, saturate((scale.x - 1.5) / 1.5));

    return float4(pow(saturate(lin), 1.0 / 2.2), c.a);
}
