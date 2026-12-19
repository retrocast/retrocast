#version 300 es
precision mediump float;
precision highp int;

layout(std140) uniform type_Context
{
    highp vec2 tex_size;
    highp vec2 scale;
    highp vec4 src;
} Context;

uniform highp sampler2D SPIRV_Cross_Combinedu_textureu_sampler;

in highp vec4 in_var_TEXCOORD0;
in highp vec2 in_var_TEXCOORD1;
layout(location = 0) out highp vec4 out_var_SV_Target;

void main()
{
    highp vec2 _43 = in_var_TEXCOORD1 * Context.tex_size;
    highp vec2 _44 = floor(_43);
    highp vec4 _50 = texture(SPIRV_Cross_Combinedu_textureu_sampler, (_44 + vec2(0.5)) / Context.tex_size);
    highp vec4 _51 = _50 * in_var_TEXCOORD0;
    highp vec2 _52 = _43 - _44;
    highp vec2 _54 = (_44 + vec2(1.0)) - _43;
    bvec2 _78 = isnan(_52);
    bvec2 _79 = isnan(_54);
    highp vec2 _80 = min(_52, _54);
    highp vec2 _81 = vec2(_78.x ? _54.x : _80.x, _78.y ? _54.y : _80.y);
    highp vec2 _59 = smoothstep(vec2(0.0), vec2(1.0), vec2(_79.x ? _52.x : _81.x, _79.y ? _52.y : _81.y) * Context.scale);
    highp vec3 _73 = _51.xyz * mix(1.0, mix(0.64999997615814208984375, 1.0, _59.x * _59.y), clamp((isnan(Context.scale.y) ? Context.scale.x : (isnan(Context.scale.x) ? Context.scale.y : min(Context.scale.x, Context.scale.y))) - 2.0, 0.0, 1.0));
    out_var_SV_Target = vec4(_73.x, _73.y, _73.z, _51.w);
}

