$input v_texcoord0

#include <bgfx_shader.sh>

// Eye glow test variants: one axis of a 9-tap Gaussian (five bilinear taps) over the eye mask.
SAMPLER2D(s_blitTex, 0);
uniform vec4 u_blitColor;  // rgb = gain
uniform vec4 u_eyeBlur;    // xy = one texel along the blur axis, in UV

void main()
{
    vec2 o1 = u_eyeBlur.xy * 1.3846153846;
    vec2 o2 = u_eyeBlur.xy * 3.2307692308;
    vec3 s = texture2D(s_blitTex, v_texcoord0).rgb * 0.2270270270;
    s += (texture2D(s_blitTex, v_texcoord0 + o1).rgb + texture2D(s_blitTex, v_texcoord0 - o1).rgb) * 0.3162162162;
    s += (texture2D(s_blitTex, v_texcoord0 + o2).rgb + texture2D(s_blitTex, v_texcoord0 - o2).rgb) * 0.0702702703;
    gl_FragColor = vec4(s * u_blitColor.rgb, 1.0);
}
