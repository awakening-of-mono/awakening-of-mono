#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "player_common_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402ABC88
}

namespace gamecore {

inline void player_setGripHangPointGeometry(uint8_t* playerObj, uint8_t* hangWork);  // player_hang_point_geometry.h

// Exact port of nico_setPlayerGripPoint (RETAIL GAMECORE 0x4017B930)
// UPGRADED: mods -- nico_setPlayerGripPoint is hookable
inline void nico_setPlayerGripPoint(void* playerObj) {
    AOM_MOD_HOOK(nico_setPlayerGripPoint, playerObj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(playerObj));  // 4017b93c/940
    player_setGripHangPointGeometry(static_cast<uint8_t*>(playerObj),
                                    reinterpret_cast<uint8_t*>(&aiWork->hangPointWork));  // 4017b950/954
}

// Exact port of nico_player_pendulum_HandEffector (RETAIL GAMECORE 0x40191AA8)
// UPGRADED: mods -- nico_player_pendulum_HandEffector is hookable
// Preview has an unrelated mid-function body at that address.  a0 is BYTE-addressed
// (lw 0(s2) / lw 16(s2) / lw 20(s2), matrix at s2+0x70).  The .bss cells are retail sect 11
// +0x7C90 / +0x7CB0 / +0x7CE4, held by gPlayerColfitBlock (base +0x7C90).
inline void nico_player_pendulum_HandEffector(void** params) {
    AOM_MOD_HOOK(nico_player_pendulum_HandEffector, params);
    using namespace vu0;

    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;
    uint8_t* const g7c90 = bss + (0x7C90 - kBlockBase);
    uint8_t* const g7cb0 = bss + (0x7CB0 - kBlockBase);
    uint32_t* const g7ce4 = reinterpret_cast<uint32_t*>(bss + (0x7CE4 - kBlockBase));

    uint8_t* const s2 = reinterpret_cast<uint8_t*>(params);  // daddu s2,a0,zero @0x40191abc

    // @0x40191ad4: lw s1,0(s2)   -> the object handle
    // @0x40191ad8: lw a3,20(s2)  -> the bone word, at BYTE +0x14
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(s2);
    uint32_t obj = ik->characterObj;
    uint32_t boneWord = static_cast<uint32_t>(ik->nodeIndex);

    // Frame is 64 bytes (addiu sp,sp,-64); the callee writes sp+0 and the mat4 result is stored
    // to sp+0x10 (addiu v0,sp,16 @0x40191ae8).  Neither is read again in this function.
    alignas(16) uint8_t stackBuf[64];

    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(stackBuf), reinterpret_cast<float*>(g7c90),
                                                   static_cast<int>(obj), static_cast<int32_t>(boneWord), 1);

    // @0x40191ae4: addiu v1,s2,112 -- the 4x4 matrix lives at s2+0x70 (byte offset).
    uint8_t* objBytes = s2 + 0x70;
    vec4f row0 = load(objBytes + 0x00);
    vec4f row1 = load(objBytes + 0x10);
    vec4f row2 = load(objBytes + 0x20);
    vec4f row3 = load(objBytes + 0x30);

    // @0x40191aec: lqc2 vf8,0(s0) -- the input vector global.
    vec4f inputVec = load(g7c90);

    vec4f acc = vmulabc_x(row0, inputVec);
    acc = vmaddabc_y(acc, row1, inputVec);
    acc = vmaddabc_z(acc, row2, inputVec);
    vec4f result = vmaddbc_w(acc, row3, inputVec);

    // @0x40191b10: sqc2 vf10,0(v0) with v0 = sp+0x10.
    store(stackBuf + 0x10, result);

