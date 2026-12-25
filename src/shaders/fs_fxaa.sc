$input v_texcoord0

#include <bgfx_shader.sh>

// FXAA, written for this repo from the published algorithm (T. Lottes, "FXAA", NVIDIA white paper,
// 2009/2011): local luma contrast test, edge orientation from a 3x3 Sobel-like sum, a search along
// the edge for its two ends, and a sub-pixel blend. No code from Fxaa3_11.h, whose notice grants
// no licence. The edge threshold, its minimum and the sub-pixel amount (0.166, 0.0833, 0.75) are
// the paper's quality defaults; the search takes 12 steps each way.
SAMPLER2D(s_aaColor, 0);
uniform vec4 u_aaTexel;  // 1 / w, 1 / h, w, h of the display

float aaLuma(vec2 uv)
{
    return dot(texture2DLod(s_aaColor, uv, 0.0).rgb, vec3(0.299, 0.587, 0.114));
}

float aaStep(int i)
{
    return i < 5 ? 1.0 : (i == 5 ? 1.5 : (i < 10 ? 2.0 : (i == 10 ? 4.0 : 8.0)));
}

void main()
{
    const float kEdgeThreshold = 0.166;
    const float kEdgeThresholdMin = 0.0833;
    const float kSubpix = 0.75;
    vec2 uv = v_texcoord0;
    vec2 px = u_aaTexel.xy;
    vec4 rgbaM = texture2DLod(s_aaColor, uv, 0.0);
    float lM = dot(rgbaM.rgb, vec3(0.299, 0.587, 0.114));
    float lN = aaLuma(uv + vec2(0.0, -px.y));
    float lS = aaLuma(uv + vec2(0.0, px.y));
    float lW = aaLuma(uv + vec2(-px.x, 0.0));
    float lE = aaLuma(uv + vec2(px.x, 0.0));
    float lMin = min(lM, min(min(lN, lS), min(lW, lE)));
    float lMax = max(lM, max(max(lN, lS), max(lW, lE)));
    float range = lMax - lMin;
    if (range < max(kEdgeThresholdMin, lMax * kEdgeThreshold)) {
        gl_FragColor = rgbaM;
        return;
    }
    float lNW = aaLuma(uv + vec2(-px.x, -px.y));
    float lNE = aaLuma(uv + vec2(px.x, -px.y));
    float lSW = aaLuma(uv + vec2(-px.x, px.y));
    float lSE = aaLuma(uv + vec2(px.x, px.y));

    float lAvg = (2.0 * (lN + lS + lW + lE) + (lNW + lNE + lSW + lSE)) / 12.0;
    float sub = clamp(abs(lAvg - lM) / range, 0.0, 1.0);
    sub = smoothstep(0.0, 1.0, sub);
    sub = sub * sub * kSubpix;

    float edgeH = abs(lNW - 2.0 * lW + lSW) + 2.0 * abs(lN - 2.0 * lM + lS) + abs(lNE - 2.0 * lE + lSE);
    float edgeV = abs(lNW - 2.0 * lN + lNE) + 2.0 * abs(lW - 2.0 * lM + lE) + abs(lSW - 2.0 * lS + lSE);
    // horz: the edge runs along x, so the picture changes across rows.
    bool horz = edgeH >= edgeV;
    float l1 = horz ? lN : lW;
    float l2 = horz ? lS : lE;
    float g1 = abs(l1 - lM);
    float g2 = abs(l2 - lM);
    bool side1 = g1 >= g2;
    float gScaled = 0.25 * max(g1, g2);
    float stepLen = horz ? px.y : px.x;
    float lLocal;
    if (side1) {
        stepLen = -stepLen;
        lLocal = 0.5 * (l1 + lM);
    } else {
        lLocal = 0.5 * (l2 + lM);
    }

    vec2 uvEdge = uv;
    vec2 dir;
    if (horz) {
        uvEdge.y += 0.5 * stepLen;
        dir = vec2(px.x, 0.0);
    } else {
        uvEdge.x += 0.5 * stepLen;
        dir = vec2(0.0, px.y);
    }
    vec2 uvN = uvEdge - dir;
    vec2 uvP = uvEdge + dir;
    float eN = aaLuma(uvN) - lLocal;
    float eP = aaLuma(uvP) - lLocal;
    bool doneN = abs(eN) >= gScaled;
    bool doneP = abs(eP) >= gScaled;
    for (int i = 1; i < 12; ++i) {
        if (doneN && doneP)
            break;
        float q = aaStep(i);
        if (!doneN) {
            uvN -= dir * q;
            eN = aaLuma(uvN) - lLocal;
            doneN = abs(eN) >= gScaled;
        }
        if (!doneP) {
            uvP += dir * q;
            eP = aaLuma(uvP) - lLocal;
            doneP = abs(eP) >= gScaled;
        }
    }
    float dN = horz ? uv.x - uvN.x : uv.y - uvN.y;
    float dP = horz ? uvP.x - uv.x : uvP.y - uv.y;
    bool nearN = dN < dP;
    float dist = min(dN, dP);
    float pixOffset = 0.5 - dist / (dN + dP);
    // Blend only towards the end whose luma moves the other way from the centre's.
    bool mBelow = lM - lLocal < 0.0;
    bool good = ((nearN ? eN : eP) < 0.0) != mBelow;
    float off = max(good ? pixOffset : 0.0, sub);
    vec2 uvOut = uv;
    if (horz)
        uvOut.y += off * stepLen;
    else
        uvOut.x += off * stepLen;
    gl_FragColor = vec4(texture2DLod(s_aaColor, uvOut, 0.0).rgb, rgbaM.a);
}
