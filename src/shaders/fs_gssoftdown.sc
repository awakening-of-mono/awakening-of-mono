$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_soft): the prism pass's target reduced to 1/F its size. Each
// texel: red the mean strength of its F x F pixels, green the strength-weighted mean penumbra half-width over
// the cap, blue and alpha the depth as 16 bits of log2 w (0: none), the strength-weighted mean where there is
// shadow, else the nearest.
SAMPLER2D(s_texColor, 0);   // red: 1 - the half-width over the cap, alpha: the strength
SAMPLER2D(s_fadeDepth, 1);  // the scene's depth, as the prism pass read it
uniform vec4 u_fadeDepth;   // the host projection's p10, p11, p14, p15
uniform vec4 u_fadeW;       // homogeneous w = view depth * x + y; NDC z = depth texel * z + w
uniform vec4 u_softPass;    // x: F

void main()
{
    float F = u_softPass.x;
    vec2 base = floor(gl_FragCoord.xy);
    float sumS = 0.0, sumR = 0.0, sumDS = 0.0, sumD = 0.0, nearest = 1e30;
    for (int j = 0; j < 8; ++j) {
        for (int i = 0; i < 8; ++i) {
            if (float(i) < F && float(j) < F) {
                vec2 uv = (base + (vec2(float(i), float(j)) + 0.5) / F) * u_viewTexel.xy;
                vec4 c = texture2DLod(s_texColor, uv, 0.0);
                float ndc = texture2DLod(s_fadeDepth, uv, 0.0).x * u_fadeW.z + u_fadeW.w;
                float d = (u_fadeDepth.z - ndc * u_fadeDepth.w) / (ndc * u_fadeDepth.y - u_fadeDepth.x);
                float w = u_fadeW.x * d + u_fadeW.y;
                sumS += c.a;
                sumR += c.a * (1.0 - c.r);
                if (d > 0.0 && w > 0.0) {
                    float lw = log2(w);
                    sumDS += c.a;
                    sumD += c.a * lw;
                    nearest = min(nearest, lw);
                }
            }
        }
    }
    float s = sumS / (F * F);
    float r = sumS > 0.0 ? sumR / sumS : 0.0;
    float code = 0.0;
    if (nearest < 1e29) {
        float lw = sumDS > 0.0 ? sumD / sumDS : nearest;
        code = 1.0 + floor(clamp((lw + 8.0) / 32.0, 0.0, 1.0) * 65534.0 + 0.5);
    }
    float hi = floor(code / 256.0);
    gl_FragColor = vec4(s, r, hi / 255.0, (code - hi * 256.0) / 255.0);
}
