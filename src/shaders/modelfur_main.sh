// fur_layers: fs_modeltex for a sheet between two fur shells (vs_modelfur). The shells' textures are one strand
// pattern whose alpha thins outward, so the texel between them tapers each strand. A sheet stands for the whole slab
// down to the next one: where the view runs along the skin its fragment takes several texels on the way through.
// fs_modelfur_pack: FUR_PACK 1, both textures in one (FurPack).

#if FUR_PACK
SAMPLER2D(s_texColor, 0);
// The shell's colour is [0] + [1] r and its alpha g, its partner's [2] + [3] b and a.
uniform vec4 u_furPack[4];
#else
SAMPLER2D(s_texColor, 0);  // the shell's
SAMPLER2D(s_texFur, 1);    // its partner's
#endif

uniform vec4 u_fogColor;
uniform vec4 u_fogParams;
uniform vec4 u_gsLod;
uniform vec4 u_gsAtest;
uniform vec4 u_gsClip;
uniform vec4 u_gsZ[2];
// [0]: the sheet's place, its share of one shell's opacity face-on and edge-on, the alpha a strand loses past the
// shell (negative: gains); [1]: how many times that share the strands themselves get, the step down to the next
// sheet, the most samples in a slab, the lean at the tips in the strands' V; [2]: the fur's height (0 skin, 1 tips)
// at place 0 and per place, the times the pattern goes along V in one of the texture; [3]: the texture's size.
uniform vec4 u_fur[4];
// The weak-point marks that glow under this fur: [0] how bright each one is, those lit first; then three rows a mark,
// from the rest pose to the mark's S, T and its depth, 1 where it ends; [13].x: 1 the haze between the strands
// over a mark, 0 all else.
uniform vec4 u_furSigil[14];

#if BGFX_SHADER_LANGUAGE_HLSL || BGFX_SHADER_LANGUAGE_SPIRV
// The GS Z is the rasterizer's rounded down, so farther: the depth test can run before the shader.
layout(depth_greater) out float gl_FragDepth;
#endif

#define SAMPLE_TEXELS 0.8  // between two samples of a slab; above 1 the strands break into dots
#define MAX_REACH 4.0      // a view ray's longest way through a slab, in slab heights
#define CONTRAST 1.35      // of the strands' alpha, face-on; much more breaks them into dots
#define CONTRAST_AT 0.4    // the alpha it leaves; at 0.5 the thin, bright outer shells fade and the fur darkens
#define EDGE_CONTRAST 1.1  // the same edge-on, where 1.35 leaves bright specks
#define RIM 0.25           // a choice: below this facing the fur is the colossus's outline
#define KEPT_ALPHA 0.25    // of the alpha test's reference: what is thinner is not drawn, the rest writes Z
#define LEAST_THROUGH 0.03 // of a full strand; at 0 a single sample on one fills the pixel, a bright speck
#define BARE_IN 0.42       // from a mark's middle, in its own S and T: the fur is bare to here
#define BARE_OUT 0.62      // and whole from here
#define OPAQUE 0.02        // what is let through below this is not looked at

// How far along V strands combed that way have leaned at place x of the fur, none at the skin.
float leanAt(float x, float comb)
{
    return u_fur[1].w * comb * max(u_fur[2].x + u_fur[2].y * x, 0.0);
}

