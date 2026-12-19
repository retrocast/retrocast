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
    highp vec2 _53 = in_var_TEXCOORD1 * Context.tex_size;
    highp vec2 _55 = floor(_53) + vec2(0.5);
    highp vec2 _56 = _53 - _55;
    highp vec2 _61 = (_55 + (((_56 * 4.0) * _56) * _56)) / Context.tex_size;
    _61.x = mix(_61.x, in_var_TEXCOORD1.x, 0.300000011920928955078125);
    highp float _66 = _56.y;
    highp float _67 = _66 * _66;
    highp float _68 = _67 * _67;
    bool _81 = fract(floor(((in_var_TEXCOORD1.x - Context.src.x) * Context.tex_size.x) * Context.scale.x) * (-0.4999000132083892822265625)) < 0.5;
    highp float _83 = 0.75;
    highp float _84 = 1.0;
    highp vec3 _90 = texture(SPIRV_Cross_Combinedu_textureu_sampler, _61).xyz;
    out_var_SV_Target = vec4(_90 * mix((1.25 - (6.0 * (_67 - (2.0499999523162841796875 * _68)))) * (_81 ? 0.75 : 1.0), 1.0 - (8.0 * (_68 - ((2.7999999523162841796875 * _68) * _67))), dot(_90, vec3(0.266640007495880126953125))), 1.0) * in_var_TEXCOORD0;
}

