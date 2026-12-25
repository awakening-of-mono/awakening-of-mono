// fs_ptclhalf and fs_ptclhalf_lean (PTCLHALF_LEAN: u_gsLod.x, u_gsAtest.x and u_gsClip.x are 0, as on every card;
// FogBackend::nextDrawLean).
// PC enhancement (particle_resolution = half): fs_textured for a particle card drawn into the reduced
// particle buffer (GsVramBackend::particleView). Target 0 takes the card's colour under the card's own
// blend; target 1 (red) takes 0 under the same blend, so it ends as the share of the picture behind the
// cards that they leave. The composite (fs_ptclcomp) draws picture * target 1 + target 0.
// s_sceneDepth is the reduced copy of the scene depth (fs_ptcldepth); the uniforms are fs_textured's.
SAMPLER2D(s_texColor, 0);

uniform vec4 u_fogColor;
uniform vec4 u_fogParams;
uniform vec4 u_gsLod;
uniform vec4 u_gsAtest;
uniform vec4 u_gsClip;
uniform vec4 u_softParams;
uniform vec4 u_softProj;
uniform vec4 u_gsAmpT;
SAMPLER2D(s_sceneDepth, 1);
// x 1: the card is Z-tested (LEQUAL) against s_sceneDepth.
uniform vec4 u_ptclZ;

bool gsAlphaTest(float a, float atst, float aref)
{
    if (atst < 0.5) return false;
    if (atst < 1.5) return true;
    if (atst < 2.5) return a < aref;
    if (atst < 3.5) return a <= aref;
    if (atst < 4.5) return a == aref;
    if (atst < 5.5) return a >= aref;
    if (atst < 6.5) return a > aref;
    return a != aref;
}

#include "ptcl_targets.sh"

void main()
{
#if !PTCLHALF_LEAN
    if (u_gsClip.x > 0.0 && v_lodw < u_gsClip.x) discard;
#endif
    float sceneD = texture2D(s_sceneDepth, gl_FragCoord.xy * u_viewTexel.xy).x;
    if (u_ptclZ.x > 0.5 && gl_FragCoord.z > sceneD) discard;
    vec4 color;
#if PTCLHALF_LEAN
    color = texture2D(s_texColor, v_texcoord0);
#else
    if (u_gsLod.x > 1.5) {
        float lod = clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w);
        vec2 sz = vec2(textureSize(s_texColor, 0));
        vec2 gx = dFdx(v_texcoord0);
        vec2 gy = dFdy(v_texcoord0);
        float lx = length(gx * sz);
        float ly = length(gy * sz);
        vec2 major = lx >= ly ? gx : gy;
        float n = clamp(ceil(max(lx, ly) / exp2(lod)), 1.0, floor(u_gsLod.x));
        color = vec4_splat(0.0);
        for (int i = 0; i < 16; ++i) {
            if (float(i) >= n)
                break;
            color += texture2DLod(s_texColor, v_texcoord0 + major * ((float(i) + 0.5) / n - 0.5), lod);
        }
        color = color / n;
    } else if (u_gsLod.x > 0.5)
        color = texture2DLod(s_texColor, v_texcoord0,
                             clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w));
    else
        color = texture2D(s_texColor, v_texcoord0);
#endif
    float t255 = floor(color.a * 255.0 + 0.5);
    float at = color.a > 1.0 ? floor(color.a * 128.0 + 0.5) : (t255 > 254.5 ? 128.0 : floor(t255 * 0.5));
    float gsA = min(floor(at * floor(v_color0.a * 255.0 + 0.5) / 128.0), 255.0);
    color = color * v_color0 * 2.0;
    if (u_gsAmpT.y > 0.5 && color.a <= 0.0) discard;

#if PTCLHALF_LEAN
    if (u_alphaRef > 0.0 && color.a < u_alphaRef) discard;
#else
    if (u_gsAtest.x > 0.5) {
        if (gsAlphaTest(gsA, u_gsAtest.y, u_gsAtest.z) == (u_gsAtest.w > 0.5)) discard;
    } else if (u_alphaRef > 0.0 && color.a < u_alphaRef) discard;
#endif

    vec3 lit = color.rgb;
#if BGFX_SHADER_LANGUAGE_ESSL
    float fogF = v_fog * gl_FragCoord.w;
#else
    float fogF = v_fog;
#endif
#if BGFX_SHADER_LANGUAGE_ESSL
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#else
    if (v_eye.x > 0.0 && u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#endif
    vec3 fogged = mix(u_fogColor.xyz, lit, fogF);

    float alpha = color.a;
    if (u_softParams.x > 0.0) {
        float ndc = sceneD * u_softParams.y + u_softParams.z;
        float z = (u_softProj.z - ndc * u_softProj.w) / (ndc * u_softProj.y - u_softProj.x);
        alpha *= clamp((u_softProj.y * z + u_softProj.w - v_lodw) / u_softParams.x, 0.0, 1.0);
        if (u_gsAmpT.y > 0.5 && alpha <= 0.0) discard;
    }
    gl_FragData[0] = u_gsAmpT.x > 0.5 ? vec4(fogged * alpha, alpha) : vec4(fogged, alpha);
    gl_FragData[1] = vec4(0.0, 0.0, 0.0, alpha);
}
