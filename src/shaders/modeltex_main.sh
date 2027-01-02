// fs_modeltex and its variants (GsMeshBackend::modelProgramFor), each of which leaves out what its draws never run:
//   MODELTEX_LEAN    u_gsLod.x 1 (the GS level, one tap), u_eyeTone.x 0 and u_gsAmp.x 0;
//   MODELTEX_ATST n  the GS alpha test always on (u_gsAtest.x 1) with ATST n, or with n -1 never (u_gsAtest.x 0,
//                    only the u_alphaRef cutout).
//   MODELTEX_FOLD n  (with both above) u_gsClip.x above 0 and u_gsZ[1].w 1: the near clip and the GS Z without
//                    their tests, the fog and Z rebuilt behind the eye in one branch, ATST 5 as one integer
//                    comparison; n 2 also u_gsZ[1].z 0 (the Z map is affine).
//   MODELTEX_MXL0    u_gsLod.w 0: the level is 0.
//   MODELTEX_FRONT   (with MODELTEX_FOLD) every vertex of the draw is in front of the eye (gl_Position.w above 0),
//                    so v_eye.x is 0 at every fragment: no fog or Z rebuilt behind the eye.
//   MODELTEX_UNORM   the bound texture is not RGBA16F: its alpha is at most 1.0.
//   MODELTEX_ANISO   (with MODELTEX_LEAN) u_gsLod.x 2 or more: fs_modeltex's taps along the footprint, not one;
//                    MODELTEX_ANISO 2 for u_gsLod.x below 3, where there are one or two taps.
//   MODELTEX_XFADE   (fs_modeltex_xfade, lod_crossfade) a 4x4 ordered dither keeps the pixels below u_lodXfade[0].x,
//                    or with u_lodXfade[0].y 1 the others: the two pictures of a cross-fade share no pixel. With
//                    u_lodXfade[0].z above 0 (terrain_detail's band) the share goes by the pixel's distance, and
//                    u_lodXfade[1].z is the step of GsMeshBackend's band sequence (kBand*).
//   MODELTEX_MASK    (with MODELTEX_XFADE and MODELTEX_LEAN) a step of it that writes no colour of the surface
//                    (kBandMark, kBandShare); 2: and every pixel passes the alpha test, so no texture is read.
SAMPLER2D(s_texColor, 0);

uniform vec4 u_fogColor;  // xyz=fog color (0-1), w=unused
uniform vec4 u_fogParams; // x=factor0, y=factor1, z=FGE, w=fixed F (<0: per vertex)
// GS TEX1 with LCM 0: x = 1 to select the level here, y = K / 16, z = 2^L, w = MXL. x >= 2 (PC
// texture_anisotropy): the same level with at most x taps, or with z = 0 (PC, texenh::packLod) the level x taps need
// to cover the pixel's footprint, at most w.
uniform vec4 u_gsLod;
// NOTE: u_alphaRef is a bgfx BUILT-IN (defined as u_alphaRef4.x in bgfx_shader.sh, fed from the
// draw's BGFX_STATE_ALPHA_REF) — do NOT declare it. We set it to GS TEST_1 AREF/255 on cutout
// surfaces; 0 (no alpha-test state) on everything else.
// GS TEST alpha test in GS units: x = 1 to test here (u_alphaRef unused), y = ATST, z = AREF,
// w = 1 to draw the texels that FAIL the test (the AFAIL pass).
uniform vec4 u_gsAtest;
// VU1 clip near plane of the draw's camera packet: x > 0 discards what is nearer than view depth x.
uniform vec4 u_gsClip;
// [1]: the host depth of integer GS Z Z is (x Z + y) / (z Z + 1); w = 0 without a camera.
uniform vec4 u_gsZ[2];
// x 1: write Cs * As / 128, which the blend adds or subtracts with factor ONE (GS alpha above 0x80).
uniform vec4 u_gsAmp;
// Eye glow test (eye_glow_backend.h): x > 0 on the colossus eye draw, x = brightness, y = contrast.
uniform vec4 u_eyeTone;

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

