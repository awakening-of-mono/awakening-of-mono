#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/math/ios_math.h"
#include <cstdint>
#include <cmath>
#include <cstring>

namespace gamecore {

// Exact port of adjustQuaternionZXYForLimit (RETAIL GAMECORE 0x4020D9C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EE2F8 -- the final call is GetQuaternionByEulerZXYExact
// UPGRADED: mods -- adjustQuaternionZXYForLimit is hookable
extern "C" {
void adjustQuaternionZXYForLimit(float* outQuat, const float* inQuat, float limitZ, float limitX) {
    AOM_MOD_HOOK(adjustQuaternionZXYForLimit, outQuat, inQuat, limitZ, limitX);
    using namespace vu0;

    // 0x401ee320..354 is the inlined Y-axis sequence (vaddbc.z.y / vsubbc.y.x / vaddbc.y.w).
    alignas(16) float dirVec[4];
    store(dirVec, quat_axis_y(load(inQuat)));

    // Step 2: Normalize the direction vector (lines 401ee368-401ee388)
    float normDir[4];
    std::memcpy(normDir, dirVec, 16);
    normDir[2] = 0.0f;  // afa00018: zero Z component for XY plane

    vec4f vf5_norm = load(normDir);
    vec4f vf7 = vmul(vf5_norm, vf5_norm);

    // Dot product: vmulabc.x + vmaddabc.y + vmaddbc.z
    vec4f ACC = vmulabc_x(VF00, vf7);
    ACC = vmaddabc_y(ACC, VF00, vf7);
    vf7 = vmaddbc_z(ACC, VF00, vf7);

    // vrsqrt + vmulq = normalize
    float Q = vrsqrt(1.0f, vf7.w);
    vf5_norm = vmulq(vf5_norm, Q);
    store(normDir, vf5_norm);

    // Step 3: Compute atan2 angle from normalized direction (401ee38c-401ee398)
    // jal 0x00011480 = iosGetATan2fExact
    float angleY = kernel::iosGetATan2fExact(normDir[0], normDir[1]);  // f12 16(sp), f13 20(sp)
    float angleX = -angleY;                                            // neg.s f20, f0

    // Step 4: Dot product between original direction and normalized (401ee39c-401ee3bc)
    vec4f vf5_orig = load(dirVec);
    vec4f vf6_norm = load(normDir);
    vf7 = vaddbc_w(VF00, VF00);  // vf7 = {1,1,1,1}

    vec4f vf6_prod = vmul(vf5_orig, vf6_norm);
    ACC = vaddabc_x(VF00, vf6_prod);
    ACC = vmaddabc_y(ACC, vf7, vf6_prod);
    vf6_prod = vmaddbc_z(ACC, vf7, vf6_prod);

    float dotForAcos = qmfc2_x(vf6_prod);

    // Step 5: Compute Z rotation angle via acos (401ee3c0)
    float angleZ = kernel::iosGetACosfExact(dotForAcos);

    // Step 6: Setup initial angles and clamp (401ee3c8-401ee434)
    // Initialize final angles: Y=0, X=limitZ, Z=limitX
    float finalY = 0.0f;    // 401ee3d0/401ee3e8: zero hardcoded
    float finalX = limitZ;  // 401ee3d8: mov.s f14, f21
    float finalZ = limitX;  // 401ee3dc: mov.s f12, f22

    // Negate angleZ if direction Z component is negative (401ee3e0-401ee3ec)
    if (dirVec[2] < 0.0f) {
        angleZ = -angleZ;
    }

    if (!(limitZ < angleX)) {
        finalX = -limitZ;
        if (!(angleX < finalX)) {
            finalX = angleX;
        }
    }

    // Clamp finalZ based on angleZ and limitX (401ee410-401ee42c)
    // if (limitX >= angleZ) floor-clamp finalZ to -limitX. Same BC1FL branch-likely idiom
    // at 0x401ee428 (raw 0x45020001): finalZ = max(-limitX, angleZ).
    if (!(limitX < angleZ)) {
        finalZ = -limitX;
        if (!(angleZ < finalZ)) {
            finalZ = angleZ;
        }
    }

    kernel::GetQuaternionByEulerZXYExact(outQuat, finalZ, finalY, finalX);
}
}

// Exact port of AI_GetQuaternionNodeDirTarget (RETAIL GAMECORE 0x40197D80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018A4E8 -- the same body at the retail address
// UPGRADED: mods -- AI_GetQuaternionNodeDirTarget is hookable
extern "C" {
int AI_GetQuaternionNodeDirTarget(float* outQuat, const float* sourcePos, const float* sourceQuat,
                                  const float* inputVec, const float* targetPos) {
    AOM_MOD_HOOK(AI_GetQuaternionNodeDirTarget, outQuat, sourcePos, sourceQuat, inputVec, targetPos);
    using namespace vu0;
    // vmul.xyz, vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z, vrsqrt Q,vf0w,vf7w, vmulq.xyz
    const auto normalize3 = [](vec4f v) {
        const vec4f sq = vmul(v, v);
        const float len2 = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, sq), VF00, sq), VF00, sq).w;
        return vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, len2)));
    };
    // vmul.xyz, vaddbc.x.y, vaddbc.x.z: |v.xyz|^2 in the x lane
    const auto lenSqX = [](vec4f v) {
        vec4f sq = vmul(v, v);
        sq.x = vaddbc_y(sq, sq).x;
        return vaddbc_z(sq, sq).x;
    };
    // the inlined quaternion-matrix rows times v, row 3 = vf0 (vmulabc.x .. vmaddbc.w vf10,vf0,v)
    const auto rotate = [](const float* q, vec4f v) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(q), r0, r1, r2);
        return mat4_mul_vec4(r0, r1, r2, VF00, v);
    };

    alignas(16) float rotatedDir[4];
    alignas(16) float toTarget[4];  // s4: targetPos - sourcePos (vsub.xyz, w = targetPos.w)
    alignas(16) float rotAxis[4];
    alignas(16) float inputDiffQuat[4];
    alignas(16) float axisRotQuat[4];  // axis rotation
    alignas(16) float lastDiffQuat[4];
    alignas(16) float targetDir[4];
    alignas(16) float curDir[4];
    alignas(16) float newDir[4];
    alignas(16) float remainDir[4];
    alignas(16) float rotatedZ[4];

    const vec4f target = load(targetPos);
    store(toTarget, vmove_xyz(target, vsub(target, load(sourcePos))));

    if (::AI_CheckNoAngleVec(sourceQuat, inputVec) == 0) {
        // 0x4018a918..aa14
        alignas(16) float inputDir[4];
        alignas(16) float targetUnit[4];
        alignas(16) float fallbackAxis[4];
        alignas(16) float absVec[4];
        kernel::iosAbsVector(absVec, toTarget);
        store(inputDir, normalize3(load(inputVec)));
        store(targetUnit, normalize3(load(toTarget)));
        // 0x4018a974..a9a0: 0 when y < x and z < x, else 1 when z < y, else 2
        int axis;
        if (absVec[1] < absVec[0] && absVec[2] < absVec[0])
            axis = 0;
        else
            axis = (absVec[2] < absVec[1]) ? 1 : 2;
        const float* const unit = (axis == 0) ? ::YUnitVector : (axis == 1) ? ::ZUnitVector : ::XUnitVector;
        std::memcpy(fallbackAxis, unit, 16);
        kernel::GetDifferencialQuaternionWithNoRegularize(outQuat, targetUnit, inputDir, fallbackAxis);
        return 1;
    }

    kernel::GetDifferencialQuaternionWithNoRegularize(inputDiffQuat, ::ZUnitVector, inputVec, ::YUnitVector);
    store(rotatedDir, rotate(inputDiffQuat, load(sourceQuat)));
    rotatedDir[2] = 0.0f;  // 0x4018a5d8 sw zero,8(sp)

    store(targetDir, normalize3(load(toTarget)));
    store(curDir, normalize3(load(rotatedDir)));
    {
        // vopmula.xyz ACC,vf5,vf6; vopmsub.xyz vf7,vf6,vf5; vsub.w: targetDir x curDir, w = 0
        const vec4f a = load(targetDir);
        const vec4f b = load(curDir);
        vec4f c = vopmsub(vopmula(a, b), b, a);
        c.w = 0.0f;
        store(rotAxis, c);
    }
    store(rotAxis, normalize3(load(rotAxis)));
    float dot;
    {
        // vaddbc.x.w vf7 = 1; vmul.xyz; vaddabc.x.x / vmaddabc.x.y / vmaddbc.x.z
        const vec4f p = vmul(load(curDir), load(targetDir));
        const vec4f one = vaddbc_w(VF00, VF00);
        dot = vmaddbc_z(vmaddabc_y(vaddabc_x(VF00, p), one, p), one, p).x;
    }
    const float angle1 = kernel::iosGetACosfExact(dot);  // f20

    const float lenSq1 = lenSqX(load(rotatedDir));  // f12
    const float lenSq2 = lenSqX(load(toTarget));    // f3
    if (lenSq2 < lenSq1) {
        return 0;  // 0x4018a6cc daddu v0,zero,zero; 0x4018a6d4 bc1t to the epilogue
    }
    // 0x4018a6d8..704, operation for operation
    const float diff = lenSq2 - lenSq1;
    const float len1 = ::vu0::ps2_sqrt(lenSq1);  // 0x40197F74 sqrt.s
    const float len2 = ::vu0::ps2_sqrt(lenSq2);  // 0x40197F78 sqrt.s
    const float angle2 =
        kernel::iosGetACosfExact(::vu0::ps2_div((diff - lenSq1) - lenSq2, (len1 * -2.0f) * len2));  // 0x40197F9C div.s
    kernel::SetQuaternionByAxisRotateVWithNoRegularizeRadian(axisRotQuat, rotAxis, angle1 - angle2);

    store(rotatedDir, rotate(axisRotQuat, load(rotatedDir)));   // 0x4018a79c, in place
    store(rotatedZ, rotate(axisRotQuat, load(::ZUnitVector)));  // 0x4018a7a0..820
    std::memcpy(newDir, rotatedDir, 16);
    store(newDir, normalize3(load(newDir)));
    {
        const vec4f d = load(toTarget);
        store(remainDir, vmove_xyz(d, vsub(d, load(rotatedDir))));  // vsub.xyz 0x4018a860
    }
    store(remainDir, normalize3(load(remainDir)));
    kernel::GetDifferencialQuaternionWithNoRegularize(lastDiffQuat, remainDir, rotatedZ,
                                                      newDir);  // a1 remainDir, a2 rotatedZ, a3 newDir

    // 0x4018a89c..90c: out = inputDiffQuat, then two products in place on out.
    store(outQuat, load(inputDiffQuat));
    store(outQuat, quat_mul(load(outQuat), load(axisRotQuat)));   // 4018a8c8
    store(outQuat, quat_mul(load(outQuat), load(lastDiffQuat)));  // 4018a8fc
    return 1;
}
}

