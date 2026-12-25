#pragma once
#include "../nico/nico_common_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — nico_IK_getParentPoint's source
#include "../../manager/character/character_class_struct.h"
#include "pin_attack_ik_work_node_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../kernel/isys/xff_import_backend.h"

namespace manager {
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
}

namespace manager {
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);  // MANAGER 0x4026F968
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // MANAGER 0x40237548
}

namespace kernel {
inline void StabilizeToYRotQuaternion(float* quat);
}  // KERNEL 0x40010168

namespace gamecore {

// Forward declarations for IK callees (variadic placeholder replacements):
//   spatialTargetTransform (0x40134610) - src/gamecore/ai/spatial_target_transform.h
//   entityPerFrameUpdate (0x401331d0) - src/gamecore/collision/refine_ray_collision.h
void spatialTargetTransform(const vu0::vec4f* nodeQuat, vu0::vec4f* ioTargetPos, uint32_t* ikCtrlWords);
void entityPerFrameUpdate(::manager::MotIkCtrlWork* entity, int param2, uint32_t* updateData, const vu0::vec4f* inputQ,
                          const vu0::vec4f* inputT0, int param6);

extern int DldSysUndefSymbol;  // the DldSysUndefSymbol word (link_globals.cpp)

// Exact port of nico_IK_footPosCalc (RETAIL GAMECORE 0x4013A1C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40134CD0 -- character class offsets
// UPGRADED: mods -- nico_IK_footPosCalc is hookable
inline void nico_IK_footPosCalc(::manager::MotIkCtrlWork* ikParam) {
    AOM_MOD_HOOK(nico_IK_footPosCalc, ikParam);
    using namespace vu0;

    // Stack frame: 80 bytes
    alignas(16) uint8_t sp[16];       // sp+0
    alignas(16) uint8_t footPos[16];  // sp+16

    // Get character pointer and bone index from IK parameter block
    // `lw s0,0(s1)` -- 4-byte field; was an 8-byte host read (uint8_t**).
    uint8_t* s0_char = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ikParam->characterObj));
    uint32_t s1_bone_idx = ikParam->nodeIndex;

    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(sp), reinterpret_cast<float*>(footPos),
                                                   static_cast<int>(reinterpret_cast<uintptr_t>(s0_char)),
                                                   static_cast<int32_t>(s1_bone_idx), 1);

    // Reload bone index and get skeleton data - jal 0x400419e0, a0=s0_char
    int32_t s2_bone_idx = static_cast<int32_t>(ikParam->nodeIndex);
    ::manager::CharacterClass* v0_skeleton = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(s0_char));

    PinAttackIkWorkNode* a1_bone_data = nullptr;

    const uint32_t pinAttackIk = ::kernel::xff_import::resolveImport("CharIkTypeDef_PINATTACKIK");
    if (pinAttackIk != 0) {
        if (v0_skeleton->workModuleDefs[1] == static_cast<int>(::kernel::xff_import::rd32(pinAttackIk))) {
            uint32_t clean_idx = s2_bone_idx & ~::manager::kMotionOptionNode;
            uint32_t bone_offset = clean_idx << 6;
            void* skel_bone_list = ::kernel::ps2mem::ps2ptr<void>(v0_skeleton->workModules[1]);
            a1_bone_data =
                reinterpret_cast<PinAttackIkWorkNode*>(reinterpret_cast<uint8_t*>(skel_bone_list) + bone_offset);
        }
    }

    bool t1_placement_valid = true;

    if (a1_bone_data != nullptr) {  // 40134d60 beq a1,zero skips the default-init block too
        float* height_ptr = &a1_bone_data->blendTimer;
        float f1_delta_height = *height_ptr;

        if (f1_delta_height >= 0.0f) {  // 40134d74 c.ole.s f2(=0),f1
            float* base_height_ptr = &a1_bone_data->blendTime;
            float f0_base_height = *base_height_ptr;

            if (f0_base_height > 0.0f) {
                float f0_time_constant = gcGlobal()->gameDelta;  // gcGlobalVar+0x180 (0x40134d90)
                f1_delta_height -= f0_time_constant;
                *height_ptr = f1_delta_height;  // 40134da0, the bc1f delay slot

                if (f1_delta_height > 0.0f) {
                    float f0_ratio = ::vu0::ps2_div(f1_delta_height, *base_height_ptr);

                    vec4f vf7;
                    vf7.x = f0_ratio;

                    vec4f vf5 = load(a1_bone_data->footPos);
                    vec4f vf6 = load(footPos);

                    vec4f vf8;
                    vf8.w = VF00.w - vf7.x;  // vsubbc.w.x vf8,vf0,vf7

                    vec4f acc = vmulbc_x(vf5, vf7);   // vmulabc.xyz.x ACC,vf5,vf7
                    vec4f temp = vmulbc_w(vf6, vf8);  // vmaddbc.xyz.w vf5,vf6,vf8
                    vf5.x = acc.x + temp.x;
                    vf5.y = acc.y + temp.y;
                    vf5.z = acc.z + temp.z;

                    store(a1_bone_data->footPos, vf5);

                    a1_bone_data->footPos[3] = 1.0f;
                    t1_placement_valid = false;

                    vec4f result = load(a1_bone_data->footPos);
                    store(footPos, result);
                }
            }
        }

        if (t1_placement_valid) {
            vec4f footPosVec = load(footPos);
            store(a1_bone_data->footPos, footPosVec);

            vec4f zero = load(::ZeroVector);
            store(a1_bone_data->footVel, zero);

            a1_bone_data->blendTime = -1.0f;
            a1_bone_data->blendTimer = -1.0f;
        }
    }

    // Resolve second-level packed pointer from ikParam+0x18
    uint8_t* v1_context = ::kernel::ps2mem::ps2ptr<uint8_t>(ikParam->typeParameterRef);  // 40134e18 lw
    uint32_t v0_flags = *reinterpret_cast<uint32_t*>(v1_context);
    uint32_t* a2_collider = nullptr;

    uint32_t offset_mask = v0_flags & ::kernel::ps2mem::kBackRefOffsetMask;
    if (offset_mask != 0) {
        // 0x40134E3C `lw v1,0(v0)`, then 0x40134E54/58 `lw a1,8(v1)` / `lw a0,16(v1)`: all 4 bytes.
        const uint32_t context_entry = *reinterpret_cast<const uint32_t*>(v1_context - offset_mask);

        // 0x40134E48 `lw v0,12180(a2)` -- the DldSysUndefSymbol word again, 0x40134E4C `beq`.
        if (context_entry != 0 && context_entry != static_cast<uint32_t>(DldSysUndefSymbol)) {
            const ::kernel::SheetHeader* const context_sheet =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(context_entry);
            const uint32_t mesh_base = context_sheet->dataAdrs;

            uint32_t mesh_idx =
                (v0_flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            uint32_t stride = context_sheet->type->recordSize;
            a2_collider = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(mesh_base + mesh_idx * stride));
        }
    }

    // Call IK update handler (jal 0x401331d0 = entityPerFrameUpdate)
    entityPerFrameUpdate(ikParam, 0, a2_collider, reinterpret_cast<const vu0::vec4f*>(sp),
                         reinterpret_cast<const vu0::vec4f*>(footPos), static_cast<int>(t1_placement_valid & 1));
}