#if MODELTEX_XFADE
// [0]: threshold, side, and for the band 1 / its width (0: none) and its outer edge, in units from the eye; [1]: the
// share's bounds there, the step, and how much nearer than it lies the draw tests its depth, in units.
uniform vec4 u_lodXfade[2];

// The 2x2 ordered dither of whole pixel a: 0, 1/2, 3/4 or 1/4.
float bayer2(vec2 a)
{
    a = mod(a, 2.0);
    return fract(a.x * 0.5 + a.y * 0.75);
}
#endif

void main()
{
#if MODELTEX_FOLD
    if (v_lodw < u_gsClip.x) discard;
#else
    if (u_gsClip.x > 0.0 && v_lodw < u_gsClip.x) discard;
#endif
#if MODELTEX_MASK != 2
    // LOD = (log2(1/|Q|) << L) + K, Q = 1/w, clamped to [0, MXL]; at 0 the sampler takes MMAG,
    // above it MMIN and the mip filter.
    vec4 color;
#if MODELTEX_MXL0 && !MODELTEX_ANISO
    color = texture2DLod(s_texColor, v_texcoord0, 0.0);
#elif MODELTEX_LEAN && !MODELTEX_ANISO
    color = texture2DLod(s_texColor, v_texcoord0,
                         clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w));
#else
#if MODELTEX_ANISO
    {
#else
    if (u_gsLod.x > 1.5) {
#endif
        // The GS level, averaged over up to floor(x) taps spread along the longer side of the
        // pixel's texture footprint, one for each texel of that level it spans.
        float lod = clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w);
        vec2 sz = vec2(textureSize(s_texColor, 0));
        vec2 gx = dFdx(v_texcoord0);
        vec2 gy = dFdy(v_texcoord0);
        float lx = length(gx * sz);
        float ly = length(gy * sz);
        vec2 major = lx >= ly ? gx : gy;
        if (u_gsLod.z < 0.5)
            lod = clamp(log2(max(max(min(lx, ly), max(lx, ly) / floor(u_gsLod.x)), 1.0)), 0.0, u_gsLod.w);
        float n = clamp(ceil(max(lx, ly) / exp2(lod)), 1.0, floor(u_gsLod.x));
        color = vec4_splat(0.0);
#if MODELTEX_ANISO == 2
        // The loop below with n 1 or 2, unrolled.
        color += texture2DLod(s_texColor, v_texcoord0 + major * ((0.0 + 0.5) / n - 0.5), lod);
        if (n > 1.0)
            color += texture2DLod(s_texColor, v_texcoord0 + major * ((1.0 + 0.5) / n - 0.5), lod);
#else
        for (int i = 0; i < 16; ++i) {
            if (float(i) >= n)
                break;
            color += texture2DLod(s_texColor, v_texcoord0 + major * ((float(i) + 0.5) / n - 0.5), lod);
        }
#endif
        color = color / n;
#if MODELTEX_ANISO
    }
#else
    } else if (u_gsLod.x > 0.5)
        color = texture2DLod(s_texColor, v_texcoord0,
                             clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w));
    else
        color = texture2D(s_texColor, v_texcoord0);
    if (u_eyeTone.x > 0.0)
        color = clamp((color - 0.5) * u_eyeTone.y + 0.5, 0.0, 1.0);
#endif
#endif
    // GS MODULATE: output = tex * vertexColor * 2 (PS2 vertex color 128 = identity).
    // Vertex RGBA comes from the NMO 0x6e blocks (terrain patch feathering, glow
    // brightness); meshes without colors carry the neutral 128 -> *1.0.
    // GS MODULATE alpha: As = At * Av >> 7; the texture holds min(2 * At, 255) / 255, or At / 128
    // above 1.0 (an RGBA16F texture with At above 0x80).
    float t255 = floor(color.a * 255.0 + 0.5);
#if MODELTEX_UNORM
    float at = t255 > 254.5 ? 128.0 : floor(t255 * 0.5);
#else
    float at = color.a > 1.0 ? floor(color.a * 128.0 + 0.5) : (t255 > 254.5 ? 128.0 : floor(t255 * 0.5));
#endif
#if MODELTEX_FOLD && MODELTEX_ATST == 5
    // AREF is an integer below 256, so min(floor(at av / 128), 255) >= AREF is at av >= 128 AREF (both below 2^24).
    float atav = at * floor(v_color0.a * 255.0 + 0.5);