void main()
{
    if (u_gsClip.x > 0.0 && v_lodw < u_gsClip.x) discard;
    float facing = abs(v_fur.w);
    float share = mix(u_fur[0].z, u_fur[0].y, smoothstep(0.6, 0.92, facing));
    if (share < 0.004) discard;
    bool marked = u_furSigil[0].x > 0.0;
    if (u_furSigil[13].x > 0.5 && !marked) discard;
    float rim = 1.0 - smoothstep(0.5 * RIM, RIM, facing);
    float least = u_gsAtest.z * mix(KEPT_ALPHA, 1.0, rim);
    if (v_color0.a * 256.0 < (marked ? 0.5 : least)) discard;  // no texel can bring it up to that

    float lod = u_gsLod.x > 0.5 ? clamp(log2(max(v_lodw, 1.0e-6)) * u_gsLod.z + u_gsLod.y, 0.0, u_gsLod.w) : 0.0;
    vec2 st = v_texcoord0 * vec2(1.0, u_fur[2].z);
    vec2 gx = dFdx(st), gy = dFdy(st);
    // The way in ST along the skin that the view ray takes while it sinks one sheet's step into the fur.
    vec3 px = dFdx(v_furpos), py = dFdy(v_furpos), fn = cross(px, py);
    fn /= max(length(fn), 1.0e-12);
    vec3 view = v_furpos / max(length(v_furpos), 1.0e-6);
    float nv = dot(fn, view), nd = dot(fn, v_furway);
    nv = nv < 0.0 ? min(nv, -0.02) : max(nv, 0.02);
    vec3 along = u_fur[1].y * (v_furway - view * nd / nv);
    float most = MAX_REACH * abs(u_fur[1].y) * length(v_furway);
    along *= min(1.0, most / max(length(along), 1.0e-9));
    vec3 rx = cross(py, fn), ry = cross(fn, px);
    float det = dot(px, rx);
    vec2 duv = abs(det) > 1.0e-20 ? (gx * dot(along, rx) + gy * dot(along, ry)) / det : vec2(0.0, 0.0);

    // Over a glowing mark the sheets give way to the shells as the game draws them, whose strands alone hide it.
    float bare = 0.0;
    if (marked) {
        float down = -(u_fur[2].x + u_fur[2].y * u_fur[0].x) / (u_fur[1].y * u_fur[2].y);
        vec3 restx = dFdx(v_furrest), resty = dFdy(v_furrest);
        vec4 skin = vec4(v_furrest, 1.0);
        if (abs(det) > 1.0e-20)
            skin.xyz += (restx * dot(along, rx) + resty * dot(along, ry)) * down / det;
        for (int i = 0; i < 4; ++i) {
            if (u_furSigil[0][i] <= 0.0) break;
            vec2 at = vec2(dot(u_furSigil[1 + 3 * i], skin), dot(u_furSigil[2 + 3 * i], skin)) - 0.5;
            float deep = abs(dot(u_furSigil[3 + 3 * i], skin));
            bare = max(bare, u_furSigil[0][i] * (1.0 - smoothstep(BARE_IN, BARE_OUT, length(at))) *
                                 (1.0 - smoothstep(0.8, 1.0, deep)));
        }
        if (u_fur[0].y < 0.5) share *= 1.0 - bare;
        if (share < 0.004 || (bare < 1.0 && (u_furSigil[13].x > 0.5 || v_color0.a * 256.0 < least))) discard;
    }
    vec2 through = duv - vec2(0.0, leanAt(u_fur[0].x + u_fur[1].y, v_fur.x) - leanAt(u_fur[0].x, v_fur.x));
    float steps = clamp(ceil(length(through * u_fur[3].xy) / SAMPLE_TEXELS), 1.0, u_fur[1].z);

    float contrast = mix(EDGE_CONTRAST, CONTRAST, smoothstep(0.1, 0.6, facing));
    // Front to back through the slab: each sample has its part of the sheet's share.
    float power = share / mix(steps, 1.0, 0.15);
    float strands = 0.7 * (min(share * u_fur[1].x, 1.0) / share - 1.0) * power;
    float part = 1.0 / steps, h = 0.0;
#if FUR_PACK
    // The texture's level at V rate 1 and 1 / u_fur[2].z.
    vec2 level = vec2(lod, lod);
    if (u_gsLod.x <= 0.5) {
        vec2 tx = gx * u_fur[3].xy, ty = gy * u_fur[3].xy, slower = vec2(1.0, 1.0 / u_fur[2].z);
        level = vec2(max(length(tx), length(ty)), max(length(tx * slower), length(ty * slower)));
        level = log2(max(level, vec2(1.0e-6, 1.0e-6)));
    }
#endif
    vec4 shell = vec4(0.0, 0.0, 0.0, 0.0);
    if (bare > 0.0) {
#if FUR_PACK
        shell = texture2DLod(s_texColor, v_texcoord0, level.y);
        shell = vec4(u_furPack[0].xyz + u_furPack[1].xyz * shell.r, shell.g);
#else
        vec2 slower = vec2(1.0, 1.0 / u_fur[2].z);
        if (u_gsLod.x > 0.5)
            shell = texture2DLod(s_texColor, v_texcoord0, lod);
        else
            shell = texture2DGrad(s_texColor, v_texcoord0, gx * slower, gy * slower);
#endif
        shell = vec4(shell.rgb * v_color0.rgb * 2.0, min(shell.a * v_color0.a * 2.0, 1.0));
        if (bare >= 1.0 && (shell.a * 128.0 < u_gsAtest.z) != (u_furSigil[13].x > 0.5)) discard;
    }
    vec4 sum = vec4(0.0, 0.0, 0.0, 0.0);
    float clear = 1.0, top = 0.0;
    for (int i = 0; i < 12; ++i) {
        if (float(i) >= steps || bare >= 1.0) break;
        // The strand texel at place x of the fur.
        float x = u_fur[0].x + u_fur[1].y * h, near = clamp(x, 0.0, 1.0);
        vec2 uv = st + duv * h - vec2(0.0, leanAt(x, v_fur.x));
#if FUR_PACK
        vec4 c = texture2DLod(s_texColor, uv, level.x);
        float alpha = mix(c.a, c.g, near);
#else
        vec4 co, ci;
        if (u_gsLod.x > 0.5) {
            co = texture2DLod(s_texColor, uv, lod);
            ci = x < 1.0 ? texture2DLod(s_texFur, uv, lod) : co;
        } else {
            co = texture2DGrad(s_texColor, uv, gx, gy);
            ci = texture2DGrad(s_texFur, uv, gx, gy);
        }
        vec4 c = mix(ci, co, near);
        float alpha = c.a;
#endif
        float ca = clamp(alpha * (1.0 - max(x - 1.0, 0.0) * u_fur[0].w), 0.0, 1.0);
        ca = min(clamp(ca * contrast + CONTRAST_AT - CONTRAST_AT * contrast, 0.0, 1.0) * v_color0.a * 2.0, 1.0);
        top = max(top, ca);
        float full = smoothstep(0.3, 0.7, ca);
        float left = clear * pow(max(1.0 - ca, LEAST_THROUGH), power + strands * full);
        float w = clear - left;
#if FUR_PACK
        vec2 each = vec2(w * near, w - w * near);
        sum += vec4(each, each * c.rb);
#else
        sum += vec4(c.rgb, 1.0) * w;
#endif
        clear = left;
        if (clear < OPAQUE) break;
        h += part;
    }
#if FUR_PACK
    vec3 rgb = u_furPack[0].xyz * sum.x + u_furPack[1].xyz * sum.z + u_furPack[2].xyz * sum.y + u_furPack[3].xyz * sum.w;
    float weight = sum.x + sum.y;
#else
    vec3 rgb = sum.rgb;
    float weight = sum.a;
#endif
    // The haze goes by depth, so behind a see-through strand the background would show without its own: at the
    // outline a strand has its whole alpha, not the sheet's share, or is under the test's reference and not drawn.
    if (top * 128.0 < least && bare < 1.0) discard;
    vec4 color = vec4(rgb * v_color0.rgb * 2.0 / max(weight, 1.0e-5), 1.0);
    float a = 1.0 - clear;
    a = mix(a * smoothstep(0.0, 0.1, facing), max(a, top), rim);
    if (bare > 0.0 && u_fur[0].y > 0.5) {
        float both = mix(a, shell.a, bare);
        color.rgb = mix(color.rgb * a, shell.rgb * shell.a, bare) / max(both, 1.0e-4);
        a = both;
    }
    if (a < 0.002) discard;

#if BGFX_SHADER_LANGUAGE_ESSL
    float fogF = v_fog * gl_FragCoord.w;
    float z = floor(v_gsz * gl_FragCoord.w);
    if (u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
#else
    float fogF = v_fog;
    float z = floor(v_gsz);
    if (v_eye.x > 0.0 && u_fogParams.z > 0.5 && u_fogParams.w < 0.0)
#endif
        fogF = floor(clamp(u_fogParams.y + u_fogParams.x / v_lodw, 0.0, 255.0)) / 255.0;
    gl_FragColor = vec4(mix(u_fogColor.xyz, color.rgb, fogF), a);
    if (v_eye.x > 0.0)
        z = floor((u_gsZ[0].x * v_eye.y + u_gsZ[0].z) / (u_gsZ[0].y * v_eye.y + u_gsZ[0].w));
    gl_FragDepth = u_gsZ[1].w > 0.5 ? clamp((u_gsZ[1].x * z + u_gsZ[1].y) / (u_gsZ[1].z * z + 1.0), 0.0, 1.0)
                                    : gl_FragCoord.z;
}
