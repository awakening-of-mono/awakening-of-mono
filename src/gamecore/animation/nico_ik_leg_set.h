#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../nico/nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "col_2bone_ik_param_struct.h"

namespace manager {
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
}

namespace gamecore {

extern int DldSysUndefSymbol;  // the DldSysUndefSymbol word (link_globals.cpp)

// Exact port of nico_IK_legSetLower (RETAIL GAMECORE 0x4013AF38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135968 -- retail appends the per-bone class stores (+0x320/+0x324/+0x328)
// UPGRADED: mods -- nico_IK_legSetLower is hookable
inline void nico_IK_legSetLower(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_IK_legSetLower, ikParam);
    using namespace vu0;

    const ::manager::MotIkCtrlWork* const param = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam);
    const float* const kIdentityQuaternion = ::IdentityQuaternion;
    // kZUnitVector / kYUnitVector likewise. Their baked operands (0x33070 / 0x33060) are +0x10
    // stale; shifted they are ZUnitVector 0x33060 and YUnitVector 0x33050.
    uint8_t* const kZUnitVector = reinterpret_cast<uint8_t*>(const_cast<float*>(::ZUnitVector));
    uint8_t* const kYUnitVector = reinterpret_cast<uint8_t*>(const_cast<float*>(::YUnitVector));
    const float angleSrc = ::nicoIkLegAngleSum();                                   // 40135990
    uint8_t* const kQuatPre = reinterpret_cast<uint8_t*>(::nicoIkLegLowerQuat());   // 401359b8
    uint8_t* const kQuatPost = reinterpret_cast<uint8_t*>(::nicoIkLegParentRot());  // 40135ae4

    // Stack frame: 96 bytes
    vec4f sp_quat;    // sp+0
    vec4f sp16_quat;  // sp+16
    vec4f sp32_quat;  // sp+32
    vec4f sp48_quat;  // sp+48

    const ::manager::SkeletonRec* const struct_ptr =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(param->skeleton);  // 40135994 lw
    uint32_t index = static_cast<uint32_t>(param->nodeIndex);               // 4013599c
    uint8_t* baseQuat = reinterpret_cast<uint8_t*>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(struct_ptr->nodes)[index].baseQuat);  // 401359a0..b4

    ::kernel::RotQuaternionXExact(reinterpret_cast<float*>(&sp_quat), kIdentityQuaternion, -angleSrc);

    // quat multiply #1 (401359bc-401359ec): vf11 = *(sp), vf12 = *(kQuatPre)
    {
        vec4f vf11 = load(&sp_quat);
        vec4f vf12 = load(kQuatPre);
        store(&sp_quat, quat_mul(vf12, vf11));
    }

    // 401359f8 0x4b000147 vsubbc.x.w vf5,vf0,vf0 -> dest .x only: vf5.x = vf0.x - vf0.w = -1.0f
    // 401359fc 0x4bc55ad8 vmulbc.xyz.x vf11,vf11,vf5 -> dest 1110, so W is PRESERVED. This is
    // the quaternion conjugate; the old whole-vector vmulbc_x negated W as well.
    {
        vec4f vf11 = load(baseQuat);
        const float vf5x = VF00.x - VF00.w;  // -1.0f
        vf11.x *= vf5x;
        vf11.y *= vf5x;
        vf11.z *= vf5x;
        store(&sp32_quat, vf11);
    }

    // quat multiply #2 (40135a04-40135a34): vf11 = *(sp+32), vf12 = *(sp)
    {
        vec4f vf11 = load(&sp32_quat);
        vec4f vf12 = load(&sp_quat);
        store(&sp32_quat, quat_mul(vf12, vf11));
    }

    // 40135a3c-40135a74: quaternion -> (2*xy-ish) basis row, every write dest-masked.
    vec4f vf4 = load(&sp32_quat);
    vec4f vf5 = vmul(vf4, vf4);                // 40135a40 vmul.xyzw
    vec4f vf6 = {vf4.y, vf4.z, vf4.w, vf4.x};  // 40135a44 vmr32.xyzw
    vec4f vf7 = vmul(vf6, vf4);                // 40135a48 vmul.xyzw
    vf6 = vec4f{vf6.y, vf6.z, vf6.w, vf6.x};   // 40135a4c vmr32.xyzw
    vec4f vf8 = vmul(vf6, vf4);                // 40135a50 vmul.xyzw
    vf6.z = VF00.z - vf5.x;                    // 40135a54 0x4a450184 vsubbc.z.x
    vf6.z = vf6.z - vf5.y;                     // 40135a58 0x4a453185 vsubbc.z.y
    vf6.y = vf7.y + vf7.w;                     // 40135a5c 0x4a873983 vaddbc.y.w
                                               //   dest .y, bc .w -> vf7.y + vf7.w
    vf6.x = vf8.x - vf8.y;                     // 40135a60 0x4b084185 vsubbc.x.y
    vf6.w = VF00.w - VF00.w;                   // 40135a64 0x4a2001ac vsub.w   -> 0.0f
    vf5.w = VF00.w + VF00.w;                   // 40135a68 0x4a200168 vadd.w   -> 2.0f
    vf6.x *= vf5.w;                            // 40135a6c 0x4bc5319b vmulbc.xyz.w
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;
    vf6.z += VF00.w;         // 40135a70 0x4a403183 vaddbc.z.w (+1.0f)
    store(&sp48_quat, vf6);  // 40135a74

    ::kernel::GetDifferencialQuaternionWithNoRegularize(
        reinterpret_cast<float*>(&sp16_quat), reinterpret_cast<const float*>(&sp48_quat),
        reinterpret_cast<const float*>(kZUnitVector), reinterpret_cast<const float*>(kYUnitVector));

    // 40135a94-40135aa0: output = *(ikParam+4) + index*16
    uint8_t* output_addr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(param->localQuats)) + (index << 4);

    // quat multiply #3 (40135aa4-40135ad4): vf11 = *(s0), vf12 = *(sp+16)
    {
        vec4f vf11 = load(baseQuat);
        vec4f vf12 = load(&sp16_quat);
        store(output_addr, quat_mul(vf12, vf11));
    }

    // quat multiply #4 (40135af0-40135b20): vf11 = *(output), vf12 = *(kQuatPost).
    // 40135ad8-40135aec recompute the same output address; the constant here is the 0x6480
    // cell, NOT the 0x6470 one used by multiply #1.
    {
        vec4f vf11 = load(output_addr);
        vec4f vf12 = load(kQuatPost);
        store(output_addr, quat_mul(vf12, vf11));
    }

    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(param->characterObj));
    const uint8_t* const tagPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(param->typeParameterRef);
    const uint32_t tag = *reinterpret_cast<const uint32_t*>(tagPtr);
    uint32_t entry = 0;
    if ((tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0)
        entry = *reinterpret_cast<const uint32_t*>(tagPtr - (tag & ::kernel::ps2mem::kBackRefOffsetMask));
    uint32_t bone = 0;
    if (entry != 0 && entry != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(entry);
        bone = sheet->dataAdrs + ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                     sheet->type->recordSize;
    }
    const uint32_t idx = static_cast<uint32_t>(param->nodeIndex);
    *::kernel::ps2mem::ps2ptr<float>(static_cast<const uint32_t>(cc->ikNodeInterpFrames) + idx * 4u) =
        ::kernel::ps2mem::ps2ptr<::gamecore::Col2BoneIKParam>(bone)->settleTime;
    *::kernel::ps2mem::ps2ptr<float>(static_cast<const uint32_t>(cc->ikNodeInterpWeights) + idx * 4u) = 1.0f;
    std::memcpy(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const uint32_t>(cc->ikNodeTargetQuaternions) + (idx << 4)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(param->localQuats + (idx << 4)), 16);
}

