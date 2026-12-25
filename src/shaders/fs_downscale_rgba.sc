$input v_texcoord0

#include <bgfx_shader.sh>

// A GS target copied smaller (effects_scale), alpha included: four bilinear taps spread over each
// output pixel's footprint, so a 2-4x reduction averages the texels it covers instead of skipping
// them. s_blitTex is sampled bilinear.
SAMPLER2D(s_blitTex, 0);
uniform vec4 u_downscale;  // xy = source size in texels, zw = source texels per output pixel (1..4)

void main()
{
    vec2 d = u_downscale.zw * 0.25 / u_downscale.xy;
    vec4 sum = texture2DLod(s_blitTex, v_texcoord0 + vec2(-d.x, -d.y), 0.0);
    sum += texture2DLod(s_blitTex, v_texcoord0 + vec2(d.x, -d.y), 0.0);
    sum += texture2DLod(s_blitTex, v_texcoord0 + vec2(-d.x, d.y), 0.0);
    sum += texture2DLod(s_blitTex, v_texcoord0 + vec2(d.x, d.y), 0.0);
    gl_FragColor = sum * 0.25;
}
