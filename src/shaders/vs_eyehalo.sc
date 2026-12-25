$input a_position, a_texcoord0
$output v_texcoord0

#include <bgfx_shader.sh>

// Eye glow test variants: a camera-facing card around an eye's centre (a_position), a_texcoord0 its corner in
// -1..1. u_eyeHalo.x = half size and .y = how far the card is pulled towards the camera, in view units.
uniform vec4 u_eyeHalo;

void main()
{
    vec4 vp = mul(u_modelView, vec4(a_position, 1.0));
    float d = length(vp.xyz);
    vp.xyz -= vp.xyz * min(u_eyeHalo.y, d * 0.9) / max(d, 1e-4);
    vp.xy += a_texcoord0 * u_eyeHalo.x;
    gl_Position = mul(u_proj, vp);
    v_texcoord0 = a_texcoord0;
}
