$input v_row0, v_row1, v_row2, v_base

#include <bgfx_shader.sh>

// PC enhancement (GsPath1Backend::ShadowFade, shadow_distance_fade): the strength one prism gives the receiver
// under this pixel, as alpha (the target keeps the MAX). u is the receiver's distance below the caster over the
// chain's fade length; the strength steps by 1/16 where 1 - smoothstep(0, 1, u) crosses the middle of each step.
// shadow_soft: red is 1 - the penumbra's half-width there over the cap, so the MAX keeps the nearest caster's.
SAMPLER2D(s_fadeDepth, 0);
uniform vec4 u_fadePix;    // GS x less XYOFFSET = fragment x * x + y, GS y less XYOFFSET = fragment y * z + w
uniform vec4 u_fadeDepth;  // the host projection's p10, p11, p14, p15
uniform vec4 u_fadeW;      // homogeneous w = view depth * x + y; NDC z = depth texel * z + w
uniform vec4 u_fadeStep;   // x: alpha per step, y: alpha of the floor, z: the side tolerance
uniform vec4 u_fadeSoft;   // x: tan(half the light's size) * host pixels per GS pixel, y: 1 / the cap in host pixels

void main()
{
    vec2 fc = gl_FragCoord.xy;
    float ndc = texture2D(s_fadeDepth, fc * u_viewTexel.xy).x * u_fadeW.z + u_fadeW.w;
    float d = (u_fadeDepth.z - ndc * u_fadeDepth.w) / (ndc * u_fadeDepth.y - u_fadeDepth.x);
    float w = u_fadeW.x * d + u_fadeW.y;
    if (!(d > 0.0) || !(w > 0.0))
        discard;
    vec3 q = vec3((fc.x * u_fadePix.x + u_fadePix.y) * w, (fc.y * u_fadePix.z + u_fadePix.w) * w, w) -
             vec3(v_row0.w, v_row1.w, v_row2.w);
    float a = dot(v_row0.xyz, q);
    float b = dot(v_row1.xyz, q);
    float u = dot(v_row2.xyz, q);
    float e = u_fadeStep.z;
    if (a < -e || b < -e || a + b > 1.0 + e || u < 0.0 || u > v_base.x)
        discard;
    float steps = 16.0 - clamp(ceil(16.0 * smoothstep(0.0, 1.0, u) - 0.5), 0.0, 16.0);
    float r = u_fadeSoft.x * u * v_base.y / w;
    gl_FragColor = vec4(1.0 - clamp(r * u_fadeSoft.y, 0.0, 1.0), 0.0, 0.0, steps * u_fadeStep.x + u_fadeStep.y);
}
