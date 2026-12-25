#pragma once
#include "../../../kernel/math/ios_math_constants.h"

#include <cstdint>

namespace gamecore {

// Exact port of AI_GetHitPosPerpendicular (PREVIEW GAMECORE 0x4018BBC8)
// UPGRADED: mods -- AI_GetHitPosPerpendicular is hookable
inline void AI_GetHitPosPerpendicular(float* outHit, const float* point, const float* lineStart, const float* lineEnd,
                                      intptr_t clamp) {
    AOM_MOD_HOOK(AI_GetHitPosPerpendicular, outHit, point, lineStart, lineEnd, clamp);
    // d = point - lineStart
    float dx = point[0] - lineStart[0];
    float dy = point[1] - lineStart[1];
    float dz = point[2] - lineStart[2];
    // seg = lineEnd - lineStart
    float sx = lineEnd[0] - lineStart[0];
    float sy = lineEnd[1] - lineStart[1];
    float sz = lineEnd[2] - lineStart[2];
    float segLen2 = sx * sx + sy * sy + sz * sz;

    float projX, projY, projZ;
    if (segLen2 == 0.0f) {
        projX = 0.0f;
        projY = 0.0f;
        projZ = 0.0f;
    } else {
        float dot = dx * sx + dy * sy + dz * sz;
        float t = ::vu0::ps2_div(dot, segLen2);
        projX = sx * t;
        projY = sy * t;
        projZ = sz * t;
    }
    outHit[0] = lineStart[0] + projX;
    outHit[1] = lineStart[1] + projY;
    outHit[2] = lineStart[2] + projZ;
    outHit[3] = lineStart[3] + (lineEnd[3] - lineStart[3]) * 0.0f;  // W passthrough

    if (clamp != 0) {
        // Normalize d and seg, compute dot to check direction.
        // 4018bc90..bcb0 and 4018bcb4..bcd4: both are an UNCONDITIONAL vrsqrt, no guard.
        float dLen2 = dx * dx + dy * dy + dz * dz;
        float dInv = ::vu0::vrsqrt(1.0f, dLen2);
        float ndx = dx * dInv, ndy = dy * dInv, ndz = dz * dInv;

        float sInv = ::vu0::vrsqrt(1.0f, segLen2);
        float nsx = sx * sInv, nsy = sy * sInv, nsz = sz * sInv;

        float dirDot = ndx * nsx + ndy * nsy + ndz * nsz;
        if (dirDot < 0.0f) {
            // Point is behind lineStart â€” snap to lineStart
            outHit[0] = lineStart[0];
            outHit[1] = lineStart[1];
            outHit[2] = lineStart[2];
            outHit[3] = lineStart[3];
        } else {
            // Check if projection exceeds segment length
            float projDist2 = projX * projX + projY * projY + projZ * projZ;
            if (projDist2 > segLen2) {
                outHit[0] = lineEnd[0];
                outHit[1] = lineEnd[1];
                outHit[2] = lineEnd[2];
                outHit[3] = lineEnd[3];
            }
        }
    }
}

// Exact port of AI_GetAreaDistScale (PREVIEW GAMECORE 0x4018BD58):
// UPGRADED: mods -- AI_GetAreaDistScale is hookable
inline float AI_GetAreaDistScale(float maxDist, float curDist) {
    AOM_MOD_HOOK(AI_GetAreaDistScale, maxDist, curDist);
    if (maxDist < curDist)
        curDist = maxDist;
    float ratio = ::vu0::ps2_div(curDist, maxDist);
    return ratio * ratio;
}

inline float AI_GetAreaDistScale2(float maxDist, float curDist) {
    if (maxDist < curDist)
        curDist = maxDist;
    return ::vu0::ps2_div(curDist, maxDist);
}

// Exact port of AI_GetTrgDir (PREVIEW GAMECORE 0x4018BDA8)
// UPGRADED: mods -- AI_GetTrgDir is hookable
inline void AI_GetTrgDir(float gravity, float* outDir, const int* params) {
    AOM_MOD_HOOK(AI_GetTrgDir, gravity, outDir, params);
    const float* paramWords = reinterpret_cast<const float*>(params);
    if (paramWords[0x44 / 4] == 0.0f) {
        // No gravity â€” copy direction directly
        outDir[0] = paramWords[0x20 / 4];
        outDir[1] = paramWords[0x24 / 4];
        outDir[2] = paramWords[0x28 / 4];
        outDir[3] = paramWords[0x2c / 4];
        return;
    }
    outDir[0] = paramWords[0x20 / 4] * paramWords[0x40 / 4];
    outDir[1] = -(paramWords[0x48 / 4] + ::vu0::ps2_div((gravity * paramWords[0x48 / 4]), paramWords[0x44 / 4]));
    outDir[2] = paramWords[0x28 / 4] * paramWords[0x40 / 4];
    outDir[3] = 0.0f;
    // Normalize
    float len2 = outDir[0] * outDir[0] + outDir[1] * outDir[1] + outDir[2] * outDir[2];
    float invLen = ::vu0::vrsqrt(1.0f, len2);
    outDir[0] *= invLen;
    outDir[1] *= invLen;
    outDir[2] *= invLen;
}

// Exact port of AI_CheckNormZero (PREVIEW GAMECORE 0x4018BE70)
// UPGRADED: mods -- AI_CheckNormZero is hookable
inline int AI_CheckNormZero(const float* v) {
    AOM_MOD_HOOK(AI_CheckNormZero, v);
    constexpr float EPS = 0.0001f;
    float f = v[0];
    if (f < 0.0f) {
        if (f <= -EPS)
            return 1;
    } else {
        if (f >= EPS)
            return 1;
    }
    f = v[1];
    if (f < 0.0f) {
        if (f <= -EPS)
            return 1;
    } else {
        if (f >= EPS)
            return 1;
    }
    f = v[2];
    if (f < 0.0f) {
        if (f <= -EPS)
            return 1;
    } else {
        if (f >= EPS)
            return 1;
    }
    return 0;
}

// Exact port of AI_GetSideSignalFromDirLev (PREVIEW GAMECORE 0x4018BF70)
// UPGRADED: mods -- AI_GetSideSignalFromDirLev is hookable
inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level) {
    AOM_MOD_HOOK(AI_GetSideSignalFromDirLev, dir, level);
    // vopmula + vopmsub = cross product
    // Only the Y component matters: dir.z*level.x - dir.x*level.z
    float crossY = dir[2] * level[0] - dir[0] * level[2];
    return (crossY < 0.0f) ? 1 : -1;
}