// Exact port of nico_IK_legSetLowerFit (RETAIL GAMECORE 0x4013B1C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135B40 -- character class offsets
// UPGRADED: mods -- nico_IK_legSetLowerFit is hookable
inline void nico_IK_legSetLowerFit(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_IK_legSetLowerFit, ikParam);
    using namespace vu0;

    const ::manager::MotIkCtrlWork* const param = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam);
    // Stack frame: 112 bytes
    vec4f sp_quat;    // sp+0
    vec4f sp16_quat;  // sp+16
    vec4f sp32_axis;  // sp+32
    vec4f sp48_quat;  // sp+48

    // Get character/player state
    ::manager::CharacterClass* state =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(param->characterObj));

    int32_t idx = static_cast<int32_t>(nicoIkLegId);  // 40135b70
    const ::manager::MotionIkInfo* const leg_base =
        &::kernel::ps2mem::ps2ptr<::manager::MotionIkInfo>(static_cast<std::uint32_t>(state->ikInfos))[idx];
    const std::int32_t* s2_quat_ptr = leg_base->currentQuat;

    // VU0: Quaternion to axis-angle conversion
    // Load quaternion from s2_quat_ptr
    vec4f vf4 = load(s2_quat_ptr);

    // vmul.xyzw vf5,vf4,vf4 — square all components
    vec4f vf5 = vmul(vf4, vf4);

    // vmr32.xyzw vf6,vf4 — rotate: xyzw -> yzwx
    vec4f vf6 = {vf4.y, vf4.z, vf4.w, vf4.x};

    // vmul.xyzw vf7,vf6,vf4
    vec4f vf7 = vmul(vf6, vf4);

    // vaddbc.z.y vf6,vf0,vf7 → vf6.z = 0 + vf7.y
    vf6.z = VF00.z + vf7.y;

    // vsubbc.z.w vf6,vf6,vf7 → vf6.z = vf6.z - vf7.w
    vf6.z -= vf7.w;

    // vsubbc.y.x vf6,vf0,vf5 → vf6.y = 0 - vf5.x
    vf6.y = VF00.y - vf5.x;

    // vsubbc.y.z vf6,vf6,vf5 → vf6.y = vf6.y - vf5.z
    vf6.y -= vf5.z;

    // 40135bb8 vaddbc.x.z vf6,vf7,vf7: vf6.x = vf7.x + vf7.z
    vf6.x = detail_vu0::vuAdd(vf7.x, vf7.z);

    // vsub.w vf6,vf0,vf0 → vf6.w = 0 - 0
    vf6.w = VF00.w - VF00.w;

    // vadd.w vf5,vf0,vf0 → vf5.w = 1 + 1 = 2
    vf5.w = VF00.w + VF00.w;

    // vmulbc.xyz.w vf6,vf6,vf5 → vf6.xyz *= vf5.w
    vf6.x *= vf5.w;
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;

    // vaddbc.y.w vf6,vf6,vf0 → vf6.y += 1.0
    vf6.y += VF00.w;

    store(&sp32_axis, vf6);

    // Load angle from leg_base+0xC0 (192) and negate
    float neg_angle = -*reinterpret_cast<const float*>(&leg_base->angle);

    ::kernel::SetQuaternionByAxisRotateVWithNoRegularizeRadian(reinterpret_cast<float*>(&sp16_quat),
                                                               reinterpret_cast<const float*>(&sp32_axis),
                                                               neg_angle);  // 40135bdc, f12 = neg.s in the delay slot

    store(&sp_quat, quat_mul(load(s2_quat_ptr), load(&sp16_quat)));  // 40135c04

    // Get another quaternion pointer from leg_base+0x90 (144)
    const float* leg_quat2 = leg_base->childNodeQuat;

    store(&sp_quat, quat_mul(load(leg_quat2), load(&sp_quat)));  // 40135c3c

    // Complex pointer chase to get skeleton quaternion
    const ::manager::SkeletonRec* const struct_ptr = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(param->skeleton);
    // 40135c58: the skeleton's +0x24 array is indexed by the leg id, 0x40 per entry.
    const ::manager::SkeletonOptionNode* const ptr1 =
        &::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(struct_ptr->ikNodes)[nicoIkLegId];

    const ::manager::SkeletonNode* const skel_ptr =
        &::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(struct_ptr->nodes)[ptr1->parentId];

    uint8_t* output_base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->quats));
    uint32_t bone_idx = static_cast<uint32_t>(skel_ptr->parent);
    uint32_t bone_offset = bone_idx << 4;  // * 16
    uint8_t* bone_quat_ptr = output_base + bone_offset;

    // VU0: Load bone quaternion, negate XYZ
    vec4f vf11_c = load(bone_quat_ptr);
    vec4f vf5_neg = vmulbc_xyz_x(vf11_c, vsubbc_w(VF00, VF00));  // 40135c8c/90: xyz * (0 - 1), w kept
    store(&sp48_quat, vf5_neg);

    // Compute output address
    uint32_t out_idx = static_cast<uint32_t>(param->nodeIndex);
    uint8_t* out_base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->localQuats));
    uint8_t* output_addr = out_base + (out_idx << 4);

    store(output_addr, quat_mul(load(&sp_quat), load(&sp48_quat)));  // 40135cc8
}

