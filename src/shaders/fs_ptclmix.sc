$input v_texcoord0

#include <bgfx_shader.sh>
#include "ptcl_targets.sh"

// PC enhancement (particle_resolution = half, with fog_order_crossfade): the particle buffers of a fading layer's
// orders mixed by their shares into one, at the buffers' size. A buffer holds the picture as d T + K, which is
// linear in (K, T), so the mix is the shares' sum of each; an order that drew no card is K 0, T 1.
SAMPLER2D(s_ptclK0, 0);
SAMPLER2D(s_ptclT0, 1);
SAMPLER2D(s_ptclK1, 2);
SAMPLER2D(s_ptclT1, 3);
SAMPLER2D(s_ptclK2, 4);
SAMPLER2D(s_ptclT2, 5);
SAMPLER2D(s_ptclK3, 6);
SAMPLER2D(s_ptclT3, 7);
SAMPLER2D(s_ptclK4, 8);
SAMPLER2D(s_ptclT4, 9);
uniform vec4 u_ptclMixA;  // the shares of buffers 0..3
uniform vec4 u_ptclMixB;  // x: the share of buffer 4; y: the shares of the orders that drew no card

void main()
{
    vec4 k = texture2DLod(s_ptclK0, v_texcoord0, 0.0) * u_ptclMixA.x;
    float t = texture2DLod(s_ptclT0, v_texcoord0, 0.0).x * u_ptclMixA.x + u_ptclMixB.y;
    if (u_ptclMixA.y > 0.0) {
        k += texture2DLod(s_ptclK1, v_texcoord0, 0.0) * u_ptclMixA.y;
        t += texture2DLod(s_ptclT1, v_texcoord0, 0.0).x * u_ptclMixA.y;
    }
    if (u_ptclMixA.z > 0.0) {
        k += texture2DLod(s_ptclK2, v_texcoord0, 0.0) * u_ptclMixA.z;
        t += texture2DLod(s_ptclT2, v_texcoord0, 0.0).x * u_ptclMixA.z;
    }
    if (u_ptclMixA.w > 0.0) {
        k += texture2DLod(s_ptclK3, v_texcoord0, 0.0) * u_ptclMixA.w;
        t += texture2DLod(s_ptclT3, v_texcoord0, 0.0).x * u_ptclMixA.w;
    }
    if (u_ptclMixB.x > 0.0) {
        k += texture2DLod(s_ptclK4, v_texcoord0, 0.0) * u_ptclMixB.x;
        t += texture2DLod(s_ptclT4, v_texcoord0, 0.0).x * u_ptclMixB.x;
    }
    gl_FragData[0] = k;
    gl_FragData[1] = vec4(t, 0.0, 0.0, 0.0);
}