#else
    float gsA = min(floor(at * floor(v_color0.a * 255.0 + 0.5) / 128.0), 255.0);
#endif
    color = color * v_color0 * 2.0;

    // GS TEST_1 alpha-test (ATE/AREF): discard texels below the reference so alpha-cutout surfaces
    // (foliage leaf cards) write neither color nor depth where they are transparent — the geometry
    // behind shows through instead of being depth-occluded + tinted. u_alphaRef.x = AREF/255 for a
    // cutout surface, 0 (no discard) for everything else.
#if !defined(MODELTEX_ATST)
    if (u_gsAtest.x > 0.5) {
        if (gsAlphaTest(gsA, u_gsAtest.y, u_gsAtest.z) == (u_gsAtest.w > 0.5)) discard;
    } else if (u_alphaRef > 0.0 && color.a < u_alphaRef) discard;
#elif MODELTEX_FOLD && MODELTEX_ATST == 5
    if ((atav >= u_gsAtest.z * 128.0) == (u_gsAtest.w > 0.5)) discard;
#elif MODELTEX_ATST >= 0
    if (gsAlphaTest(gsA, float(MODELTEX_ATST), u_gsAtest.z) == (u_gsAtest.w > 0.5)) discard;
#else
    if (u_alphaRef > 0.0 && color.a < u_alphaRef) discard;
#endif
#endif
#if MODELTEX_XFADE
    // After the texture reads: a pixel the dither discards still gives its quad neighbours their derivatives.
    vec2 px = floor(gl_FragCoord.xy);
    float dither = bayer2(floor(px * 0.5)) * 0.25 + bayer2(px);
    float share = u_lodXfade[0].x;
    float blend = 1.0;
    if (u_lodXfade[0].z > 0.0) {
        vec2 ndc = (gl_FragCoord.xy - u_viewRect.xy) / u_viewRect.zw * 2.0 - 1.0;
        vec4 ray = mul(u_invProj, vec4(ndc, 0.5, 1.0));
        float r = v_lodw * length(ray.xyz / ray.z);
        share = clamp((u_lodXfade[0].w - r) * u_lodXfade[0].z, u_lodXfade[1].x, u_lodXfade[1].y);
        float coming = clamp(share / 0.6, 0.0, 1.0);
        if (u_lodXfade[1].z > 1.5) {
            // The incoming copy over the other one's pixels: every pixel. Step 3 writes its share of the picture.
            blend = coming * coming * (3.0 - 2.0 * coming);
            share = share > 0.0 ? 2.0 : -1.0;
        } else {
            // Interleaved gradient noise. Where one copy shows alone its pixels come or go one by one, the outgoing
            // copy's once the incoming one hides it wherever they share pixels. Step 0 (a mirrored or background draw):
            // the two share the pixels, the outgoing one up to 1/16 more, an overlap the depth test settles, no hole.
            dither = fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715))));
            if (u_lodXfade[1].z > 0.5)
                share = u_lodXfade[0].y > 0.5 ? clamp((share - 0.6) / 0.4, 0.0, 1.0) : coming;
            else
                share -= u_lodXfade[0].y * min(0.0625, 1.0 - share);
        }
    }
    if ((dither < share) == (u_lodXfade[0].y > 0.5)) discard;
#endif

#if MODELTEX_MASK
    gl_FragColor = vec4(0.0, 0.0, 0.0, blend);
#if BGFX_SHADER_LANGUAGE_ESSL
    float z = floor(v_gsz * gl_FragCoord.w);
#else
    float z = floor(v_gsz);
#endif
#else
    // NO shader lighting: the PS2 GS has none — lighting is baked into the
    // VERTEX COLORS by the VU1 light pass (host equivalent: ModelRenderer::
    // applyVertexLighting modulates Color0 from the staged disp-class light
    // matrices; pass-through when the game's light state is empty). The
    // previous hardcoded directional light here (0.3 ambient, dir 0.3/1/0.5)
    // was invented (Rule 7) and darkened camera-facing walls to 30%.
    vec3 lit = color.rgb;