// Exact port of nico_IK_legAddSubPosition (RETAIL GAMECORE 0x4013BA88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401362F8 -- the result cell is the retail .bss +0x69D0
// UPGRADED: mods -- nico_IK_legAddSubPosition is hookable
inline void nico_IK_legAddSubPosition(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_IK_legAddSubPosition, ikParam);
    using namespace vu0;

    const ::manager::MotIkCtrlWork* const param = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam);
    uint8_t* const outPos = reinterpret_cast<uint8_t*>(::nicoIkLegPos());

    alignas(16) uint8_t optionQuat[16];
    alignas(16) uint8_t scaledBonePos[16];

    uint8_t* const s0_char = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->characterObj));
    const float* const posBase = ::manager::GetLayoutClass(s0_char)->scale;
    const int32_t mode = param->nodeIndex;

    if (mode > 0 && (mode & ::manager::kMotionOptionNode) != 0) {
        ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(s0_char);
        ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(
            optionQuat, outPos, charClass, static_cast<std::int32_t>(mode & ~::manager::kMotionOptionNode), 0);
        return;
    }
    // 0x4013BB18 / 1C: the bone table is the word at (+0x10)+8.
    const ::manager::SkeletonNode* const boneTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(param->skeleton)->nodes);
    vec4f vf5 = load(boneTable[mode].localOffset);
    vf5 = vmove_xyz(vf5, vmul(vf5, load(posBase)));  // vmul.xyz: vf5.w survives
    store(scaledBonePos, vf5);
    uint8_t* const quatArray = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->localQuats));
    const vec4f vf8 = load(outPos);
    const vec4f vf18 = vmove_w(load(scaledBonePos), VF00);
    vec4f r0, r1, r2;
    quat_matrix_rows(load(quatArray + (static_cast<uint32_t>(mode) << 4)), r0, r1, r2);
    store(outPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));
}