// Exact port of nico_IK_footPosCalc_AimPositionXZ (PREVIEW GAMECORE 0x40135080):
// UPGRADED: mods -- nico_IK_footPosCalc_AimPositionXZ is hookable
inline void nico_IK_footPosCalc_AimPositionXZ(::manager::MotIkCtrlWork* ikCtrl) {
    AOM_MOD_HOOK(nico_IK_footPosCalc_AimPositionXZ, ikCtrl);
    unsigned char nodeQuat[16];
    unsigned char targetPos[16];

    // Calculate intermediate IK data
    // jal 0x40134610 = spatialTargetTransform(a0=sp, a1=sp+16, a2=ikCtrl)
    spatialTargetTransform(reinterpret_cast<const vu0::vec4f*>(nodeQuat), reinterpret_cast<vu0::vec4f*>(targetPos),
                           reinterpret_cast<uint32_t*>(ikCtrl));

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t ref = ikCtrl->typeParameterRef;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const uint32_t ref2 = (base != 0 && base != undef)
                              ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                              : 0u;
    const uint32_t mask2 = *ps2ptr<uint32_t>(ref2) & ::kernel::ps2mem::kBackRefOffsetMask;
    base = mask2 != 0 ? *ps2ptr<uint32_t>(ref2 - mask2) : 0u;
    const int typeParam = (base != 0 && base != undef)
                              ? static_cast<int>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                 ((*ps2ptr<uint32_t>(ref2) >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask) *
                                                     ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                              : 0;

    // Apply IK foot positioning
    // jal 0x401331d0 = entityPerFrameUpdate(a0=ikCtrl, a1=0, a2=typeParam, a3=nodeQuat, t0=targetPos, t1=1)
    entityPerFrameUpdate(ikCtrl, 0, reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(typeParam)),
                         reinterpret_cast<const vu0::vec4f*>(nodeQuat), reinterpret_cast<const vu0::vec4f*>(targetPos),
                         1);
}