#if !MODELTEX_LEAN
    if (u_eyeTone.x > 0.0)
        lit = lit * u_eyeTone.x;
#endif

    // GS fog: C = (F*C + (255-F)*FOGCOL) / 255, F interpolated from the vertices (vs_textured).
    // VU1 clips to the guard band so no vertex has w≈0; on the host a near-eye in-front vertex
    // has F clamped at 255 so the ESSL noperspective trick (v_fog*w in vertex, /w in fragment)
    // gives wrong fog across the whole triangle until the vertex passes behind the eye, then the
    // rebuild fires and drops it ~10 levels. Rebuild on ESSL whenever FGE+per-vertex is on.
    // Behind the eye: host clipper interpolates that vertex's F; rebuild on both paths so the
    // new vertices agree (camera_packet_microcode_use_2026_09_27.md).
#if BGFX_SHADER_LANGUAGE_ESSL
    float fogF = v_fog * gl_FragCoord.w;
#else
    float fogF = v_fog;
#endif
#if MODELTEX_FOLD && MODELTEX_FRONT
#if BGFX_SHADER_LANGUAGE_ESSL
    float z = floor(v_gsz * gl_FragCoord.w);
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#else
    float z = floor(v_gsz);
#endif
#elif MODELTEX_FOLD
    float z;
    if (v_eye.x > 0.0) {
        z = floor((u_gsZ[0].x * v_eye.y + u_gsZ[0].z) / (u_gsZ[0].y * v_eye.y + u_gsZ[0].w));
    } else {
#if BGFX_SHADER_LANGUAGE_ESSL
        z = floor(v_gsz * gl_FragCoord.w);
#else
        z = floor(v_gsz);
#endif
    }
#if BGFX_SHADER_LANGUAGE_ESSL
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#else
    if (v_eye.x > 0.0 && u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#endif
#else
#if BGFX_SHADER_LANGUAGE_ESSL
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#else
    if (v_eye.x > 0.0 && u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
#endif
#endif
    vec3 fogged = mix(u_fogColor.xyz, lit, fogF);

    gl_FragColor = vec4(fogged, color.a);
#if !MODELTEX_LEAN
    if (u_gsAmp.x > 0.5)
        gl_FragColor = vec4(fogged * (gsA / 128.0), gsA / 128.0);
#endif
#if MODELTEX_XFADE
    if (u_lodXfade[0].z > 0.0 && u_lodXfade[1].z > 2.5)
        gl_FragColor = vec4(0.0, 0.0, 0.0, blend);
#endif
#endif

    // The GS tests and stores the integer part of the Z it interpolates linearly across the
    // primitive, so two layers whose Z truncate alike tie, and ZTST GEQUAL lets the later one win.
#if !MODELTEX_FOLD
#if BGFX_SHADER_LANGUAGE_ESSL
    float z = floor(v_gsz * gl_FragCoord.w);
#else
    float z = floor(v_gsz);
#endif
    if (v_eye.x > 0.0)
        z = floor((u_gsZ[0].x * v_eye.y + u_gsZ[0].z) / (u_gsZ[0].y * v_eye.y + u_gsZ[0].w));
#endif
#if MODELTEX_XFADE
    if (u_lodXfade[0].z > 0.0 && u_lodXfade[1].w > 0.0) {
        float d = max(v_eye.y - u_lodXfade[1].w, 1.0);
        z = floor((u_gsZ[0].x * d + u_gsZ[0].z) / (u_gsZ[0].y * d + u_gsZ[0].w));
    }
#endif
#if MODELTEX_FOLD == 2
    gl_FragDepth = clamp(u_gsZ[1].x * z + u_gsZ[1].y, 0.0, 1.0);
#elif MODELTEX_FOLD
    gl_FragDepth = clamp((u_gsZ[1].x * z + u_gsZ[1].y) / (u_gsZ[1].z * z + 1.0), 0.0, 1.0);
#else
    gl_FragDepth = u_gsZ[1].w > 0.5 ? clamp((u_gsZ[1].x * z + u_gsZ[1].y) / (u_gsZ[1].z * z + 1.0), 0.0, 1.0)
                                    : gl_FragCoord.z;
#endif
}