// Exact port of AI_SetQuaternionFromGP (PREVIEW GAMECORE 0x4019FCA0):
// UPGRADED: mods -- AI_SetQuaternionFromGP is hookable
extern "C" {
void AI_SetQuaternionFromGP(float* outQuat, int32_t geoPtr) {
    AOM_MOD_HOOK(AI_SetQuaternionFromGP, outQuat, geoPtr);
    using namespace vu0;

    // Step 1: Get collision plane (0x4019fcc0)
    // jal GetCollisionDBPlane reloc name='GetCollisionDBPlane' 0x000a04d0
    uint8_t* planePtr = ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(geoPtr)));

    // Step 2: Load plane data and set up base quaternion (0x4019fcc8-fcf0)
    // lq v1,0(v0); sq v1,0(sp); swc1 f0,12(sp) where f0=1.0
    float baseQuat[4];
    vec4f vf_plane = load(planePtr);
    store(baseQuat, vf_plane);
    baseQuat[3] = 1.0f;  // Set w=1.0 (identity-ish)

    // Step 3: Get geometry pointer quaternion (0x4019fcec)
    // jal GetGeometryPointerQuaternion reloc name='GetGeometryPointerQuaternion' 0x000abfa0
    float geoQuat[4];
    ::manager::GetGeometryPointerQuaternion(
        geoQuat, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));

    // Step 4: Compute differential quaternion (0x4019fd04)
    // jal GetDifferencialQuaternionWithNoRegularize
    // reloc YUnitVector 0x00033060, XUnitVector 0x00033050
    kernel::GetDifferencialQuaternionWithNoRegularize(outQuat, baseQuat, ::YUnitVector, ::XUnitVector);

    // Step 5: Generate random angle (0x4019fd0c-fd64)
    // jal iosGetRandom reloc name='iosGetRandom' 0x000117f8
    // Constants: 0x40c90fda=6.283185 (2π), 0x47000000=32768.0, 0x40490fda=π
    float randVal = ::kernel::iosGetRandom();
    constexpr float TWO_PI = 0x1.921fb40000000p+2;  // 0x40c90fda
    constexpr float SCALE = 32768.0f;               // 0x47000000
    constexpr float PI = 0x1.921fb40000000p+1;      // 0x40490fda
    float angle = ((randVal * TWO_PI * SCALE) / PI);
    // cvt.w.s, then sll 16 / sra 16 (0x4019fd54..64): the LOW halfword, sign-extended.
    int16_t angleInt = static_cast<int16_t>(::vu0::ps2_cvt_w_s(angle));

    // a2 = s0, still YUnitVector from 0x4019fce0/e8 (reloc names YUnitVector, then XUnitVector into a3).
    float angleQuat[4];
    kernel::SetQuaternionByAxisRotateVWithNoRegularize(angleQuat, angleInt, ::YUnitVector);

    // Step 7: Quaternion multiply (0x4019fd68-fd98)
    // VU0: vf11=outQuat, vf12=angleQuat → vf13 = vf12 * vf11 (reversed order!)
    vec4f vf11 = load(outQuat);
    vec4f vf12 = load(angleQuat);
    vec4f result = quat_mul(vf12, vf11);  // Note: vf12 * vf11, not vf11 * vf12
    store(outQuat, result);

    // Step 8: Divide by geometry quaternion (0x4019fda4)
    // jal DivQuaternion reloc name='DivQuaternion' 0x0000fa40
    kernel::DivQuaternion(outQuat, outQuat, geoQuat);
}
}

}  // namespace gamecore

#include "../math/move_angle_quaternion.h"
// === end transitional wrapper ===