// Exact port of nico_IK_footPosCalcLeafDirectConnect_AimPositionXZ (PREVIEW GAMECORE 0x401351A0):
// UPGRADED: mods -- nico_IK_footPosCalcLeafDirectConnect_AimPositionXZ is hookable
inline void nico_IK_footPosCalcLeafDirectConnect_AimPositionXZ(::manager::MotIkCtrlWork* ikCtrl) {
    AOM_MOD_HOOK(nico_IK_footPosCalcLeafDirectConnect_AimPositionXZ, ikCtrl);
    unsigned char nodeQuat[16];
    unsigned char targetPos[16];

    // Calculate intermediate IK data
    // jal 0x40134610 = spatialTargetTransform(a0=sp, a1=sp+16, a2=ikCtrl)
    spatialTargetTransform(reinterpret_cast<const vu0::vec4f*>(nodeQuat), reinterpret_cast<vu0::vec4f*>(targetPos),
                           reinterpret_cast<uint32_t*>(ikCtrl));

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t ref = ikCtrl->typeParameterRef;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const uint32_t ref2 = (base != 0 && base != undef)
                              ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                              : 0u;
    const uint32_t mask2 = *ps2ptr<uint32_t>(ref2) & ::kernel::ps2mem::kBackRefOffsetMask;
    base = mask2 != 0 ? *ps2ptr<uint32_t>(ref2 - mask2) : 0u;
    const int typeParam = (base != 0 && base != undef)
                              ? static_cast<int>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                 ((*ps2ptr<uint32_t>(ref2) >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask) *
                                                     ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                              : 0;

    // Apply IK foot positioning with mode=1 (leaf direct connection)
    // jal 0x401331d0 = entityPerFrameUpdate(a0=ikCtrl, a1=1, a2=typeParam, a3=nodeQuat, t0=targetPos, t1=1)
    entityPerFrameUpdate(ikCtrl, 1, reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(typeParam)),
                         reinterpret_cast<const vu0::vec4f*>(nodeQuat), reinterpret_cast<const vu0::vec4f*>(targetPos),
                         1);
}

