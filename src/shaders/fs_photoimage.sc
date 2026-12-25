$input v_texcoord0

#include <bgfx_shader.sh>

// Photo mode's image pass (kernel/render/photo_image_backend.cpp) over a copy of the display, all in texture
// space: the roll turns where each output pixel reads, then the depth of field, the colour controls, the filter, the
// vignette and the grain, and the crop bars last. Every term is a no-op at its neutral value.
SAMPLER2D(s_photoSrc, 0);
SAMPLER2D(s_photoDepth, 1);  // the display's depth: host NDC of the game's view depth
uniform vec4 u_piColour;   // x = exposure gain (2^EV), y = contrast, z = saturation, w = filter (0 none .. 5 cold)
uniform vec4 u_piBalance;  // x = temperature, y = tint (-1..1), z = vignette, w = grain (0..1)
uniform vec4 u_piRoll;     // x = cos, y = sin (texture space), z = 1 / zoom, w = grain seed
uniform vec4 u_piSize;     // x, y = display size in pixels, z, w = 1 / size
uniform vec4 u_piCrop;     // the crop in texture coordinates: x0, y0, x1, y1
uniform vec4 u_piDof;      // x = 1: depth of field, y = CoC radius in pixels per unit of |1/s - 1/d|, z = 1/s, w = cap
uniform vec4 u_piProj;     // the host projection's p10, p11, p14, p15
uniform vec4 u_piNdc;      // NDC z = x * depth texel + y

// 1 / view depth at `uv`; 0 for the sky and the far plane.
float piInvDepth(vec2 uv)
{
    float ndc = texture2DLod(s_photoDepth, uv, 0.0).x * u_piNdc.x + u_piNdc.y;
    return max((ndc * u_piProj.y - u_piProj.x) / (u_piProj.z - ndc * u_piProj.w), 0.0);
}

float piCoc(float invD)
{
    return min(u_piDof.y * abs(invD - u_piDof.z), u_piDof.w);
}

// Scatter as gather: a sample counts where its own circle of confusion reaches this pixel, weighted by the share of
// its light that lands here (1 / its area). A sample behind this pixel spreads no wider than this pixel's own blur, so
// a blurred background never covers a sharp foreground; a blurred foreground spills over what lies behind it. The
// dense taps cover this pixel's own blur; the sparse taps beyond it, out to the cap, take only nearer samples.
#define PI_DOF_TAPS 48
#define PI_DOF_SPILL 24
void piDofTap(vec2 uv, float r, float a, float area, float id0, float r0, bool nearOnly, inout vec3 acc,
              inout float wsum)
{
    vec2 s = uv + vec2(cos(a), sin(a)) * r * u_piSize.zw;
    float ids = piInvDepth(s);
    float rs = piCoc(ids);
    if (ids < id0)
        rs = nearOnly ? 0.0 : min(rs, r0);
    float w = clamp(rs - r + 1.0, 0.0, 1.0) * area * r / max(rs * rs, 0.25);
    acc += texture2DLod(s_photoSrc, s, 0.0).rgb * w;
    wsum += w;
}

vec3 piDof(vec2 uv, vec3 c0)
{
    float id0 = piInvDepth(uv);
    float r0 = max(piCoc(id0), 0.5);
    vec3 acc = c0 / (r0 * r0);
    float wsum = 1.0 / (r0 * r0);
    float r1 = min(r0 + 1.0, u_piDof.w);
    float area = 6.2831853 * r1 / float(PI_DOF_TAPS);
    for (int i = 0; i < PI_DOF_TAPS; ++i)
        piDofTap(uv, r1 * (float(i) + 0.5) / float(PI_DOF_TAPS), float(i) * 2.39996323, area, id0, r0, false, acc,
                 wsum);
    if (r1 < u_piDof.w) {
        float span = u_piDof.w - r1;
        float area2 = 6.2831853 * span / float(PI_DOF_SPILL);
        for (int j = 0; j < PI_DOF_SPILL; ++j)
            piDofTap(uv, r1 + span * (float(j) + 0.5) / float(PI_DOF_SPILL), float(j) * 2.39996323 + 1.3, area2,
                     id0, r0, true, acc, wsum);
    }
    return acc / wsum;
}

float piLuma(vec3 c)
{
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

vec3 piFilter(vec3 c, float f)
{
    if (f < 0.5)
        return c;
    if (f < 1.5)
        return vec3_splat(piLuma(c));
    if (f < 2.5)
        return vec3(dot(c, vec3(0.393, 0.769, 0.189)), dot(c, vec3(0.349, 0.686, 0.168)),
                    dot(c, vec3(0.272, 0.534, 0.131)));
    if (f < 3.5) {
        vec3 k = clamp((c - 0.5) * 1.5 + 0.5, 0.0, 1.0);
        return mix(vec3_splat(piLuma(k)), k, 1.15);
    }
    if (f < 4.5)
        return c * vec3(1.10, 1.02, 0.86);
    return c * vec3(0.88, 0.98, 1.12);
}

float piHash(vec2 p)
{
    vec3 q = fract(vec3(p.x, p.y, p.x) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

void main()
{
    vec2 pix = v_texcoord0 * u_piSize.xy;
    vec2 p = pix - 0.5 * u_piSize.xy;
    vec2 q = vec2(u_piRoll.x * p.x + u_piRoll.y * p.y, -u_piRoll.y * p.x + u_piRoll.x * p.y) * u_piRoll.z;
    vec2 uv = (q + 0.5 * u_piSize.xy) * u_piSize.zw;
    vec4 t = texture2DLod(s_photoSrc, uv, 0.0);
    vec3 c = t.rgb;
    if (u_piDof.x > 0.0)
        c = piDof(uv, c);
    if (u_piColour.x != 1.0)
        c = pow(pow(max(c, 0.0), vec3_splat(2.2)) * u_piColour.x, vec3_splat(1.0 / 2.2));
    c = (c - 0.5) * u_piColour.y + 0.5;
    c = mix(vec3_splat(piLuma(c)), c, u_piColour.z);
    float temp = u_piBalance.x, tint = u_piBalance.y;
    c *= vec3(1.0 + 0.15 * temp + 0.05 * tint, 1.0 - 0.10 * tint, 1.0 - 0.15 * temp + 0.05 * tint);
    c = clamp(c, 0.0, 1.0);
    c = clamp(piFilter(c, u_piColour.w), 0.0, 1.0);
    vec2 lo = u_piCrop.xy * u_piSize.xy, hi = u_piCrop.zw * u_piSize.xy;
    if (u_piBalance.z > 0.0) {
        vec2 v = (pix - 0.5 * (lo + hi)) / max(0.5 * (hi - lo), vec2_splat(1.0));
        float r2 = 0.5 * dot(v, v);
        c *= 1.0 - u_piBalance.z * 0.85 * smoothstep(0.1, 1.0, r2);
    }
    if (u_piBalance.w > 0.0) {
        vec2 cell = floor(pix) + u_piRoll.w;
        float g = piHash(cell) + piHash(cell + vec2(57.0, 113.0)) - 1.0;
        c = clamp(c + g * u_piBalance.w * 0.16, 0.0, 1.0);
    }
    if (pix.x < lo.x || pix.y < lo.y || pix.x >= hi.x || pix.y >= hi.y)
        c = vec3_splat(0.0);
    gl_FragColor = vec4(c, t.a);
}