    // @0x40191b14: jal GetLayoutClass, delay slot daddu a0,s1,zero -> a0 = *(p+0x00)
    ::manager::LayoutClass* playerWork =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // @0x40191b20: lw v1,292(v0); @0x40191b28: beq v1,zero,0x40191b80
    uint32_t* flagPtr = reinterpret_cast<uint32_t*>(&playerWork->hasGeometryPointer);
    if (*flagPtr == 0) {
        *g7ce4 = 0;  // @0x40191b84: sw zero,31972(v0)
        return;
    }

    // @0x40191b30: lw s1,16(s2) -- the work pointer, at BYTE +0x10.
    // @0x40191b34: lw s0,20(s2) -- the same +0x14 word again.
    uint32_t work = ik->skeleton;

    // @0x40191b1c lui a1,0xfffe + @0x40191b2c ori a1,a1,0xffff -> the mask is 0xFFFEFFFF,
    // applied by @0x40191b3c `and s0,s0,a1` in the delay slot of the second call.
    uint32_t masked = static_cast<uint32_t>(ik->nodeIndex) & ~::manager::kMotionOptionNode;

    // @0x40191b38: jal GetLayoutClass a SECOND time.  a0 was latched at 0x40191b24 from the
    // ORIGINAL s1, i.e. *(p+0x00), before s1 was overwritten at 0x40191b30.
    ::manager::LayoutClass* playerWork2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // 0x40191B40 `lw a0,36(s1)`: the bone-matrix base is *(work + 0x24), not *(work + 0x00).
    uint32_t boneArrayBase = reinterpret_cast<const ::manager::SkeletonRec*>(static_cast<uintptr_t>(work))->ikNodes;
    const float* bonePtr =
        reinterpret_cast<const ::manager::SkeletonOptionNode*>(static_cast<uintptr_t>(boneArrayBase) + (masked << 6))
            ->localOffset;

    // @0x40191b5c: lqc2 vf5,0(s0)
    vec4f scaleVec = load(bonePtr);

    // @0x40191b4c: addiu v0,v0,144 on the SECOND call's return; @0x40191b60: lqc2 vf6,0(v0)
    vec4f dirVec = load(playerWork2->scale);

    // @0x40191b64: vmul.xyz vf5,vf5,vf6 -- the unwritten .w lane of the destination (vf5, loaded
    // from bonePtr) is left untouched.
    vec4f scaledDir;
    scaledDir.x = scaleVec.x * dirVec.x;
    scaledDir.y = scaleVec.y * dirVec.y;
    scaledDir.z = scaleVec.z * dirVec.z;
    scaledDir.w = scaleVec.w;

    // @0x40191b68: sqc2 vf5,0(v1) with v1 = g7cb0
    store(g7cb0, scaledDir);

    // @0x40191b78: sw v0,31972(a0) with v0 = 1
    *g7ce4 = 1;
}

