#pragma once

#include "../nico/nico_common_decls.h"

namespace gamecore {
// Exact port of CalcFootVec (PREVIEW GAMECORE 0x40162CA0):
// UPGRADED: mods -- CalcFootVec is hookable
inline void CalcFootVec(float* outVec, const float* point, const float* refPoint, const float* dir) {
    AOM_MOD_HOOK(CalcFootVec, outVec, point, refPoint, dir);
    float dx = refPoint[0] - point[0], dy = refPoint[1] - point[1], dz = refPoint[2] - point[2];
    float dw = refPoint[3] - point[3];  // vsub.xyzw -- lane 3 of vf6
    float dotDR = dx * dir[0] + dy * dir[1] + dz * dir[2];
    float dotRR = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
    float t = ::vu0::ps2_div(-dotDR, dotRR);
    outVec[0] = dx + dir[0] * t;
    outVec[1] = dy + dir[1] * t;
    outVec[2] = dz + dir[2] * t;
    outVec[3] = dw + dir[3] * t;  // vmulbc.xyzw.x + vadd.xyzw, then sqc2
}

// Exact port of CalcFootPos (PREVIEW GAMECORE 0x40162D20)
// UPGRADED: mods -- CalcFootPos is hookable
inline void CalcFootPos(float* outPos, const float* point, const float* refPoint, const float* dir) {
    AOM_MOD_HOOK(CalcFootPos, outPos, point, refPoint, dir);
    float dx = refPoint[0] - point[0], dy = refPoint[1] - point[1], dz = refPoint[2] - point[2];
    float dotDR = dx * dir[0] + dy * dir[1] + dz * dir[2];
    float dotRR = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
    float t = ::vu0::ps2_div(-dotDR, dotRR);
    outPos[0] = refPoint[0] + dir[0] * t;
    outPos[1] = refPoint[1] + dir[1] * t;
    outPos[2] = refPoint[2] + dir[2] * t;
    outPos[3] = refPoint[3] + dir[3] * t;
}

// Exact port of CalcDistancePointAnd2Point (PREVIEW GAMECORE 0x40162DA0)
// UPGRADED: mods -- CalcDistancePointAnd2Point is hookable
inline float CalcDistancePointAnd2Point(const float* point, const float* lineA, const float* lineB) {
    AOM_MOD_HOOK(CalcDistancePointAnd2Point, point, lineA, lineB);
    // seg = lineB - lineA
    float sx = lineB[0] - lineA[0], sy = lineB[1] - lineA[1], sz = lineB[2] - lineA[2];
    // d = lineA - point
    float dx = lineA[0] - point[0], dy = lineA[1] - point[1], dz = lineA[2] - point[2];
    float dotDS = dx * sx + dy * sy + dz * sz;
    float dotSS = sx * sx + sy * sy + sz * sz;
    float t = ::vu0::ps2_div(-dotDS, dotSS);
    if (t < 0.0f || t > 1.0f)
        return -1.0f;  // 0xBF800000
    // closest = d + seg*t
    float cx = dx + sx * t, cy = dy + sy * t, cz = dz + sz * t;
    return ::vu0::ps2_sqrt(cx * cx + cy * cy + cz * cz);
}

// Exact port of CalcDistancePointAndLine (PREVIEW GAMECORE 0x40162E90)
// UPGRADED: mods -- CalcDistancePointAndLine is hookable
inline float CalcDistancePointAndLine(const float* point, const float* lineOrigin, const float* lineDir) {
    AOM_MOD_HOOK(CalcDistancePointAndLine, point, lineOrigin, lineDir);
    float dx = lineOrigin[0] - point[0], dy = lineOrigin[1] - point[1], dz = lineOrigin[2] - point[2];
    float dotDD = dx * lineDir[0] + dy * lineDir[1] + dz * lineDir[2];
    float dotLL = lineDir[0] * lineDir[0] + lineDir[1] * lineDir[1] + lineDir[2] * lineDir[2];
    float t = ::vu0::ps2_div(-dotDD, dotLL);
    float cx = dx + lineDir[0] * t, cy = dy + lineDir[1] * t, cz = dz + lineDir[2] * t;
    return ::vu0::ps2_sqrt(cx * cx + cy * cy + cz * cz);
}

}  // namespace gamecore