// Exact port of nico_IK_legGetLower (RETAIL GAMECORE 0x4013A7B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401352C0 -- the four cells are the retail .bss +0x69D0 / +0x69F0 / +0x6A20 / +0x6A30
// UPGRADED: mods -- nico_IK_legGetLower is hookable
inline void nico_IK_legGetLower(::manager::MotIkCtrlWork* ikWork) {
    AOM_MOD_HOOK(nico_IK_legGetLower, ikWork);
    using namespace vu0;

    uint8_t* const gLegPos = reinterpret_cast<uint8_t*>(::nicoIkLegPos());
    uint8_t* const gLegDir = reinterpret_cast<uint8_t*>(::nicoIkLegDir());
    uint8_t* const gLegLower = reinterpret_cast<uint8_t*>(::nicoIkLegLowerQuat());
    uint8_t* const gParentRot = reinterpret_cast<uint8_t*>(::nicoIkLegParentRot());

    uint32_t* const scrWorkPtr = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(ikWork->characterObj));
    uint8_t* const posBase =
        reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(scrWorkPtr))) + 144;
    const int32_t mode = static_cast<int32_t>(ikWork->nodeIndex);

    // 112-byte frame; only these four quads are addressed.
    alignas(16) uint8_t optionQuat[16];
    alignas(16) uint8_t scaledBonePos[16];
    alignas(16) uint8_t parentZAxis[16];
    alignas(16) uint8_t sp48[16];

    // `blez` and the bit-16 test both jump to the else block, so the inverse path needs BOTH
    // mode > 0 and bit 16.  Guards both halves of the function.
    const bool inverse = (mode > 0) && ((mode & ::manager::kMotionOptionNode) != 0);

    if (inverse) {
        ::manager::CharacterClass* const charClass =
            ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(scrWorkPtr));
        ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(
            optionQuat, gLegPos, charClass, static_cast<std::int32_t>(mode & ~::manager::kMotionOptionNode), 0);
    } else {
        const ::manager::SkeletonNode* const boneTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
            ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(ikWork->skeleton)->nodes);
        vec4f vf5 = load(boneTable[static_cast<uint32_t>(mode)].localOffset);
        const vec4f vf6 = load(posBase);
        vf5 = vmove_xyz(vf5, vmul(vf5, vf6));  // vmul.xyz: vf5.w survives
        store(scaledBonePos, vf5);
        uint8_t* const quatArray = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikWork->localQuats));
        const vec4f vf8 = load(gLegPos);
        vec4f vf18 = vmove_w(load(scaledBonePos), VF00);
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quatArray + (static_cast<uint32_t>(mode) << 4)), r0, r1, r2);
        store(gLegPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));
    }

    if (inverse) {
        store(gParentRot, VF00);  // sqc2 vf0 = (0,0,0,1)
    } else {
        const ::manager::SkeletonNode* const boneTable = ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
            ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(ikWork->skeleton)->nodes);
        uint8_t* const quatArray = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ikWork->localQuats));
        const uint32_t parentBone = static_cast<uint32_t>(boneTable[static_cast<uint32_t>(mode)].parent);
        uint8_t* const parentQuatPtr = quatArray + (parentBone << 4);

        store(parentZAxis, quat_axis_z(load(parentQuatPtr)));

        const float angle = ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(parentZAxis + 4),
                                                        *reinterpret_cast<float*>(parentZAxis + 8));
        ::kernel::RotQuaternionXExact(reinterpret_cast<float*>(sp48), ::IdentityQuaternion, angle);

        // vopmula ACC,vf12,vf11 then vopmsub vf16,vf11,vf12 is cross(vf12,vf11), so the product
        // is quat_mul(parent, rot) and NOT the other way round.
        store(gParentRot, quat_mul(load(parentQuatPtr), load(sp48)));
    }

    // GPR `lq`/`sq`, i.e. 16-byte BIT moves: gLegPos's quad is republished
    // to gLegDir and gLegPos is reset to the KERNEL constant ZeroPoint (0,0,0,1).
    {
        uint32_t* const cur = reinterpret_cast<uint32_t*>(gLegPos);
        uint32_t* const dir = reinterpret_cast<uint32_t*>(gLegDir);
        const uint32_t* const zp = reinterpret_cast<const uint32_t*>(::ZeroPoint);
        const uint32_t w0 = cur[0], w1 = cur[1], w2 = cur[2], w3 = cur[3];
        cur[0] = zp[0];
        cur[1] = zp[1];
        cur[2] = zp[2];
        cur[3] = zp[3];
        dir[0] = w0;
        dir[1] = w1;
        dir[2] = w2;
        dir[3] = w3;
    }

    vec4f vf5 = load(gLegDir);
    vec4f vf7{};
    vf7.x = vf5.x * vf5.x;  // vmul.xyz
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    float accw = VF00.w * vf7.x;    // vmulabc.w.x
    accw = accw + VF00.w * vf7.y;   // vmaddabc.w.y
    vf7.w = accw + VF00.w * vf7.z;  // vmaddbc.w.z
    const float rsq = vrsqrt(VF00.w, vf7.w);
    vf5.x *= rsq;
    vf5.y *= rsq;
    vf5.z *= rsq;  // vmulq.xyz: .w survives
    store(sp48, vf5);

    // a0 = gLegLower (the OUTPUT), a1/a3 by reloc name.
    ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(gLegLower), ::ZUnitVectorInv,
                                                        reinterpret_cast<const float*>(sp48), ::YUnitVector);
}