// Exact port of solveTwoBoneIK (RETAIL GAMECORE 0x40190718)
// Name invented: not in the binary
// UPGRADED: mods -- solveTwoBoneIK is hookable
inline float solveTwoBoneIK(void* ikChain, void* posQuad, void* unused_a2, void* segUpper, void* segLower,
                            std::int32_t negate) {
    AOM_MOD_HOOK(solveTwoBoneIK, ikChain, posQuad, unused_a2, segUpper, segLower, negate);
    // Section 11 (NOBITS) note and the 0x7Cxx cell reading live on
    // nico_player_pendulum_Shoulder below; this function touches no bss.
    const std::uint32_t* const chain = reinterpret_cast<const std::uint32_t*>(ikChain);  // s1

    // 0x4019074c-5c: the joint position quad -- *(a0+8) + (*(a0+0x14) << 6) + 0x30.
    const std::uint32_t index = chain[5];  // *(a0+0x14)
    const float* const jointPos = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(chain[2]) + (index << 6) + 0x30));  // v1

    // ---- 0x40190760-6c: delta = posQuad - jointPos, .xyz only; .w keeps posQuad's w --------
    const vec4f targetV = load(posQuad);
    float delta[4];
    store(delta, vmove_xyz(targetV, vsub(targetV, load(jointPos))));

    // ---- 0x40190770-c0: three squared lengths (vmul.xyz, vaddbc.x.y, vaddbc.x.z), sqrt.s ----
    const float upperLenSq = dot3(load(segUpper), load(segUpper));
    const float upperLen = ::vu0::ps2_sqrt(upperLenSq);  // |segUpper|
    const float lowerLenSq = dot3(load(segLower), load(segLower));
    const float lowerLen = ::vu0::ps2_sqrt(lowerLenSq);  // |segLower|
    const float reachSq = dot3(load(delta), load(delta));
    float f20 = ::vu0::ps2_sqrt(reachSq);  // reach

    // ---- 0x401907c4-828: the law-of-cosines pair -------------------------------------------
    float f21 = 0.0f;                                             // 401907c8
    float upperAngle = 0.0f;                                      // 401907d4 (delay)
    if (f20 < ::vu0::ps2_fadd(upperLen, lowerLen)) {              // 401907c4/cc/d0
        f20 = ::vu0::ps2_fadd(f20, f20);                          // 401907d8
        const float denomLower = ::vu0::ps2_fmul(f20, lowerLen);  // 401907e0
        const float firstAcos = ::kernel::iosGetACosfExact(::vu0::ps2_div(
            ::vu0::ps2_fsub(::vu0::ps2_fadd(reachSq, lowerLenSq), upperLenSq), denomLower));  // 401907dc/e4/f0/f4
        const float denomUpper = ::vu0::ps2_fmul(f20, upperLen);                              // 401907f8 (delay)
        const float secondAcos = ::kernel::iosGetACosfExact(::vu0::ps2_div(
            ::vu0::ps2_fsub(::vu0::ps2_fadd(reachSq, upperLenSq), lowerLenSq), denomUpper));  // 401907fc/800/80c/810
        f21 = firstAcos;                                                                      // 40190814 (delay)
        upperAngle = secondAcos;                                                              // 40190818
        f21 = ::vu0::ps2_fadd(upperAngle, f21);                                               // 40190820 (delay)
        if (negate != 0) {                                                                    // 4019081c
            upperAngle = -upperAngle;                                                         // 40190824
            f21 = -f21;                                                                       // 40190828
        }
    }

    // ---- 0x40190830-50: normalize delta (vmulq.xyz -- .w survives and IS read below) -------
    float ndir[4];
    {
        const vec4f vf5 = {delta[0], delta[1], delta[2], delta[3]};
        vec4f vf7 = vmul(vf5, vf5);           // 40190834
        vec4f ACC = vmulabc_x(VF00, vf7);     // 40190838
        ACC = vmaddabc_y(ACC, VF00, vf7);     // 4019083c
        vf7 = vmaddbc_z(ACC, VF00, vf7);      // 40190840
        const float Q = vrsqrt(1.0f, vf7.w);  // 40190844/48
        vec4f out = vmulq(vf5, Q);            // 4019084c (.xyz)
        out.w = vf5.w;                        // mask keeps .w
        store(ndir, out);                     // 40190850
    }

    // ---- 0x40190854-74: conjugate the chain's second quaternion into sp+0x30 ----------------
    float conjQuat[4];
    {
        const float* const src = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<std::uintptr_t>(chain[3]) + (index << 4)));  // *(a0+0xC)
        vec4f vf11 = {src[0], src[1], src[2], src[3]};                                          // 40190868
        const vec4f vf5 = vsubbc_w(VF00, VF00);                                                 // 4019086c: -1
        vf11 = vmulbc_xyz_x(vf11, vf5);                                                         // 40190870: .w kept
        store(conjQuat, vf11);                                                                  // 40190874
    }

    float rotated[4];
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(conjQuat), r0, r1, r2);                 // 40190880..401908dc
        store(rotated, mat4_mul_vec4(r0, r1, r2, VF00, load(ndir)));  // 401908e0..f0
    }

    // ---- 0x401908f4-90c: the shortest-arc differential toward the rotated direction ---------
    // a2 = ZUnitVectorInv by NAME (sym 614); the decoded 0x400351D0 is +0x30 stale and is
    // YUnitPoint in the retail KERNEL table.
    float diffQuat[4];
    ::kernel::GetDifferencialQuaternionWithNoRegularize(
        diffQuat,                                                                   // a0
        rotated,                                                                    // a1
        ::ZUnitVectorInv,                                                           // a2
        reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikChain)->fallbackAxis);  // a3

    // ---- 0x40190910-50: stored = quat_mul(diffQuat, stored) --------------------------------
    float* const boneQuat = ::kernel::ps2mem::ps2ptr<float>(
        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(chain[1]) + (chain[5] << 4)));  // *(a0+4)
    {
        const vec4f vf11 = load(boneQuat);      // 40190920
        const vec4f vf12 = load(diffQuat);      // 40190924
        store(boneQuat, quat_mul(vf12, vf11));  // 40190928-50
    }

    ::kernel::RotQuaternionXExact(boneQuat, boneQuat, upperAngle);

    return f21;  // 40190970
}

