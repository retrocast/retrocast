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
    highp vec2 _88 = (in_var_TEXCOORD1 - Context.src.xy) / Context.src.zw;
    highp vec2 _91 = Context.src.zw * Context.tex_size;
    highp vec2 _94 = ((_88 - vec2(0.5)) * vec2(0.75)) * 0.971449196338653564453125;
    highp float _96 = dot(_94, _94) + 2.25;
    highp vec2 _104 = (_94 * ((10.5 - sqrt(110.25 - (_96 * 33.0))) / (2.0 * _96))) * vec2(0.5);
    highp float _112 = abs(2.0 * acos(sqrt((dot(_104, _104) - 1.0) * (-4.0)) * 0.5));
    highp float _113 = isnan(9.9999997473787516355514526367188e-06) ? _112 : (isnan(_112) ? 9.9999997473787516355514526367188e-06 : max(_112, 9.9999997473787516355514526367188e-06));
    highp vec2 _119 = ((_104 * _113) / vec2(sin(_113 * 0.5))) * vec2(1.33333337306976318359375);
    highp vec2 _120 = _119 + vec2(0.5);
    highp vec2 _121 = vec2(0.5) - _119;
    bvec2 _391 = isnan(_120);
    bvec2 _392 = isnan(_121);
    highp vec2 _393 = min(_120, _121);
    highp vec2 _394 = vec2(_391.x ? _121.x : _393.x, _391.y ? _121.y : _393.y);
    highp vec2 _123 = vec2(_392.x ? _120.x : _394.x, _392.y ? _120.y : _394.y) * vec2(0.75);
    bvec2 _396 = isnan(_123);
    bvec2 _397 = isnan(vec2(0.02999999932944774627685546875));
    highp vec2 _398 = min(_123, vec2(0.02999999932944774627685546875));
    highp vec2 _399 = vec2(_396.x ? vec2(0.02999999932944774627685546875).x : _398.x, _396.y ? vec2(0.02999999932944774627685546875).y : _398.y);
    highp vec2 _125 = vec2(0.02999999932944774627685546875) - vec2(_397.x ? _123.x : _399.x, _397.y ? _123.y : _399.y);
    highp vec2 _132 = (_120 * _91) - vec2(0.5);
    highp vec2 _133 = fract(_132);
    highp vec2 _135 = floor(_132) + vec2(0.5);
    highp vec2 _136 = _135 / _91;
    highp vec2 _137 = vec2(1.0) / _91;
    highp float _138 = _133.x;
    highp vec4 _144 = abs(vec4(1.0 + _138, _138, 1.0 - _138, 2.0 - _138) * 3.1415927410125732421875);
    bvec4 _401 = isnan(_144);
    bvec4 _402 = isnan(vec4(9.9999997473787516355514526367188e-06));
    highp vec4 _403 = max(_144, vec4(9.9999997473787516355514526367188e-06));
    highp vec4 _404 = vec4(_401.x ? vec4(9.9999997473787516355514526367188e-06).x : _403.x, _401.y ? vec4(9.9999997473787516355514526367188e-06).y : _403.y, _401.z ? vec4(9.9999997473787516355514526367188e-06).z : _403.z, _401.w ? vec4(9.9999997473787516355514526367188e-06).w : _403.w);
    highp vec4 _145 = vec4(_402.x ? _144.x : _404.x, _402.y ? _144.y : _404.y, _402.z ? _144.z : _404.z, _402.w ? _144.w : _404.w);
    highp vec4 _152 = ((sin(_145) * 2.0) * sin(_145 * vec4(0.5))) / (_145 * _145);
    highp vec4 _155 = _152 / vec4(dot(_152, vec4(1.0)));
    highp float _156 = _137.x;
    highp float _157 = -_156;
    highp vec2 _161 = _91 - vec2(0.5);
    highp float _170 = _155.x;
    highp float _180 = _155.y;
    highp float _194 = _155.z;
    highp float _197 = 2.0 * _156;
    highp float _209 = _155.w;
    highp vec4 _212 = clamp((((pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(_157, 0.0)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _170) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp(_135, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _180)) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(_156, 0.0)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _194)) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(_197, 0.0)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _209), vec4(0.0), vec4(1.0));
    highp float _213 = _137.y;
    highp vec4 _264 = clamp((((pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(_157, _213)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _170) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(0.0, _213)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _180)) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + _137) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _194)) + (pow(texture(SPIRV_Cross_Combinedu_textureu_sampler, Context.src.xy + (clamp((_136 + vec2(_197, _213)) * _91, vec2(0.5), _161) / Context.tex_size)), vec4(2.400000095367431640625)) * _209), vec4(0.0), vec4(1.0));
    highp float _265 = _133.y;
    highp vec4 _268 = vec4(2.0) + (pow(_212, vec4(4.0)) * 2.0);
    highp vec4 _272 = inversesqrt(_268 * 0.5);
    highp vec4 _279 = vec4(0.60000002384185791015625) + (_268 * 0.20000000298023223876953125);
    highp vec4 _284 = vec4(2.0) + (pow(_264, vec4(4.0)) * 2.0);
    highp vec4 _288 = inversesqrt(_284 * 0.5);
    highp vec4 _295 = vec4(0.60000002384185791015625) + (_284 * 0.20000000298023223876953125);
    highp float _298 = fwidth(_132.y);
    highp float _300 = _265 + (0.3333333432674407958984375 * _298);
    highp float _322 = _300 - (0.666666686534881591796875 * _298);
    highp vec3 _349 = ((_212 * (vec4(0.3333333432674407958984375) * ((((exp(-pow(vec4(_265 * 3.3333332538604736328125) * _272, _268)) * 1.39999997615814208984375) / _279) + ((exp(-pow(vec4(_300 * 3.3333332538604736328125) * _272, _268)) * 1.39999997615814208984375) / _279)) + ((exp(-pow(vec4(abs(_322) * 3.3333332538604736328125) * _272, _268)) * 1.39999997615814208984375) / _279)))) + (_264 * (vec4(0.3333333432674407958984375) * ((((exp(-pow(vec4((1.0 - _265) * 3.3333332538604736328125) * _288, _284)) * 1.39999997615814208984375) / _295) + ((exp(-pow(vec4(abs(1.0 - _300) * 3.3333332538604736328125) * _288, _284)) * 1.39999997615814208984375) / _295)) + ((exp(-pow(vec4(abs(1.0 - _322) * 3.3333332538604736328125) * _288, _284)) * 1.39999997615814208984375) / _295))))).xyz;
    highp vec3 _350 = _349 * clamp((0.02999999932944774627685546875 - sqrt(dot(_125, _125))) * 1000.0, 0.0, 1.0);
    highp vec2 _354 = (_88 * _91) * Context.scale;
    highp float _355 = _354.x;
    bvec3 _359 = bvec3(floor(_355 - 2.0 * trunc(_355 / 2.0)) > 0.5);
    highp float _365 = Context.scale.x * Context.scale.y;
    highp vec3 _368 = _350 * 0.699999988079071044921875;
    highp float _369 = 0.007843137718737125396728515625 * _365;
    highp vec3 _375 = mix(_368, (_350 * (_369 * mix(0.699999988079071044921875, 1.0, 127.5 / _365))) - (_368 * (_369 - 1.0)), vec3(_359.x ? vec3(0.0, 1.0, 0.0).x : vec3(1.0, 0.0, 1.0).x, _359.y ? vec3(0.0, 1.0, 0.0).y : vec3(1.0, 0.0, 1.0).y, _359.z ? vec3(0.0, 1.0, 0.0).z : vec3(1.0, 0.0, 1.0).z));
    bvec3 _406 = isnan(_375);
    bvec3 _407 = isnan(vec3(0.0));
    highp vec3 _408 = max(_375, vec3(0.0));
    highp vec3 _409 = vec3(_406.x ? vec3(0.0).x : _408.x, _406.y ? vec3(0.0).y : _408.y, _406.z ? vec3(0.0).z : _408.z);
    out_var_SV_Target = vec4(pow(vec3(_407.x ? _375.x : _409.x, _407.y ? _375.y : _409.y, _407.z ? _375.z : _409.z), vec3(0.454545438289642333984375)), 1.0) * in_var_TEXCOORD0;
}

