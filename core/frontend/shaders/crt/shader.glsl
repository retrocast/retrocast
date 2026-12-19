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
    highp vec2 _60 = in_var_TEXCOORD1 * Context.tex_size;
    highp vec2 _61 = floor(_60);
    highp float _63 = _61.x;
    highp float _65 = (_60.x - _63) - 0.5;
    highp float _68 = isnan(1.0) ? Context.scale.x : (isnan(Context.scale.x) ? 1.0 : max(Context.scale.x, 1.0));
    highp float _69 = 0.5 / _68;
    highp float _79 = _61.y;
    highp vec4 _84 = texture(SPIRV_Cross_Combinedu_textureu_sampler, vec2(_63 + (((_65 - clamp(_65, _69 - 0.5, 0.5 - _69)) * _68) + 0.5), _79 + 0.5) / Context.tex_size);
    highp vec4 _85 = _84 * in_var_TEXCOORD0;
    highp vec3 _86 = _85.xyz;
    bvec3 _148 = isnan(_86);
    bvec3 _149 = isnan(vec3(0.0));
    highp vec3 _150 = max(_86, vec3(0.0));
    highp vec3 _151 = vec3(_148.x ? vec3(0.0).x : _150.x, _148.y ? vec3(0.0).y : _150.y, _148.z ? vec3(0.0).z : _150.z);
    highp vec3 _88 = pow(vec3(_149.x ? _86.x : _151.x, _149.y ? _86.y : _151.y, _149.z ? _86.z : _151.z), vec3(2.2000000476837158203125));
    highp float _90 = _60.y - _79;
    highp vec3 _92 = mix(vec3(0.2199999988079071044921875), vec3(0.4199999868869781494140625), _88);
    highp vec3 _100 = _92 * 2.506599903106689453125;
    bvec3 _153 = isnan(_100);
    bvec3 _154 = isnan(vec3(1.0));
    highp vec3 _155 = min(_100, vec3(1.0));
    highp vec3 _156 = vec3(_153.x ? vec3(1.0).x : _155.x, _153.y ? vec3(1.0).y : _155.y, _153.z ? vec3(1.0).z : _155.z);
    highp float _116 = floor((in_var_TEXCOORD1.x * Context.tex_size.x) * Context.scale.x);
    highp float _117 = _116 - 3.0 * trunc(_116 / 3.0);
    highp vec3 _125;
    if (_117 < 1.0)
    {
        _125 = vec3(1.0, 0.699999988079071044921875, 0.699999988079071044921875);
    }
    else
    {
        bvec3 _123 = bvec3(_117 < 2.0);
        _125 = vec3(_123.x ? vec3(0.699999988079071044921875, 1.0, 0.699999988079071044921875).x : vec3(0.699999988079071044921875, 0.699999988079071044921875, 1.0).x, _123.y ? vec3(0.699999988079071044921875, 1.0, 0.699999988079071044921875).y : vec3(0.699999988079071044921875, 0.699999988079071044921875, 1.0).y, _123.z ? vec3(0.699999988079071044921875, 1.0, 0.699999988079071044921875).z : vec3(0.699999988079071044921875, 0.699999988079071044921875, 1.0).z);
    }
    out_var_SV_Target = vec4(pow(clamp((_88 * mix(vec3(1.0), exp(vec3((0.5 - _90) * (_90 - 0.5)) / ((_92 * 2.0) * _92)) / vec3(_154.x ? _100.x : _156.x, _154.y ? _100.y : _156.y, _154.z ? _100.z : _156.z), vec3(clamp((Context.scale.y - 1.5) * 0.666666686534881591796875, 0.0, 1.0)))) * mix(vec3(1.0), _125 * 1.25, vec3(clamp((Context.scale.x - 1.5) * 0.666666686534881591796875, 0.0, 1.0))), vec3(0.0), vec3(1.0)), vec3(0.4545454680919647216796875)), _85.w);
}

