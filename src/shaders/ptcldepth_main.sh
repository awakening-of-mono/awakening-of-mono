// fs_ptcldepth and fs_ptcldepth_z (PTCLDEPTH_Z: target 0's value also written as the depth, a little farther, for the
// particle buffer's hardware depth test; GsVramBackend::ptclEarlyZ).
// PC enhancement (particle_resolution = half): the scene depth reduced for the particle buffer. Target 0: each texel
// the nearest of the 2 x 2 display depth texels it covers, so a card is never drawn over a nearer edge. Target 1
// (absent on OpenGL ES with depth fetch): the four of them, for fs_ptclcomp's depth-aware upsample, which then
// draws in the display's own frame buffer without sampling its depth.
SAMPLER2D(s_blitTex, 0);
uniform vec4 u_ptclSize;  // xy = half a display depth texel: the offset of a tap

#include "ptcl_targets.sh"

void main()
{
    vec2 d = u_ptclSize.xy;
    float a = texture2DLod(s_blitTex, v_texcoord0 + vec2(-d.x, -d.y), 0.0).x;
    float b = texture2DLod(s_blitTex, v_texcoord0 + vec2(d.x, -d.y), 0.0).x;
    float c = texture2DLod(s_blitTex, v_texcoord0 + vec2(-d.x, d.y), 0.0).x;
    float e = texture2DLod(s_blitTex, v_texcoord0 + vec2(d.x, d.y), 0.0).x;
    gl_FragData[0] = vec4_splat(min(min(a, b), min(c, e)));
    gl_FragData[1] = vec4(a, b, c, e);
#if PTCLDEPTH_Z
    gl_FragDepth = min(min(min(a, b), min(c, e)) + 1.0e-6, 1.0);
#endif
}
