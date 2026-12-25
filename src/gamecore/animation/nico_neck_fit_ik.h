#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include "../nico/nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace gamecore {
// Exact port of nico_neckFitToParentInvDirIK (RETAIL GAMECORE 0x4013B380)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135D00 -- the parent node is looked up in the PARENT class's bone chain, not the child's
// UPGRADED: mods -- nico_neckFitToParentInvDirIK is hookable
inline void nico_neckFitToParentInvDirIK(uint8_t* obj) {
    AOM_MOD_HOOK(nico_neckFitToParentInvDirIK, obj);
    using namespace vu0;

    // s1 = GetCharacterClass(*(obj+0)) — child character class (obj+0x90 shape)
    int32_t charA = static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->characterObj);
    ::manager::CharacterClass* ccA =
        manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charA)));

    // gate on *(cc+0x124)
    if (static_cast<uint32_t>(ccA->layout.hasGeometryPointer) == 0)
        return;

    // geometry-pointer graph rooted at cc+0xc0 -> parent object + parent node id
    int32_t geoObj = manager::GetGeometryPointerObject(&ccA->layout.geometryPointer);                    // s0
    int32_t parentNodeId = manager::GetGeometryPointerObjectParentNodeId(&ccA->layout.geometryPointer);  // s2

    // a1 = GetCharacterClass(parentObj) — parent (attach) character class
    ::manager::CharacterClass* ccParent =
        manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
    if (ccParent == nullptr)
        return;
    if (parentNodeId == -1)
        return;

    // parent node in the parent's bone chain (`lw a0,856(a1)`); grandIdx = node+0x38
    uint8_t* chainA = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const uint32_t>(ccParent->skeleton));
    uint8_t* boneListA =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::SkeletonRec*>(chainA)->nodes);
    uint8_t* pnode = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneListA)) +
                                                       (static_cast<uint32_t>(parentNodeId) * 0x40u));
    int32_t grandIdx = reinterpret_cast<const ::manager::SkeletonNode*>(pnode)->parent;
    if (grandIdx == -1)
        return;

    // target bone (obj+0x14) node in the attach chain (obj+0x10) bone base
    uint8_t* chain2 =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->skeleton);
    uint32_t boneIdx = static_cast<uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex);
    uint8_t* boneBase2 =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::SkeletonRec*>(chain2)->nodes);

    // parent-bone world quaternion: parent cc bone-quat array (ccParent+0x154) @ grandIdx
    uint8_t* parentBoneData = ::kernel::ps2mem::ps2ptr<uint8_t>(ccParent->layout.nodeQuats.addr);
    uint8_t* parentBoneQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parentBoneData)) + (static_cast<uint32_t>(grandIdx) * 0x10u));

    uint8_t* bnode2 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneBase2)) +
                                                        (boneIdx * 0x40u));

    // axisQuat = rot(-32768 about XUnitVector)
    alignas(16) float axisQuat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisQuat, static_cast<int16_t>(-32768), ::XUnitVector);

    // delay slot: childIdx = *(bnode2+0x38)
    int32_t childIdx = reinterpret_cast<const ::manager::SkeletonNode*>(bnode2)->parent;

    vec4f prod1 = quat_mul(load(axisQuat), load(parentBoneQuat));

    // sp+32 = conjugate(childLocal[childIdx])  — negate xyz (vsubbc.x.w vf5,vf0,vf0 = -1), keep w
    uint8_t* boneData3 =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->quats);
    uint8_t* childQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(boneData3)) + (static_cast<uint32_t>(childIdx) * 0x10u));
    vec4f conj = load(childQuat);
    conj.x = -conj.x;
    conj.y = -conj.y;
    conj.z = -conj.z;

    // out[boneIdx], the out-quat array at obj+0x04
    uint8_t* outArray =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats);
    uint8_t* outQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outArray)) +
                                                         (boneIdx * 0x10u));
    store(outQuat, quat_mul(prod1, conj));
}

// Exact port of nico_neckFitToParentInvDirIKBankReverse (PREVIEW GAMECORE 0x40136760):
// UPGRADED: mods -- nico_neckFitToParentInvDirIKBankReverse is hookable
inline void nico_neckFitToParentInvDirIKBankReverse(uint8_t* obj) {
    AOM_MOD_HOOK(nico_neckFitToParentInvDirIKBankReverse, obj);
    using namespace vu0;

    // 0x40136770: run the base neck-fit first
    nico_neckFitToParentInvDirIK(obj);

    // Bone index from obj+0x14 and base pointer from obj+0x04.  Pattern-B pointer-width
    // fix: obj+0x04 is a 4-byte PS2 pointer in the
    // 4-byte-packed sp frame — read 4 bytes and zero-extend, not an 8-byte host `uint8_t**`.
    uint32_t boneIdx = static_cast<uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex);
    uint8_t* basePtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats));

    // stack_quat = rot(-32768 about ZUnitVector)  (KERNEL 0x4000f9d8)
    alignas(16) float stack_quat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stack_quat, static_cast<int16_t>(-32768), ::ZUnitVector);

    uint8_t* bonePtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(basePtr)) + boneIdx * 0x10u));  // 40136798 addu
    vec4f result = quat_mul(load(stack_quat), load(bonePtr));                             // 401367bc
    store(bonePtr, result);
}
}  // namespace gamecore
