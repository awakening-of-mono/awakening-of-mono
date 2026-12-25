#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "ik_work_class_decls.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of _setNodeHPB (RETAIL GAMECORE 0x40143228)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013D8E8 -- one multiply by pi/180 where preview multiplied by pi, then divided by 180
// UPGRADED: mods -- _setNodeHPB is hookable
inline void _setNodeHPB(float heading, float pitch, float bank, int32_t boneIdx, uint8_t* boneInfo,
                        uint8_t* quatArrayBase, float* parentQuat, int32_t conversionMode) {
    AOM_MOD_HOOK(_setNodeHPB, heading, pitch, bank, boneIdx, boneInfo, quatArrayBase, parentQuat, conversionMode);
    using namespace kernel;
    using namespace vu0;

    // Get bone quaternion pointer
    float* boneQuat = reinterpret_cast<float*>(quatArrayBase + boneIdx * 0x10);

    // Get parent index from bone transform
    // 4013d920 `lw v0,8(a1)` -- 4-byte field; was an 8-byte host read (uint8_t**).
    uint8_t* boneTransform =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(reinterpret_cast<::manager::SkeletonRec*>(boneInfo)->nodes)) +
        boneIdx * 0x40;
    int32_t parentIdx = reinterpret_cast<::manager::SkeletonNode*>(boneTransform)->parent;

    // Select parent quaternion source (global default if parent index >= 0)
    const float* parentQuatSrc = (parentIdx >= 0) ? ::IdentityQuaternion : parentQuat;

    // Save parent quaternion for later restoration
    alignas(16) float savedParent[4];
    std::memcpy(savedParent, parentQuatSrc, 16);

    // Compute conjugate of parent quaternion
    alignas(16) float parentConjugate[4];
    parentConjugate[0] = -savedParent[0];
    parentConjugate[1] = -savedParent[1];
    parentConjugate[2] = -savedParent[2];
    parentConjugate[3] = savedParent[3];

    // Apply conjugate to bone quaternion: tempQuat = parentConjugate * boneQuat
    alignas(16) float tempQuat[4];
    vec4f q1 = load(parentConjugate);
    vec4f q2 = load(boneQuat);
    float s1 = q1.w, s2 = q2.w;
    float i1 = q1.x, j1 = q1.y, k1 = q1.z;
    float i2 = q2.x, j2 = q2.y, k2 = q2.z;
    vec4f result;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(tempQuat, result);

    // Convert quaternion to Euler YXZ angles
    // The callee writes a whole quadword (Y, X, Z, w) into one 16-byte stack slot.
    alignas(16) float euler[4];
    if (conversionMode == 0) {
        GetEulerYXZFromQuaternion(euler, tempQuat);
    } else {
        GetEulerYXZFromQuaternionZHalfPI(euler, tempQuat);
    }
    float eulerY = euler[0], eulerX = euler[1], eulerZ = euler[2];

    constexpr float DEG_TO_RAD = 0.0174532924f;  // 0x3C8EFA35
    eulerZ += bank * DEG_TO_RAD;
    eulerY += -pitch * DEG_TO_RAD;  // negated
    eulerX += heading * DEG_TO_RAD;

    ::kernel::GetQuaternionByEulerYXZ(tempQuat, eulerY, eulerX, eulerZ);

    // Multiply with saved parent: boneQuat = savedParent * tempQuat
    q1 = load(savedParent);
    q2 = load(tempQuat);
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(boneQuat, result);

    // Normalize quaternion
    vec4f qn = load(boneQuat);
    vec4f qn2 = vmul(qn, qn);  // square each component
    float lenSq = qn2.x + qn2.y + qn2.z + qn2.w;
    float invLen = ::vu0::vrsqrt(1.0f, lenSq);
    qn = vmulbc_x(qn, {invLen, invLen, invLen, invLen});
    store(boneQuat, qn);
}