// Exact port of nico_IK_idDetect (PREVIEW GAMECORE 0x401365E0):
// UPGRADED: mods -- nico_IK_idDetect is hookable
inline void nico_IK_idDetect(::manager::MotIkCtrlWork* ikCtrl) {
    AOM_MOD_HOOK(nico_IK_idDetect, ikCtrl);
    nicoIkLegId = ikCtrl->nodeIndex & ~::manager::kMotionOptionNode;
}

// Exact port of nico_IK_footPosCalcLeafDirectConnect (RETAIL GAMECORE 0x4013A3A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40134EA8 -- character class offsets
// UPGRADED: mods -- nico_IK_footPosCalcLeafDirectConnect is hookable
inline void nico_IK_footPosCalcLeafDirectConnect(::manager::MotIkCtrlWork* ikParam) {
    AOM_MOD_HOOK(nico_IK_footPosCalcLeafDirectConnect, ikParam);
    using namespace vu0;

    // Stack frame: 80 bytes
    vec4f sp;                // sp+0
    vec4f footPos;           // sp+16
    uint8_t local_vars[48];  // sp+32 to sp+79

    // Initialize flag
    uint32_t t0_flag = 1;

    // Get character pointer and bone index
    // `lw s0,0(s1)` -- 4-byte field; was an 8-byte host read (uint8_t**).
    uint8_t* s0_char = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ikParam->characterObj));
    uint32_t a3_bone_idx = ikParam->nodeIndex;

    // Call bone position calculator
    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(&sp), reinterpret_cast<float*>(&footPos),
                                                   static_cast<int>(reinterpret_cast<uintptr_t>(s0_char)),
                                                   static_cast<int32_t>(a3_bone_idx), 1);

    // Get bone index again and skeleton
    int32_t s2_bone_idx = static_cast<int32_t>(ikParam->nodeIndex);
    ::manager::CharacterClass* v0_skeleton = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(s0_char));

    // Collision bone data pointer (resolved below)
    PinAttackIkWorkNode* a1_bone_data = nullptr;

    const uint32_t pinAttackIk = ::kernel::xff_import::resolveImport("CharIkTypeDef_PINATTACKIK");
    if (pinAttackIk != 0) {
        if (v0_skeleton->workModuleDefs[1] == static_cast<int>(::kernel::xff_import::rd32(pinAttackIk))) {
            uint32_t clean_idx = s2_bone_idx & ~::manager::kMotionOptionNode;
            uint32_t bone_offset = clean_idx << 6;
            void* skel_bone_list = ::kernel::ps2mem::ps2ptr<void>(v0_skeleton->workModules[1]);
            a1_bone_data =
                reinterpret_cast<PinAttackIkWorkNode*>(reinterpret_cast<uint8_t*>(skel_bone_list) + bone_offset);
        }
    }

    bool t1_valid_placement = true;

    if (a1_bone_data != nullptr) {  // 40134f38 beq a1,zero skips the default-init block too
        float* a0_height_ptr = &a1_bone_data->blendTimer;
        float f1_delta_y = *a0_height_ptr;

        if (f1_delta_y >= 0.0f) {  // 40134f4c c.ole.s f2(=0),f1
            float* v1_base_height_ptr = &a1_bone_data->blendTime;
            float f0_base_height = *v1_base_height_ptr;

            if (f0_base_height > 0.0f) {
                float f0_blend_constant = gcGlobal()->gameDelta;  // gcGlobalVar+0x180 (0x40134f68)
                f1_delta_y -= f0_blend_constant;
                *a0_height_ptr = f1_delta_y;  // 40134f78, the bc1f delay slot

                if (f1_delta_y > 0.0f) {
                    f0_base_height = *v1_base_height_ptr;
                    float f0_ratio = ::vu0::ps2_div(f1_delta_y, f0_base_height);

                    vec4f vf7 = {f0_ratio, f0_ratio, f0_ratio, f0_ratio};
                    vec4f vf5 = load(a1_bone_data->footPos);
                    vec4f vf6 = load(&footPos);

                    vec4f vf8;
                    vf8.w = VF00.w - vf7.x;  // vsubbc.w.x vf8,vf0,vf7

                    vec4f acc = vmulbc_x(vf5, vf7);   // vmulabc.xyz.x ACC,vf5,vf7
                    vec4f temp = vmulbc_w(vf6, vf8);  // vmaddbc.xyz.w vf5,vf6,vf8
                    vf5.x = acc.x + temp.x;
                    vf5.y = acc.y + temp.y;
                    vf5.z = acc.z + temp.z;

                    store(a1_bone_data->footPos, vf5);

                    a1_bone_data->footPos[3] = 1.0f;
                    t1_valid_placement = false;

                    vec4f result = load(a1_bone_data->footPos);
                    store(&footPos, result);
                }
            }
        }

        if (t1_valid_placement) {
            vec4f footPosVec = load(&footPos);
            store(a1_bone_data->footPos, footPosVec);

            vec4f default_vec = load(::ZeroVector);
            store(a1_bone_data->footVel, default_vec);

            a1_bone_data->blendTime = -1.0f;
            a1_bone_data->blendTimer = -1.0f;
        }
    }

    // Get collision context data
    uint8_t* v1_context = ::kernel::ps2mem::ps2ptr<uint8_t>(ikParam->typeParameterRef);  // 40134ff0 lw
    uint32_t v0_context_flags = *reinterpret_cast<uint32_t*>(v1_context);

    void* a2_collider = nullptr;
    if ((v0_context_flags & ::kernel::ps2mem::kBackRefOffsetMask) != 0) {
        // Extract collider index from flags
        // 0x40135014 `lw v1,0(v0)`, then +8 / +0x10 / +0xC: all 4-byte loads.
        const uint32_t v1_context_entry =
            *reinterpret_cast<const uint32_t*>(v1_context - (v0_context_flags & ::kernel::ps2mem::kBackRefOffsetMask));

        // 0x40135020 `lw v0,12180(a2)` -- the DldSysUndefSymbol word again, 0x40135024 `beq`.
        if (v1_context_entry != 0 && v1_context_entry != static_cast<uint32_t>(DldSysUndefSymbol)) {
            const ::kernel::SheetHeader* const context_sheet =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(v1_context_entry);
            const uint32_t a0_mesh_base = context_sheet->dataAdrs;

            uint32_t v0_mesh_idx =
                (v0_context_flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            uint32_t v1_stride = context_sheet->type->recordSize;
            a2_collider = reinterpret_cast<void*>(static_cast<std::uintptr_t>(a0_mesh_base + v0_mesh_idx * v1_stride));
        }
    }

    // Call foot placement handler
    // jal 0x401331d0 = entityPerFrameUpdate(a0=ikParam, a1=1, a2=a2_collider, a3=sp, t0=sp+16, t1=t1_valid_placement&1)
    entityPerFrameUpdate(ikParam, 1, reinterpret_cast<uint32_t*>(a2_collider), reinterpret_cast<const vu0::vec4f*>(&sp),
                         reinterpret_cast<const vu0::vec4f*>(&footPos), static_cast<int>(t1_valid_placement & 1));
}
}  // namespace gamecore