// Exact port of AI_GetRandomRectOfsXY (PREVIEW GAMECORE 0x4018C148)
// UPGRADED: mods -- AI_GetRandomRectOfsXY is hookable
inline void AI_GetRandomRectOfsXY(float innerW, float outerW, float innerH, float outerH, float* out) {
    AOM_MOD_HOOK(AI_GetRandomRectOfsXY, innerW, outerW, innerH, outerH, out);
    const float x = (::kernel::iosGetRandom() * 2.0f - 1.0f) * outerW;
    out[0] = x;
    out[2] = 0.0f;
    out[3] = 0.0f;
    // 4018c194 the second jal ; 4018c1b4 mul.s f0,f0,f24 ; 4018c1bc swc1 f0,4(s0)
    const float y = (::kernel::iosGetRandom() * 2.0f - 1.0f) * outerH;
    out[1] = y;
    if (x < innerW && y < innerH) {
        const float ratioW = ::vu0::ps2_div((outerW - innerW), innerW);  // 4018c1cc sub.s / 4018c1e4 div.s
        const float ratioH = ::vu0::ps2_div((outerH - innerH), innerH);  // 4018c1d4 sub.s / 4018c1f0 div.s
        out[0] = ((x < 0.0f) ? -innerW : innerW) + x * ratioW;
        out[1] = ((y < 0.0f) ? -innerH : innerH) + y * ratioH;
    }
}

