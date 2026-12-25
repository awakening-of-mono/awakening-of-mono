$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_soft): the penumbra back at full size, as alpha. The 4
// low-resolution texels around the pixel are weighted by distance and by depth; where the half-width (the
// pixel's own inside a volume, else the spread one) is under a pixel the hard strength is kept, from F pixels
// on the soft one.
SAMPLER2D(s_texColor, 0);   // the prism pass's target: red 1 - the half-width over the cap, alpha the strength
SAMPLER2D(s_fadeDepth, 1);  // the scene's depth, as the prism pass read it
SAMPLER2D(s_softLo, 2);     // fs_gssoftblur's result
uniform vec4 u_fadeDepth;   // the host projection's p10, p11, p14, p15
uniform vec4 u_fadeW;       // homogeneous w = view depth * x + y; NDC z = depth texel * z + w
uniform vec4 u_softPass;    // x: F, y: the cap in pixels, zw: the low-resolution size in texels

float softDepth(vec2 ba)
{
    return floor(ba.x * 255.0 + 0.5) * 256.0 + floor(ba.y * 255.0 + 0.5);
}

void main()
{
    vec2 uv = gl_FragCoord.xy * u_viewTexel.xy;
    vec4 hard = texture2DLod(s_texColor, uv, 0.0);
    float ndc = texture2DLod(s_fadeDepth, uv, 0.0).x * u_fadeW.z + u_fadeW.w;
    float d = (u_fadeDepth.z - ndc * u_fadeDepth.w) / (ndc * u_fadeDepth.y - u_fadeDepth.x);
    float w = u_fadeW.x * d + u_fadeW.y;
    float code = d > 0.0 && w > 0.0 ? 1.0 + floor(clamp((log2(w) + 8.0) / 32.0, 0.0, 1.0) * 65534.0 + 0.5) : 0.0;
    vec2 p = uv * u_softPass.zw - 0.5;
    vec2 b = floor(p);
    vec2 f = p - b;
    float sumW = 0.0, sumS = 0.0, sumR = 0.0;
    for (int j = 0; j < 2; ++j) {
        for (int i = 0; i < 2; ++i) {
            vec2 o = vec2(float(i), float(j));
            vec4 c = texture2DLod(s_softLo, (b + o + 0.5) / u_softPass.zw, 0.0);
            vec2 wb = mix(1.0 - f, f, o);
            float dc = softDepth(c.zw);
            float sim = code > 0.5 && dc > 0.5 ? clamp(2.0 - abs(dc - code) / (0.1 * 65534.0 / 32.0), 0.0, 1.0) : 0.0;
            float ww = wb.x * wb.y * sim;
            sumW += ww;
            sumS += ww * c.r;
            sumR += ww * c.g;
        }
    }
    float own = hard.a > 0.0 ? 1.0 - hard.r : 0.0;
    float soft = sumW > 1e-3 ? sumS / sumW : hard.a;
    float spread = sumW > 1e-3 ? sumR / sumW : own;
    float r = (hard.a > 0.0 ? own : spread) * u_softPass.y;
    gl_FragColor = vec4(0.0, 0.0, 0.0, mix(hard.a, soft, smoothstep(0.5, max(u_softPass.x, 1.0), r)));
}
