$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_soft): one axis of the penumbra, on fs_gssoftdown's
// texels. A scatter written as a gather: each tap spreads its strength over its OWN half-width r with weights
// S(k + 1/2) - S(k - 1/2), S = smoothstep(-r, r, .), which sum to 1, so the penumbra outside a hard edge comes
// from the taps inside it. A tap at another depth is left out. Green out: the strength-weighted mean half-width
// of the taps that reached this texel, for the other axis.
SAMPLER2D(s_texColor, 0);
uniform vec4 u_softPass;  // xy: one texel along the axis, in uv; z: the cap in texels (at most 15)

float softDepth(vec2 ba)
{
    return floor(ba.x * 255.0 + 0.5) * 256.0 + floor(ba.y * 255.0 + 0.5);
}

void main()
{
    vec2 uv = gl_FragCoord.xy * u_viewTexel.xy;
    vec4 c0 = texture2DLod(s_texColor, uv, 0.0);
    float d0 = softDepth(c0.zw);
    float sumS = 0.0, sumR = 0.0;
    if (d0 > 0.5) {
        for (int k = -15; k <= 15; ++k) {
            float x = float(k);
            vec4 c = texture2DLod(s_texColor, uv + x * u_softPass.xy, 0.0);
            float r = max(c.g * u_softPass.z, 0.5);
            float wk = smoothstep(-r, r, x + 0.5) - smoothstep(-r, r, x - 0.5);
            float d = softDepth(c.zw);
            // log2 w apart, in 65534ths of 32 stops: 0.05 + 0.05 per texel stops allowed, falling off to twice that.
            float tol = (0.05 + 0.05 * abs(x)) * (65534.0 / 32.0);
            float sim = d > 0.5 ? clamp(2.0 - abs(d - d0) / tol, 0.0, 1.0) : 0.0;
            float sw = c.r * wk * sim;
            sumS += sw;
            sumR += sw * c.g;
        }
    }
    gl_FragColor = vec4(sumS, sumS > 0.0 ? sumR / sumS : 0.0, c0.z, c0.w);
}