// Exact port of AI_GetRandomCylinderOfs (PREVIEW GAMECORE 0x4018C260)
// UPGRADED: mods -- AI_GetRandomCylinderOfs is hookable
inline void AI_GetRandomCylinderOfs(float minR, float maxR, float minH, float maxH, float* out) {
    AOM_MOD_HOOK(AI_GetRandomCylinderOfs, minR, maxR, minH, maxH, out);
    const float kPi = 3.1415925f;                    // 4018c2ac/b0 lui 0x4049 ori 0x0fda
    const float r1 = ::kernel::iosGetRandom();       // 4018c29c jal 0x400117F8
    const float r2 = ::kernel::iosGetRandom();       // 4018c2a4 jal 0x400117F8
    const float radius = minR + (maxR - minR) * r2;  // 4018c2a0 sub / c2c4 mul / c2cc add
    const float angle = ::vu0::ps2_div((((r1 + r1) * kPi) * 32768.0f), kPi);
    const std::int16_t fixedAngle = static_cast<std::int16_t>(static_cast<std::int32_t>(angle));  // 4018c2e0/e4/e8/ec
    out[1] = 0.0f;                                           // 4018c2f8 sw zero,4(s1) -- see below
    out[0] = ::kernel::iosGetTableSin(fixedAngle) * radius;  // 4018c2f0 jal / c2fc mul / c308 store
    out[3] = 0.0f;                                           // 4018c30c sw zero,12(s1)
    out[2] = ::kernel::iosGetTableCos(fixedAngle) * radius;  // 4018c304 jal / c310 mul / c318 store
    const float r3 = ::kernel::iosGetRandom();               // 4018c314 jal -- height magnitude
    const float r4 = ::kernel::iosGetRandom();               // 4018c31c jal -- height sign
    // 4018c320 `mul.s f23,f23,f0` is the FOURTH jal's delay slot, so its f0 is the THIRD
    // call's result: the magnitude uses r3 and only the sign test below uses r4.
    const float height = minH + (maxH - minH) * r3;  // 4018c2b8 sub / c320 mul / c334 add
    // out[1] is written twice by the binary; this second store is the one that survives.
    out[1] = ((r4 - 0.5f) < 0.0f) ? -height : height;  // 4018c330..48
}

// Exact port of AI_GetNegaVector (PREVIEW GAMECORE 0x4018C378)
// UPGRADED: mods -- AI_GetNegaVector is hookable
inline void AI_GetNegaVector(float* out, const float* in) {
    AOM_MOD_HOOK(AI_GetNegaVector, out, in);
    out[0] = -in[0];
    out[1] = -in[1];
    out[2] = -in[2];
    out[3] = in[3];
}

// Exact port of AI_DebugDir (PREVIEW GAMECORE 0x4018C7F0)
// UPGRADED: mods -- AI_DebugDir is hookable
// UNRECOVERABLE: the parameter list. The body reads no register, and the function has ZERO call
// sites in GAMECORE or MANAGER (checked both reloc tables), so nothing in either binary decides
// the arity. CHOICE: 0-arg void, the shape already in the tree; tie-breaker is that a 0-arg
// declaration cannot make any future call ambiguous.
inline void AI_DebugDir() {
    AOM_MOD_HOOK(AI_DebugDir);
}

// Exact port of AI_DebugCylinder (PREVIEW GAMECORE 0x4018C7F8)
// UPGRADED: mods -- AI_DebugCylinder is hookable
// UNRECOVERABLE: the parameter list — same reasoning and same choice as AI_DebugDir.
inline void AI_DebugCylinder() {
    AOM_MOD_HOOK(AI_DebugCylinder);
}

extern "C" int AI_GetQuaternionNodeDirTarget(float* outQuat, const float* sourcePos, const float* sourceQuat,
                                             const float* inputVec, const float* targetPos);

