// fs_ptclcomp and its variants for one mode each, without the other modes' code: fs_ptclcomp_fetch (PTCLCOMP_FETCH:
// mode 3, the form the OpenGL ES framebuffer-fetch composite draws), fs_ptclcomp_t (PTCLCOMP_T: mode 0) and
// fs_ptclcomp_k (PTCLCOMP_K: modes 1 and 2).
// PC enhancement (particle_resolution = half): the particle buffer laid over the display, in the display's own
// frame buffer. Where the four buffer texels around a display pixel hold the depth of that pixel the buffer is
// filtered bilinearly; at an edge the texel nearest in depth is taken alone (nearest-depth upsample), so the cards
// stay on their side of the edge.
SAMPLER2D(s_ptclK, 0);     // target 0 of the buffer: the cards' colour
SAMPLER2D(s_ptclT, 1);     // target 1: the share of the picture they leave
SAMPLER2D(s_ptclLow, 2);   // the reduced depth the cards were tested against
SAMPLER2D(s_ptclFull, 3);  // the display's depth, its 2 x 2 texels per buffer texel (fs_ptcldepth target 1)
// Mode 3 only, which only the OpenGL ES variant with framebuffer fetch draws
// (render::createParticleCompositeFetchProgram): the display pixel's depth and colour, replaced there by
// gl_LastFragDepthARM and the fetched colour.
SAMPLER2D(s_ptclZ, 4);
SAMPLER2D(s_ptclDst, 5);
uniform vec4 u_ptclSize;  // xy = buffer size in texels, zw = 1 / it
// x: 0 writes the share (blend ZERO, SRC_COLOR), 1 the colour (ONE, ONE), 2 the colour's negative part
// (ONE, ONE, REVSUB), 3 the picture times the share plus the colour (no blend); y: relative view-depth difference
// still taken as the same surface; zw: the display's size in pixels.
uniform vec4 u_ptclComp;
uniform vec4 u_ptclProj;  // the projection's p10, p11, p14, p15
uniform vec4 u_ptclNdc;   // NDC z = x d + y for a depth texel d

float viewZ(float d)
{
    float ndc = d * u_ptclNdc.x + u_ptclNdc.y;
    float z = (u_ptclProj.z - ndc * u_ptclProj.w) / (ndc * u_ptclProj.y - u_ptclProj.x);
    return clamp(abs(z), 1.0e-4, 1.0e7);
}

void main()
{
    float d;
#if PTCLCOMP_FETCH
    d = texture2DLod(s_ptclZ, v_texcoord0, 0.0).x;
#elif PTCLCOMP_T || PTCLCOMP_K
    {
        vec2 p = floor(v_texcoord0 * u_ptclComp.zw);
        vec2 blk = floor(p * 0.5);
        vec2 par = p - 2.0 * blk;
        vec4 q = texture2DLod(s_ptclFull, (blk + 0.5) * u_ptclSize.zw, 0.0);
        vec2 r = par.x < 0.5 ? q.xz : q.yw;
        d = par.y < 0.5 ? r.x : r.y;
    }
#else
    if (u_ptclComp.x > 2.5) {
        d = texture2DLod(s_ptclZ, v_texcoord0, 0.0).x;
    } else {
        vec2 p = floor(v_texcoord0 * u_ptclComp.zw);
        vec2 blk = floor(p * 0.5);
        vec2 par = p - 2.0 * blk;
        vec4 q = texture2DLod(s_ptclFull, (blk + 0.5) * u_ptclSize.zw, 0.0);
        vec2 r = par.x < 0.5 ? q.xz : q.yw;
        d = par.y < 0.5 ? r.x : r.y;
    }
#endif
    float zf = viewZ(d);
    vec2 pos = v_texcoord0 * u_ptclSize.xy - 0.5;
    vec2 base = floor(pos);
    vec2 uv00 = (base + 0.5) * u_ptclSize.zw;
    vec2 uv10 = uv00 + vec2(u_ptclSize.z, 0.0);
    vec2 uv01 = uv00 + vec2(0.0, u_ptclSize.w);
    vec2 uv11 = uv00 + u_ptclSize.zw;
    float e00 = abs(viewZ(texture2DLod(s_ptclLow, uv00, 0.0).x) - zf);
    float e10 = abs(viewZ(texture2DLod(s_ptclLow, uv10, 0.0).x) - zf);
    float e01 = abs(viewZ(texture2DLod(s_ptclLow, uv01, 0.0).x) - zf);
    float e11 = abs(viewZ(texture2DLod(s_ptclLow, uv11, 0.0).x) - zf);
    // s_ptclK and s_ptclT are bound bilinear: v_texcoord0 filters the four texels, a texel's centre takes it alone.
    vec2 uv = v_texcoord0;
    if (max(max(e00, e10), max(e01, e11)) > u_ptclComp.y * zf) {
        uv = uv00;
        float e = e00;
        if (e10 < e) { e = e10; uv = uv10; }
        if (e01 < e) { e = e01; uv = uv01; }
        if (e11 < e) { e = e11; uv = uv11; }
    }
#if PTCLCOMP_FETCH
    vec4 k = texture2DLod(s_ptclK, uv, 0.0);
    float t = texture2DLod(s_ptclT, uv, 0.0).x;
    gl_FragColor = texture2DLod(s_ptclDst, v_texcoord0, 0.0) * t + k;
#elif PTCLCOMP_T
    float t = texture2DLod(s_ptclT, uv, 0.0).x;
    gl_FragColor = vec4_splat(t);
#elif PTCLCOMP_K
    vec4 k = texture2DLod(s_ptclK, uv, 0.0);
    gl_FragColor = u_ptclComp.x > 1.5 ? max(-k, vec4_splat(0.0)) : k;
#else
    vec4 k = vec4_splat(0.0);
    float t = 1.0;
    if (u_ptclComp.x > 0.5)
        k = texture2DLod(s_ptclK, uv, 0.0);
    if (u_ptclComp.x < 0.5 || u_ptclComp.x > 2.5)
        t = texture2DLod(s_ptclT, uv, 0.0).x;
    vec4 o;
    if (u_ptclComp.x > 2.5)
        o = texture2DLod(s_ptclDst, v_texcoord0, 0.0) * t + k;
    else if (u_ptclComp.x > 1.5)
        o = max(-k, vec4_splat(0.0));
    else if (u_ptclComp.x > 0.5)
        o = k;
    else
        o = vec4_splat(t);
    gl_FragColor = o;
#endif
}