// Exact port of nico_IK_legGetUpper (RETAIL GAMECORE 0x4013BBE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40136448 -- the result and its mirror are the retail .bss cells +0x69D0 / +0x6A00
// UPGRADED: mods -- nico_IK_legGetUpper is hookable
inline void* nico_IK_legGetUpper(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_IK_legGetUpper, ikParam);
    using namespace vu0;

    const ::manager::MotIkCtrlWork* const param = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam);
    uint8_t* const outPos = reinterpret_cast<uint8_t*>(::nicoIkLegPos());
    uint8_t* const outMirror = reinterpret_cast<uint8_t*>(::nicoIkLegMirror());

    alignas(16) uint8_t optionQuat[16];
    alignas(16) uint8_t scaledBonePos[16];

    uint8_t* const s0_char = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->characterObj));
    const float* const posBase = ::manager::GetLayoutClass(s0_char)->scale;
    const int32_t mode = param->nodeIndex;

    if (mode > 0 && (mode & ::manager::kMotionOptionNode) != 0) {
        ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(s0_char);
        ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(
            optionQuat, outPos, charClass, static_cast<std::int32_t>(mode & ~::manager::kMotionOptionNode), 0);
    } else {
        const ::manager::SkeletonNode* const boneTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
            ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(param->skeleton)->nodes);
        vec4f vf5 = load(boneTable[mode].localOffset);
        vf5 = vmove_xyz(vf5, vmul(vf5, load(posBase)));  // vmul.xyz: vf5.w survives
        store(scaledBonePos, vf5);
        uint8_t* const quatArray = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(param->localQuats));
        const vec4f vf8 = load(outPos);
        const vec4f vf18 = vmove_w(load(scaledBonePos), VF00);
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quatArray + (static_cast<uint32_t>(mode) << 4)), r0, r1, r2);
        store(outPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));
    }

    // GPR `lq`/`sq`: a 16-byte bit move.
    {
        const uint32_t* const src = reinterpret_cast<const uint32_t*>(outPos);
        uint32_t* const dst = reinterpret_cast<uint32_t*>(outMirror);
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
    }
    return outPos;
}

}  // namespace gamecore
