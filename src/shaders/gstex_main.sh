// One primitive of the host GS path 1 (textured or not), in GS units: colour 0..255, alpha 0..255
// with 0x80 = 1.0. v_color0 is the raw RGBAQ byte / 255. Frame buffer alpha is stored as A / 128,
// so 0x80 and above read back as 1.0.
// Variants: GSTEX_PLAIN (fs_gstex_plain) reads no destination; GSTEX_READ 1 (fs_gstex_rdate) and 2 (fs_gstex_rblend)
// are destination readers drawn textured, with no GS-grid filter and an alpha test that never discards: 1 with
// DATE and the blend in the blender, 2 without DATE and with ALPHA (Cs - Cd) * As + Cd. GSTEX_LEAN (with GSTEX_PLAIN)
// leaves out the GS-grid filter and the alpha test for a primitive whose test never discards: 1 textured
// (fs_gstex_plain_tex), 2 untextured (fs_gstex_plain_col).
SAMPLER2D(s_texColor, 0);
#if !GSTEX_PLAIN
SAMPLER2D(s_dstColor, 1);      // the target as it was before this primitive (DATE, Cd, Ad)
#endif
uniform vec4 u_gsTex;          // x TEX0.TCC, y TFX is DECAL, z PSMCT24 texel, w TEXA.TA0
uniform vec4 u_gsPrim;         // x TME, y TEXA.AEM, z DATE (0 off, 1 DATM 0, 2 DATM 1), w blend here
uniform vec4 u_gsTest;         // x ATST, y AREF, z 1 = draw the pixels that FAIL the alpha test,
                               // w 1 = Cs * C + Cd: the source term truncated here, the sum by ONE/ONE
uniform vec4 u_gsBlend;        // ALPHA A, B, C, D
uniform vec4 u_gsFix;          // x ALPHA.FIX, y COLCLAMP, zw the texture's GS size: filter on the GS
                               // texel grid (0: the host sampler filters)
uniform vec4 u_gsGrid;         // xy uv of GS texel 0, zw uv per GS size (a wide region's centre)

bool alphaTest(float a, float atst, float aref)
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

vec3 pick3(float sel, vec3 cs, vec3 cd)
{
    return sel < 0.5 ? cs : (sel < 1.5 ? cd : vec3_splat(0.0));
}

// The texel at `uv` as the GS reads it: colour 0..255, alpha in GS units (PSMCT24: TA0, or 0 for
// black under AEM).
vec4 gsTexel(vec2 uv)
{
    vec4 t = texture2D(s_texColor, uv);
    vec3 tc = floor(t.rgb * 255.0 + 0.5);
    float ta = floor(t.a * 128.0 + 0.5);
    if (u_gsTex.z > 0.5) {
        ta = u_gsTex.w;
        if (u_gsPrim.y > 0.5 && tc.r + tc.g + tc.b == 0.0) ta = 0.0;
    }
    return vec4(tc, ta);
}

void main()
{
    vec4 v = floor(v_color0 * 255.0 + 0.5);
    vec3 cs = v.rgb;
    float as = v.a;
#if GSTEX_LEAN != 2
#if GSTEX_READ || GSTEX_LEAN == 1
    {
        vec4 tt = gsTexel(v_texcoord0);
#else
    if (u_gsPrim.x > 0.5) {
        vec4 tt;
        if (u_gsFix.z > 0.0) {
            // GS bilinear: the four texels around uv * size - 0.5, each read at its centre.
            vec2 p = (v_texcoord0 - u_gsGrid.xy) / u_gsGrid.zw * u_gsFix.zw - 0.5;
            vec2 i0 = floor(p);
            vec2 f = p - i0;
            vec2 c0 = u_gsGrid.xy + (i0 + 0.5) / u_gsFix.zw * u_gsGrid.zw;
            vec2 c1 = u_gsGrid.xy + (i0 + 1.5) / u_gsFix.zw * u_gsGrid.zw;
            tt = floor(mix(mix(gsTexel(c0), gsTexel(vec2(c1.x, c0.y)), f.x),
                           mix(gsTexel(vec2(c0.x, c1.y)), gsTexel(c1), f.x), f.y));
        } else {
            tt = gsTexel(v_texcoord0);
        }
#endif
        vec3 tc = tt.rgb;
        float ta = tt.a;
        if (u_gsTex.y > 0.5) {
            cs = tc;
            as = u_gsTex.x > 0.5 ? ta : as;
        } else {
            cs = min(floor(tc * v.rgb / 128.0), vec3_splat(255.0));
            as = u_gsTex.x > 0.5 ? min(floor(ta * v.a / 128.0), 255.0) : as;
        }
    }
#endif
#if !GSTEX_READ && !GSTEX_LEAN
    bool passed = alphaTest(as, u_gsTest.x, u_gsTest.y);
    if (passed == (u_gsTest.z > 0.5)) discard;
#endif

#if !GSTEX_PLAIN
#if GSTEX_READ
    vec4 dst = texture2D(s_dstColor, gl_FragCoord.xy * u_viewTexel.xy);
#else
    vec4 dst = vec4_splat(0.0);
    if (u_gsPrim.z > 0.5 || u_gsPrim.w > 0.5)
        dst = texture2D(s_dstColor, gl_FragCoord.xy * u_viewTexel.xy);
#endif
#if GSTEX_READ != 2
    if (u_gsPrim.z > 0.5) {
        bool bit7 = dst.a * 255.0 > 254.5;
        if (bit7 != (u_gsPrim.z > 1.5)) discard;
    }
#endif
#endif
    vec3 rgb = cs;
#if GSTEX_READ == 2
    {
        vec3 cd = floor(dst.rgb * 255.0 + 0.5);
        rgb = floor((cs - cd) * as / 128.0) + cd;
        rgb = u_gsFix.y > 0.5 ? clamp(rgb, 0.0, 255.0) : mod(rgb, 256.0);
    }
#elif GSTEX_READ == 1
    if (u_gsTest.w > 0.5) {
        rgb = floor(cs * (u_gsBlend.z < 0.5 ? as : u_gsFix.x) / 128.0);
    }
#else
#if !GSTEX_PLAIN
    if (u_gsPrim.w > 0.5) {
        vec3 cd = floor(dst.rgb * 255.0 + 0.5);
        float ad = floor(dst.a * 128.0 + 0.5);
        vec3 A = pick3(u_gsBlend.x, cs, cd);
        vec3 B = pick3(u_gsBlend.y, cs, cd);
        float C = u_gsBlend.z < 0.5 ? as : (u_gsBlend.z < 1.5 ? ad : u_gsFix.x);
        vec3 D = pick3(u_gsBlend.w, cs, cd);
        rgb = floor((A - B) * C / 128.0) + D;
        rgb = u_gsFix.y > 0.5 ? clamp(rgb, 0.0, 255.0) : mod(rgb, 256.0);
    } else if (u_gsTest.w > 0.5) {
#else
    if (u_gsTest.w > 0.5) {
#endif
        rgb = floor(cs * (u_gsBlend.z < 0.5 ? as : u_gsFix.x) / 128.0);
    }
#endif
    gl_FragColor = vec4(rgb / 255.0, as / 128.0);
}
