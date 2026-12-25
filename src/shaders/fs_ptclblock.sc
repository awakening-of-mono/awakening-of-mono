$input v_texcoord0

#include <bgfx_shader.sh>
#include "ptcl_targets.sh"

// PC enhancement (particle_resolution = half, fog_order_crossfade, AOM_PTCL_BLOCKS=1): a fading layer drawn once.
// Each block of geodisps that every order shown draws together, in the same order, has a buffer of its own: the
// block leaves d T_b + K_b. An order leaves d T + K, T the blocks' T multiplied (the same for every order) and K the
// blocks taken in that order, K = K T_b + K_b; the orders are mixed by their shares, as fs_ptclmix mixes them.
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
SAMPLER2D(s_ptclK5, 10);
SAMPLER2D(s_ptclT5, 11);
SAMPLER2D(s_ptclK6, 12);
SAMPLER2D(s_ptclT6, 13);
// x of [7 o + s]: the block order o draws s-th, -1 after its last.
uniform vec4 u_ptclBlkSeq[35];
// [0].xyzw, [1].x: the orders' shares; [1].y: the orders.
uniform vec4 u_ptclBlkShare[2];
// [0].xyzw, [1].xyz: 1 for a block that drew a card, 0 for one that did not (K 0, T 1).
uniform vec4 u_ptclBlkUsed[2];

void main()
{
    vec4 k[7];
    float t[7];
    k[0] = texture2DLod(s_ptclK0, v_texcoord0, 0.0) * u_ptclBlkUsed[0].x;
    t[0] = mix(1.0, texture2DLod(s_ptclT0, v_texcoord0, 0.0).x, u_ptclBlkUsed[0].x);
    k[1] = texture2DLod(s_ptclK1, v_texcoord0, 0.0) * u_ptclBlkUsed[0].y;
    t[1] = mix(1.0, texture2DLod(s_ptclT1, v_texcoord0, 0.0).x, u_ptclBlkUsed[0].y);
    k[2] = texture2DLod(s_ptclK2, v_texcoord0, 0.0) * u_ptclBlkUsed[0].z;
    t[2] = mix(1.0, texture2DLod(s_ptclT2, v_texcoord0, 0.0).x, u_ptclBlkUsed[0].z);
    k[3] = texture2DLod(s_ptclK3, v_texcoord0, 0.0) * u_ptclBlkUsed[0].w;
    t[3] = mix(1.0, texture2DLod(s_ptclT3, v_texcoord0, 0.0).x, u_ptclBlkUsed[0].w);
    k[4] = texture2DLod(s_ptclK4, v_texcoord0, 0.0) * u_ptclBlkUsed[1].x;
    t[4] = mix(1.0, texture2DLod(s_ptclT4, v_texcoord0, 0.0).x, u_ptclBlkUsed[1].x);
    k[5] = texture2DLod(s_ptclK5, v_texcoord0, 0.0) * u_ptclBlkUsed[1].y;
    t[5] = mix(1.0, texture2DLod(s_ptclT5, v_texcoord0, 0.0).x, u_ptclBlkUsed[1].y);
    k[6] = texture2DLod(s_ptclK6, v_texcoord0, 0.0) * u_ptclBlkUsed[1].z;
    t[6] = mix(1.0, texture2DLod(s_ptclT6, v_texcoord0, 0.0).x, u_ptclBlkUsed[1].z);
    float share[5];
    share[0] = u_ptclBlkShare[0].x;
    share[1] = u_ptclBlkShare[0].y;
    share[2] = u_ptclBlkShare[0].z;
    share[3] = u_ptclBlkShare[0].w;
    share[4] = u_ptclBlkShare[1].x;
    vec4 sum = vec4_splat(0.0);
    for (int o = 0; o < 5; ++o) {
        if (float(o) >= u_ptclBlkShare[1].y)
            break;
        vec4 ko = vec4_splat(0.0);
        for (int s = 0; s < 7; ++s) {
            float b = u_ptclBlkSeq[7 * o + s].x;
            if (b < 0.0)
                break;
            int i = int(b + 0.5);
            ko = ko * t[i] + k[i];
        }
        sum += ko * share[o];
    }
    gl_FragData[0] = sum;
    gl_FragData[1] = vec4(t[0] * t[1] * t[2] * t[3] * t[4] * t[5] * t[6], 0.0, 0.0, 0.0);
}
