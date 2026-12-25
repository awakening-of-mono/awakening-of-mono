$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// Host enhancement of shadowDraw's mask blur (GsPath1Backend::smoothShadows), at the host scale.
// Output is the frame-buffer encoding fs_gstex writes: RGB 0, alpha A / 128.
SAMPLER2D(s_texColor, 0);
uniform vec4 u_ssMode;      // x 0 = coverage of the count, 1 = one separable kernel pass;
                            // y TEXA.TA0 (mode 0); zw the source size in host texels
uniform vec4 u_ssStep;      // xy uv per tap, z taps (odd, centred on the pixel)
uniform vec4 u_ssWeight[128];

void main()
{
    if (u_ssMode.x < 0.5) {
        // The count's AEM alpha (TA0 where any channel is set, else 0) averaged over this pixel's
        // footprint in the count, then MODULATE by the vertex alpha as the GS does.
        vec2 p = v_texcoord0 * u_ssMode.zw;
        vec2 f = abs(vec2(dFdx(p.x), dFdy(p.y)));
        vec2 a = p - 0.5 * f;
        vec2 b = p + 0.5 * f;
        vec2 t0 = floor(a);
        float sum = 0.0;
        float wsum = 0.0;
        for (int j = 0; j < 4; ++j) {
            float ty = t0.y + float(j);
            float wy = clamp(min(ty + 1.0, b.y) - max(ty, a.y), 0.0, 1.0);
            for (int i = 0; i < 4; ++i) {
                float tx = t0.x + float(i);
                float wx = clamp(min(tx + 1.0, b.x) - max(tx, a.x), 0.0, 1.0);
                vec3 c = texture2D(s_texColor, (vec2(tx, ty) + 0.5) / u_ssMode.zw).rgb;
                float covered = (c.r + c.g + c.b) > 0.5 / 255.0 ? 1.0 : 0.0;
                sum += wx * wy * covered;
                wsum += wx * wy;
            }
        }
        float ta = u_ssMode.y * (wsum > 0.0 ? sum / wsum : 0.0);
        float as = min(ta * floor(v_color0.a * 255.0 + 0.5) / 128.0, 255.0);
        gl_FragColor = vec4(0.0, 0.0, 0.0, as / 128.0);
    } else {
        float mid = (u_ssStep.z - 1.0) * 0.5;
        float acc = 0.0;
        for (int i = 0; i < 128; ++i) {
            if (float(i) >= u_ssStep.z) break;
            vec2 uv = v_texcoord0 + (float(i) - mid) * u_ssStep.xy;
            acc += u_ssWeight[i].x * texture2D(s_texColor, uv).a;
        }
        gl_FragColor = vec4(0.0, 0.0, 0.0, acc);
    }
}
