$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

// Host GS: a target that shares the display's Z buffer (ZBUF ZBP) takes the display's depth
// before its first Z-tested primitive of the frame. s_texColor is the display depth texture.
SAMPLER2D(s_texColor, 0);

// far_tint (GsVramBackend::FarMark): x 1 = on, y 1 / cell size, zw the grid origin.
uniform vec4 u_farMark;
// The PS2's streamed cells: grid x in [x, y), z in [z, w).
uniform vec4 u_farMarkRing;
// x: NDC y = x * (1 - 2 v); y 1: NDC depth = 2 d - 1.
uniform vec4 u_farMarkNdc;
uniform mat4 u_farMarkInv;

void main()
{
    gl_FragColor = vec4_splat(0.0);
    float d = texture2D(s_texColor, v_texcoord0).x;
    if (u_farMark.x > 0.5 && d < 1.0) {
        vec4 ndc = vec4(v_texcoord0.x * 2.0 - 1.0, u_farMarkNdc.x * (2.0 * v_texcoord0.y - 1.0),
                        u_farMarkNdc.y > 0.5 ? d * 2.0 - 1.0 : d, 1.0);
        vec4 w = mul(u_farMarkInv, ndc);
        vec2 g = (-w.xz / w.w - u_farMark.zw) * u_farMark.y;
        float past = max(max(u_farMarkRing.x - g.x, g.x - u_farMarkRing.y),
                         max(u_farMarkRing.z - g.y, g.y - u_farMarkRing.w));
        // Over the one cell past the reach, an ordered share of the pixels; the glare blurs them.
        float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
        if (n < clamp(past, 0.0, 1.0))
            d = 1.0;
    }
    gl_FragDepth = d;
}
