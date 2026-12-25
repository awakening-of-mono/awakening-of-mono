$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_eye

#include <bgfx_shader.sh>

SAMPLER2D(s_texColor, 0);

uniform vec4 u_fogColor;  // xyz=fog color (0-1), w=unused
uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)
// GS TEX1 with LCM 0: x = 1 to select the level here, y = K / 16, z = 2^L, w = MXL. x >= 2 (PC
// texture_anisotropy): the same level with at most x taps.
uniform vec4 u_gsLod;
// NOTE: u_alphaRef is a bgfx BUILT-IN (defined as u_alphaRef4.x in bgfx_shader.sh, fed from the
// draw's BGFX_STATE_ALPHA_REF) — do NOT declare it. We set it to GS TEST_1 AREF/255 on cutout
// surfaces; 0 (no alpha-test state) on everything else.
// GS TEST alpha test in GS units: x = 1 to test here (u_alphaRef unused), y = ATST, z = AREF,
// w = 1 to draw the texels that FAIL the test (the AFAIL pass).
uniform vec4 u_gsAtest;
// VU1 clip near plane of the draw's camera packet: x > 0 discards what is nearer than view depth x.
uniform vec4 u_gsClip;
// PC enhancement (soft particles): x > 0 fades alpha over x units of view depth in front of the
// scene depth in s_sceneDepth; NDC z = y d + z. u_softProj: the projection's p10, p11, p14, p15.
uniform vec4 u_softParams;
uniform vec4 u_softProj;
// x 1: write Cs * As, which the blend adds or subtracts with factor ONE (GS alpha above 0x80).
// y 1: the draw's blend leaves the target as it was where the written alpha is 0, so those pixels
// are dropped unwritten (fill only; the picture is the same).
uniform vec4 u_gsAmpT;
SAMPLER2D(s_sceneDepth, 1);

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

void main()
{
    if (u_gsClip.x > 0.0 && v_lodw < u_gsClip.x) discard;
    // LOD = (log2(1/|Q|) << L) + K, Q = 1/w, clamped to [0, MXL]; at 0 the sampler takes MMAG,
    // above it MMIN and the mip filter.
    vec4 color;
    if (u_gsLod.x > 1.5) {
        // The GS level, averaged over up to floor(x) taps spread along the longer side of the
        // pixel's texture footprint, one for each texel of that level it spans.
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
    // GS MODULATE: output = tex * vertexColor * 2 (PS2 vertex color 128 = identity).
    // Vertex RGBA comes from the NMO 0x6e blocks (terrain patch feathering, glow
    // brightness); meshes without colors carry the neutral 128 -> *1.0.
    // GS MODULATE alpha: As = At * Av >> 7; the texture holds min(2 * At, 255) / 255, or At / 128
    // above 1.0 (an RGBA16F texture with At above 0x80).
    float t255 = floor(color.a * 255.0 + 0.5);
    float at = color.a > 1.0 ? floor(color.a * 128.0 + 0.5) : (t255 > 254.5 ? 128.0 : floor(t255 * 0.5));
    float gsA = min(floor(at * floor(v_color0.a * 255.0 + 0.5) / 128.0), 255.0);
    color = color * v_color0 * 2.0;
    if (u_gsAmpT.y > 0.5 && color.a <= 0.0) discard;

    // GS TEST_1 alpha-test (ATE/AREF): discard texels below the reference so alpha-cutout surfaces
    // (foliage leaf cards) write neither color nor depth where they are transparent — the geometry
    // behind shows through instead of being depth-occluded + tinted. u_alphaRef.x = AREF/255 for a
    // cutout surface, 0 (no discard) for everything else.
    if (u_gsAtest.x > 0.5) {
        if (gsAlphaTest(gsA, u_gsAtest.y, u_gsAtest.z) == (u_gsAtest.w > 0.5)) discard;
    } else if (u_alphaRef > 0.0 && color.a < u_alphaRef) discard;

    // NO shader lighting: the PS2 GS has none — lighting is baked into the
    // VERTEX COLORS by the VU1 light pass (host equivalent: ModelRenderer::
    // applyVertexLighting modulates Color0 from the staged disp-class light
    // matrices; pass-through when the game's light state is empty). The
    // previous hardcoded directional light here (0.3 ambient, dir 0.3/1/0.5)
    // was invented (Rule 7) and darkened camera-facing walls to 30%.
    vec3 lit = color.rgb;

    // GS fog: C = (F*C + (255-F)*FOGCOL) / 255, F interpolated from the vertices (vs_textured).
    // A primitive with a vertex behind the eye: rebuild F from this fragment's w (fs_modeltex).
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
        float ndc = texture2D(s_sceneDepth, gl_FragCoord.xy * u_viewTexel.xy).x * u_softParams.y + u_softParams.z;
        float z = (u_softProj.z - ndc * u_softProj.w) / (ndc * u_softProj.y - u_softProj.x);
        alpha *= clamp((u_softProj.y * z + u_softProj.w - v_lodw) / u_softParams.x, 0.0, 1.0);
        if (u_gsAmpT.y > 0.5 && alpha <= 0.0) discard;
    }
    gl_FragColor = vec4(fogged, alpha);
    if (u_gsAmpT.x > 0.5)
        gl_FragColor = vec4(fogged * alpha, alpha);
}
