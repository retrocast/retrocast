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
    highp vec2 _37 = in_var_TEXCOORD1 * Context.tex_size;
    highp vec2 _38 = floor(_37);
    highp vec2 _40 = (_37 - _38) - vec2(0.5);
    bvec2 _61 = isnan(Context.scale);
    bvec2 _62 = isnan(vec2(1.0));
    highp vec2 _63 = max(Context.scale, vec2(1.0));
    highp vec2 _64 = vec2(_61.x ? vec2(1.0).x : _63.x, _61.y ? vec2(1.0).y : _63.y);
    highp vec2 _43 = vec2(_62.x ? Context.scale.x : _64.x, _62.y ? Context.scale.y : _64.y);
    highp vec2 _44 = vec2(0.5) / _43;
    out_var_SV_Target = texture(SPIRV_Cross_Combinedu_textureu_sampler, (_38 + (((_40 - clamp(_40, _44 - vec2(0.5), vec2(0.5) - _44)) * _43) + vec2(0.5))) / Context.tex_size) * in_var_TEXCOORD0;
}