// Exact port of nico_player_pendulum_Shoulder (RETAIL GAMECORE 0x40191BA0)
// UPGRADED: mods -- nico_player_pendulum_Shoulder is hookable
inline void nico_player_pendulum_Shoulder(void* ikChain) {
    AOM_MOD_HOOK(nico_player_pendulum_Shoulder, ikChain);
    // 0x7CC0 / 0x7CD0 are the quads nico_player_colfit_GetLower / GetUpper write; 0x7CE0 is a
    // float written here by `swc1`.
    extern std::uint32_t gPlayerColfitBlock[];
    std::uint8_t* const bss = reinterpret_cast<std::uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    // 0x40191bb4/b8: gate on the bss flag.  The delay slot's `lw a0,0(s0)` is dead when the
    // branch is taken, so returning first is behaviourally identical.
    if (*reinterpret_cast<std::uint32_t*>(bss + (0x7CE4 - kBlockBase)) == 0) {
        return;
    }

    // 0x40191bbc `lw a0,0(s0)` then 0x40191bc0 GetLayoutClass -- the same jal target HandEffector
    // above calls twice.
    void* const layoutClass = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(*reinterpret_cast<std::uint32_t*>(ikChain))));

    // 0x40191bc8/bcc/bd0: GetGeometryPointerPosition(sp, layoutClass + 0xC0).
    alignas(16) float geoPos[4];
    ::manager::GetGeometryPointerPosition(geoPos, &static_cast<::manager::LayoutClass*>(layoutClass)->geometryPointer);

    // 0x40191bd8 `lq v0,0(sp)` + 0x40191c00 `sq v0,16(sp)`: one 128-bit copy into the second
    // stack slot, performed in the call's delay slot and therefore BEFORE the callee runs.
    // a1 (0x40191bf4 `addiu a1,sp,16`) points at exactly this copy.
    alignas(16) std::uint64_t posQuad[2];
    posQuad[0] = reinterpret_cast<const std::uint64_t*>(geoPos)[0];
    posQuad[1] = reinterpret_cast<const std::uint64_t*>(geoPos)[1];

    // 0x40191bfc: six arguments, float return in f0.
    const float result = solveTwoBoneIK(ikChain, posQuad,
                                        bss + (0x7C90 - kBlockBase),  // a2, never read
                                        bss + (0x7CD0 - kBlockBase),  // a3 = &g7cd0
                                        bss + (0x7CC0 - kBlockBase),  // t0 = &g7cc0
                                        0);                           // t1 = 0

    // 0x40191c08 `swc1 f0,31968(v0)`.
    *reinterpret_cast<float*>(bss + (0x7CE0 - kBlockBase)) = result;
}
}  // namespace gamecore
