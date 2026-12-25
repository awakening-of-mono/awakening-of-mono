$input v_texcoord0

#include <bgfx_shader.sh>

// Area (box) filter for a display drawn larger than its window rectangle: each window pixel
// averages the source texels its footprint covers, weighted by the covered area, so any ratio
// from 1 to 4 per axis is filtered without skipped texels. At exactly 2 it is the 2x2 box.
// s_blitTex is point-sampled at texel centres.
SAMPLER2D(s_blitTex, 0);
uniform vec4 u_blitColor;  // rgb = modulate, a = output alpha
uniform vec4 u_downscale;  // xy = source size in texels, zw = source texels per window pixel (1..4)

void main()
{
    vec2 size = u_downscale.xy;
    vec2 p = v_texcoord0 * size;
    vec2 lo = p - u_downscale.zw * 0.5;
    vec2 hi = p + u_downscale.zw * 0.5;
    vec2 base = floor(lo);
    vec3 sum = vec3(0.0, 0.0, 0.0);
    float wsum = 0.0;
    for (int j = 0; j < 5; ++j)
    {
        for (int i = 0; i < 5; ++i)
        {
            vec2 t = base + vec2(float(i), float(j));
            vec2 w = clamp(min(hi, t + 1.0) - max(lo, t), 0.0, 1.0);
            float wt = w.x * w.y;
            vec2 c = clamp(t + 0.5, vec2(0.5, 0.5), size - 0.5);
            sum += wt * texture2DLod(s_blitTex, c / size, 0.0).rgb;
            wsum += wt;
        }
    }
    gl_FragColor = vec4(sum / max(wsum, 1e-6) * u_blitColor.rgb, u_blitColor.a);
}
