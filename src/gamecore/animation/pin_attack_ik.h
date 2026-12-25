#pragma once
#include "../../manager/motion/motion_ik_struct.h"

#include "../nico/nico_common_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — nico_IK_getParentPoint's source
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "pin_attack_ik_work_node_struct.h"

namespace gamecore {
// Exact port of initPinAttackIKWork (RETAIL GAMECORE 0x4013B608)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40135F88 -- character class offsets
// UPGRADED: mods -- initPinAttackIKWork is hookable
inline void initPinAttackIKWork(uint64_t charaObj, uint64_t unusedParams, uint32_t* ikNodes) {
    AOM_MOD_HOOK(initPinAttackIKWork, charaObj, unusedParams, ikNodes);

    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)))));
    int remaining = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(cc->skeleton))->ikCount;

    if (0 < remaining) {
        do {
            const uint32_t* zp = reinterpret_cast<const uint32_t*>(ZeroPoint);
            const uint32_t* zv = reinterpret_cast<const uint32_t*>(ZeroVector);
            remaining = remaining - 1;
            ikNodes[0] = zp[0];
            ikNodes[1] = zp[1];
            ikNodes[2] = zp[2];
            ikNodes[3] = zp[3];

            ikNodes[0xe] = 0xbf800000;  // 40135fd8 swc1 f0,56(s0)  -1.0f
            ikNodes[4] = zv[0];
            ikNodes[5] = zv[1];
            ikNodes[6] = zv[2];
            ikNodes[7] = zv[3];
            ikNodes[0xd] = 0xbf800000;  // 40135fe0 swc1 f0,52(s0)  -1.0f
            ikNodes[0xc] = 0xffffffff;  // 40135fe4 sw a2,48(s0)    a2 = -1
            ikNodes[0xf] = 0;           // 40135fe8 sw zero,60(s0)

            ikNodes[8] = zp[0];
            ikNodes[9] = zp[1];
            ikNodes[10] = zp[2];
            ikNodes[0xb] = zp[3];
            ikNodes = ikNodes + 0x10;  // 40135ff8 addiu s0,s0,64 (branch delay slot)
        } while (remaining != 0);
    }
}

// Exact port of SCRSetCharacterObjPinAttackIKTargetInfo (RETAIL GAMECORE 0x4013B690)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40136010 -- character class offsets
// UPGRADED: mods -- SCRSetCharacterObjPinAttackIKTargetInfo is hookable
inline void SCRSetCharacterObjPinAttackIKTargetInfo(uint64_t charaObj, uint32_t ikIndex, uint64_t* targetPos,
                                                    void* judgeVolumeRef, uint32_t clipToCollision) {
    AOM_MOD_HOOK(SCRSetCharacterObjPinAttackIKTargetInfo, charaObj, ikIndex, targetPos, judgeVolumeRef,
                 clipToCollision);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(charaObj))));
    int nodeAddr = 0;

    const uint32_t pinAttackIk = ::kernel::xff_import::resolveImport("CharIkTypeDef_PINATTACKIK");
    if (pinAttackIk != 0 &&
        charaClass->workModuleDefs[1] == static_cast<int>(::kernel::xff_import::rd32(pinAttackIk))) {
        nodeAddr = static_cast<int>(charaClass->workModules[1]) + (ikIndex & ~::manager::kMotionOptionNode) * 0x40;
    }

    if (nodeAddr != 0) {
        uint32_t volumeId;
        if (judgeVolumeRef == nullptr) {
            volumeId = 0xffffffff;
        } else {
            // Extract node ID from bits 18-29 of packed pointer
            volumeId = (*reinterpret_cast<uint32_t*>(judgeVolumeRef) >> ::kernel::ps2mem::kBackRefIndexShift) &
                       ::kernel::ps2mem::kBackRefIndexMask;
        }
        PinAttackIkWorkNode* const node =
            ::kernel::ps2mem::ps2ptr<PinAttackIkWorkNode>(static_cast<std::uint32_t>(nodeAddr));
        node->judgeVolumeId = static_cast<std::int32_t>(volumeId);
        node->clipToCollision = static_cast<std::int32_t>(clipToCollision);

        // Copy target position (12 bytes)
        uint64_t posXY = *targetPos;
        uint32_t posZ = *reinterpret_cast<uint32_t*>(targetPos + 1);
        uint32_t posW = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(targetPos) + 0xc);
        reinterpret_cast<int*>(node->targetPos)[0] = static_cast<int>(posXY);
        reinterpret_cast<int*>(node->targetPos)[1] = static_cast<int>(posXY >> 32);
        reinterpret_cast<uint32_t*>(node->targetPos)[2] = posZ;
        reinterpret_cast<uint32_t*>(node->targetPos)[3] = posW;
    }
}

}  // namespace gamecore