extern "C" {
// Exact port of AI_GetQuaternionNodeDirTargetExt (PREVIEW GAMECORE 0x4018C5F8).
// UPGRADED: mods -- AI_GetQuaternionNodeDirTargetExt is hookable
inline int AI_GetQuaternionNodeDirTargetExt(float* outQuat, const float* nodePtr, const void* param3,
                                            const void* param4, const float* targetPosPtr) {
    AOM_MOD_HOOK(AI_GetQuaternionNodeDirTargetExt, outQuat, nodePtr, param3, param4, targetPosPtr);
    using namespace vu0;

    float tempStack[8][4];  // 128-byte stack frame

    // Step 1: Compute direction vector: target - node
    vec4f vf5 = load(targetPosPtr);  // t0 = targetPosPtr (param at stack offset)
    vec4f vf6 = load(nodePtr);       // s0 = nodePtr
    {
        vec4f t = vsub(vf5, vf6);
        vf5 = {t.x, t.y, t.z, vf5.w};
    }
    store(&tempStack[2][0], vf5);  // s2 = sp+32

    // Step 2: Copy direction and zero W component (lines 4018c638-4018c644)
    // lq v0,32(sp); sq v0,64(sp); sw zero,68(sp)
    std::memcpy(&tempStack[4], &tempStack[2], 16);
    tempStack[4][1] = 0.0f;  // zero offset+4 (Y component)

    // Step 3: Normalize direction vector (lines 4018c648-4018c668)
    // lqc2 vf5,0(a4); vmul vf7,vf5,vf5; [dot product]; vrsqrt; vmulq
    vf5 = load(&tempStack[4][0]);
    // 4018c64c  4bc529ea  vmul.xyz vf7,vf5,vf5 — dest mask xyz.  The unmasked vmul here
    //   also writes vf7.w, but vf7.w is overwritten two instructions later by the
    //   `vmaddbc.w.z` that lands the squared length, so the surplus lane is dead.
    vec4f vf7 = vmul(vf5, vf5);

    // Dot product: vmulabc.x + vmaddabc.y + vmaddbc.z
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    // 4018c658  4a2701ca  vmaddbc.w.z vf7,vf0,vf7 — dest mask .w ONLY; the whole-register
    //   assignment also clobbers vf7.xyz, but the next read of vf7 is lane .w here and
    //   then lane .x, freshly written at 4018c67c.  Dead, so left as is.
    vf7 = vmaddbc_z(acc, VF00, vf7);

    // Normalize: vrsqrt Q,vf0w,vf7w; vwaitq; vmulq vf5,vf5,Q
    float lenSq = vf7.w;
    if (lenSq > 0.0f) {
        float Q = vrsqrt(1.0f, lenSq);
        vf5 = vmulq(vf5, Q);
    }
    store(&tempStack[4][0], vf5);

    vf5 = load(&tempStack[4][0]);
    vf6 = load(::ZUnitVector);

    vf7.x = VF00.x + VF00.w;

    vf6 = vmul(vf5, vf6);
    acc.x = VF00.x + vf6.x;
    acc.x = acc.x + vf7.x * vf6.y;
    vf6.x = acc.x + vf7.x * vf6.z;

    float dotResult = qmfc2_x(vf6);

    // lwc1 f1,64(sp) → load normalized direction X component
    float dirX = tempStack[4][0];

    const float* chosenAxis;
    if (dirX <= 0.0f) {
        chosenAxis = ::YUnitVector;  // 0x40033050
    } else {
        chosenAxis = ::YUnitVectorInv;  // 0x400330a0
    }

    ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(&tempStack[0][0], chosenAxis, dotResult);

    // Step 6: Build preliminary rotation quaternion
    vec4f vf11 = load(&tempStack[0][0]);
    vf5 = vsubbc_w(VF00, VF00);  // lane x = -1 is the only lane consumed
    vf11 = vmulbc_xyz_x(vf11, vf5);
    store(&tempStack[1][0], vf11);  // sp+16

    // Step 7: Complex VU0 orthonormalization sequence (lines 4018c6ec-4018c760)
    // This is the same pattern as AI_GetYRotQuaternion: builds a full rotation basis
    // from a single direction vector using vopmula/vmadd/vmr32 chains

    // lqc2 vf8,0(s2); vaddbc.xyz.w vf12,vf0,vf0; lqc2 vf11,0(v0)
    vec4f vf8 = load(&tempStack[2][0]);  // direction vector
    const vec4f vf0c = VF00;             // vf0 = (0,0,0,1)
    vec4f vf12 = vf0c;
    vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0 -> (1,1,1, keep)
    vf11 = load(&tempStack[1][0]);

    // vmr32.w rows: row .w := vf0.x = 0 (perpendicular basis rows)
    vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
    vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // vmr32.w vf14,vf0
    vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // vmr32.w vf15,vf0
    vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // vmr32.w vf16,vf0

    // Cross product / basis sequence: vopmula + xyz-masked vmadd/vmul (.w preserved)
    acc = vopmula(vf11, vf12);
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf11 = {t.x, t.y, t.z, vf11.w};
    }  // vmadd.xyz vf11,vf0,vf0
    vec4f vf10;
    {
        vec4f t = vmadd(acc, vf11, vf12);
        vf10 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf10,vf11,vf12

    vec4f vf13;
    {
        vec4f t = vmul(vf11, vf10);
        vf13 = {t.x, t.y, t.z, 0.0f};
    }  // vmul.xyz vf13,vf11,vf10

    acc = vopmula(vf11, vf10);
    {
        vec4f t = vmaddbc_w(acc, vf10, vf11);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmaddbc.xyz.w vf15,vf10,vf11
    {
        vec4f t = vmsubbc_w(acc, vf10, vf11);
        vf16 = {t.x, t.y, t.z, vf16.w};
    }  // vmsubbc.xyz.w vf16,vf10,vf11

    acc = vopmula(vf13, vf12);
    vec4f vf17;
    {
        vec4f t = vmadd(acc, vf13, vf12);
        vf17 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf17,vf13,vf12

    acc = vopmula(vf15, vf12);
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmadd.xyz vf15,vf0,vf0

    {
        vec4f t = vsub(vf12, vf17);
        vf14 = {t.x, t.y, t.z, vf14.w};
    }  // vsub.xyz vf14,vf12,vf17

    // field-masked vmove transpose permute (exact masks/lanes from disasm)
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Matrix multiply pattern: vmulabc.x + vmaddabc.y + vmaddabc.z + vmaddbc.w (whole-vector, correct)
    acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vf10 = vmaddbc_w(acc, VF00, vf8);

    store(&tempStack[3][0], vf10);  // sp+48

    // Step 8: Add node position back
    vf5 = load(&tempStack[3][0]);
    vf6 = load(nodePtr);
    // 4018c774  4bc62968  vadd.xyz vf5,vf5,vf6 — dest mask = 1110 = xyz.  vf5.w is the
    //   lane the basis transform wrote at 4018c760 and the quad is handed to
    //   AI_GetQuaternionNodeDirTarget in t0, which reloads it (`lqc2 vf5,0(t0)`).
    vf5 = vadd_xyz(vf5, vf6);
    store(&tempStack[3][0], vf5);

    int result = AI_GetQuaternionNodeDirTarget(outQuat, nodePtr, reinterpret_cast<const float*>(param3),
                                               reinterpret_cast<const float*>(param4), &tempStack[3][0]);

    // Step 10: If success, apply quaternion multiply (lines 4018c790-4018c7c8)
    if (result != 0) {
        // Quaternion multiply pattern (same as AI_SetQuaternionFromGP)
        vf11 = load(&tempStack[0][0]);  // preliminary quat from stack
        vec4f vf12 = load(outQuat);     // result from AI_GetQuaternionNodeDirTarget

        vf13 = quat_mul(vf12, vf11);

        // Store final quaternion
        store(outQuat, vf13);

        return 1;  // success
    }

    return 0;  // AI_GetQuaternionNodeDirTarget returned 0 (constraint failed)
}
}

}  // namespace gamecore