// Exact port of _setNodeHPBIllegal (PREVIEW GAMECORE 0x4013D690)
// UPGRADED: mods -- _setNodeHPBIllegal is hookable
inline void _setNodeHPBIllegal(float heading,     // heading angle (Y axis rotation)
                               float pitch,       // pitch angle (X axis rotation)
                               float bank,        // bank angle (Z axis rotation)
                               int boneIdx,       // bone index in array
                               int boneChain,     // boneChain: bone chain pointer (has bone list at +8)
                               int boneDataBase,  // boneDataBase: bone data base
                               float* baseQuat    // base quaternion to apply
) {
    AOM_MOD_HOOK(_setNodeHPBIllegal, heading, pitch, bank, boneIdx, boneChain, boneDataBase, baseQuat);
    using namespace kernel;
    using namespace vu0;

    // 4013d6b4 'addu s1,a2,a0' and 4013d6c4 'addu v0,v0,v1' are 32-bit wrapping adds (addu, not
    // daddu), so every address is carried as uint32_t; the old signed-int carriage would sign-extend
    // a real 0x8xxxxxxx address to 0xFFFFFFFF8xxxxxxx on the host.
    const uint32_t quatArrayBaseAddr = static_cast<uint32_t>(boneDataBase);
    const uint32_t boneInfoAddr = static_cast<uint32_t>(boneChain);
    const uint32_t boneIdxU = static_cast<uint32_t>(boneIdx);

    float* boneQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(quatArrayBaseAddr + boneIdxU * 0x10u));

    const uint32_t boneListAddr =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(boneInfoAddr))->nodes;
    const uint32_t boneXformAddr = boneListAddr + boneIdxU * 0x40u;

    const int32_t parentIdx =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(boneXformAddr))->parent;

    const float* parentQuatSrc = (parentIdx >= 0) ? ::IdentityQuaternion : static_cast<const float*>(baseQuat);

    vec4f parentQ = load(parentQuatSrc);
    vec4f matrixQ = load(
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(static_cast<std::uint32_t>(boneXformAddr))->baseQuat);

    // 4013d6e4-4013d70c: vf13 = vf12 (x) vf11 = matrixQ (x) parentQ ; 4013d70c sqc2 vf13,0(sp)
    alignas(16) float firstProduct[4];  // sp+0x00
    vec4f q1 = matrixQ, q2 = parentQ;
    float s1 = q1.w, s2 = q2.w;
    float i1 = q1.x, j1 = q1.y, k1 = q1.z;
    float i2 = q2.x, j2 = q2.y, k2 = q2.z;
    vec4f result;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(firstProduct, result);

    alignas(16) float conjQuat[4];  // sp+0x10
    vec4f conjugate = load(firstProduct);
    conjugate.x = -conjugate.x;
    conjugate.y = -conjugate.y;
    conjugate.z = -conjugate.z;
    // conjugate.w unchanged (W lane masked out of the vmulbc)
    store(conjQuat, conjugate);

    alignas(16) float scratchQuat[4];  // sp+0x20 — the final multiplicand
    vec4f boneQ = load(boneQuat);
    q1 = boneQ;
    q2 = conjugate;
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(scratchQuat, result);

    std::memcpy(boneQuat, firstProduct, 16);

    // 4013d75c-64: at = 0x43360b60 -> f20.  That word IS bit-exactly the literal 182.04443f
    // (65536.0f/360.0f would be 0x43360b61, one ULP high).
    constexpr float DEG_TO_INT16 = 182.04443f;  // 0x43360B60

    alignas(16) float quatH[4];  // sp+0x30
    int16_t headingAngle = static_cast<int16_t>(-static_cast<int32_t>(heading * DEG_TO_INT16));
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatH, headingAngle, ::YUnitVector);

    boneQ = load(boneQuat);
    vec4f quatHV = load(quatH);
    q1 = quatHV;
    q2 = boneQ;
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(boneQuat, result);

    alignas(16) float quatP[4];  // sp+0x40
    int16_t pitchAngle = static_cast<int16_t>(-static_cast<int32_t>(-pitch * DEG_TO_INT16));
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatP, pitchAngle, ::XUnitVector);

    // 4013d808-4013d830: boneQuat = quatP (x) boneQuat
    boneQ = load(boneQuat);
    vec4f quatPV = load(quatP);
    q1 = quatPV;
    q2 = boneQ;
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(boneQuat, result);

    alignas(16) float quatB[4];  // sp+0x50
    int16_t bankAngle = static_cast<int16_t>(-static_cast<int32_t>(bank * DEG_TO_INT16));
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatB, bankAngle, ::ZUnitVector);

    // 4013d868-4013d890: boneQuat = quatB (x) boneQuat
    boneQ = load(boneQuat);
    vec4f quatBV = load(quatB);
    q1 = quatBV;
    q2 = boneQ;
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(boneQuat, result);

    // 4013d894 lqc2 vf11,0(s1)=boneQuat (FIRST) ; 4013d898 lqc2 vf12,0(s0)=sp+0x20 (SECOND),
    // used VERBATIM — no conjugate.  4013d89c-4013d8c4: boneQuat = scratch (x) boneQuat.
    // 4013d8c4 is the last instruction before the epilogue at 4013d8c8: there is NO final normalize.
    boneQ = load(boneQuat);
    vec4f scratchV = load(scratchQuat);
    q1 = scratchV;
    q2 = boneQ;
    s1 = q1.w;
    s2 = q2.w;
    i1 = q1.x;
    j1 = q1.y;
    k1 = q1.z;
    i2 = q2.x;
    j2 = q2.y;
    k2 = q2.z;
    result.x = s1 * i2 + i1 * s2 + j1 * k2 - k1 * j2;
    result.y = s1 * j2 + j1 * s2 + k1 * i2 - i1 * k2;
    result.z = s1 * k2 + k1 * s2 + i1 * j2 - j1 * i2;
    result.w = s1 * s2 - i1 * i2 - j1 * j2 - k1 * k2;
    store(boneQuat, result);
}
}  // namespace gamecore
