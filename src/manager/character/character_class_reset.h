#include "character_class_struct.h"
#include "../motion/motion_ik_struct.h"
// Exact port of ResetCharacterClassFallDownInfo (RETAIL MANAGER 0x40246500)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402420A8 -- character class offsets
// UPGRADED: mods -- ResetCharacterClassFallDownInfo is hookable
inline void ResetCharacterClassFallDownInfo(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(ResetCharacterClassFallDownInfo, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    charClass->hitGround = 0;
    charClass->lostGround = 0;
    charClass->inFreeFall = 0;
    reinterpret_cast<uint32_t&>(charClass->fallDownDamage) = 0;
    // Copy current position (from position pointer at +0x134) to falldown pos at +0xFE0
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint32_t* posPtr = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));
    std::memcpy(charClass->fallDownTopPos, posPtr, 16);  // lq/sq, 16 bytes
}

// Exact port of ResetCharacterClassIKInfo (RETAIL MANAGER 0x40246520)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402420C8 -- character class offsets; IK node +0xbc is reset to 100.0f, not 0
// UPGRADED: mods -- ResetCharacterClassIKInfo is hookable
inline void ResetCharacterClassIKInfo(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(ResetCharacterClassIKInfo, charClass);
    int skeleton = charClass->skeleton;
    if (skeleton == 0)
        return;
    int nodeCount =
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skeleton))->ikCount;
    int ikBase = charClass->ikInfos;
    for (int i = nodeCount - 1; i >= 0; i--) {
        ::manager::MotionIkInfo* const ik =
            ::kernel::ps2mem::ps2ptr<::manager::MotionIkInfo>(static_cast<std::uint32_t>(ikBase));
        ik->settled = 0;
        ik->settleTime = 0;
        ik->settleTimeRate = 0x3f800000;  // 1.0f
        ik->angleFadeTime = 0;
        ik->grounded = 0;
        ik->landingWobbleTime = 0x42c80000;  // 100.0f
        ik->angle = 0;
        ikBase += 0xd0;
    }
}

// Exact port of ResetCharacterClassIKNodeInterpInfo (RETAIL MANAGER 0x40246580)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243F00 -- character class offsets
// UPGRADED: mods -- ResetCharacterClassIKNodeInterpInfo is hookable
inline void ResetCharacterClassIKNodeInterpInfo(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(ResetCharacterClassIKNodeInterpInfo, charClass);
    int skeleton = charClass->skeleton;
    if (skeleton == 0)
        return;
    int nodeCount =
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skeleton))->nodeCount;
    for (int i = 0; i < nodeCount; i++) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(charClass->ikNodeInterpWeights + i * 4)) = 0;
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(charClass->ikNodeInterpFrames + i * 4)) = 0;
    }
}

inline void ResetCharacterClassWaterStatus(uint8_t* charClass);  // character_obj_config.h
inline int32_t UnlinkSecureParentInfo(int32_t info);             // collision/secure_parent_info_link.h

// Exact port of ResetCharacterClassDynamicsElement (RETAIL MANAGER 0x402613F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40259FA0 -- character class offsets; parent records unlinked through UnlinkSecureParentInfo, retail clears n_10C0 and n_FF4
// UPGRADED: mods -- resetCharacterClassDynamicsElement is hookable
inline void resetCharacterClassDynamicsElement(uint8_t* charClass) {
    AOM_MOD_HOOK(resetCharacterClassDynamicsElement, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    auto addr = [](void* p) { return static_cast<int32_t>(reinterpret_cast<uintptr_t>(p)); };
    charClassObj->lostParent = 0;
    charClassObj->hasParentGeometry = 0;
    charClassObj->hitGround = 0;
    charClassObj->lostGround = 0;
    charClassObj->landingSurfaceHit = 0;
    charClassObj->edgeLost = 0;
    charClassObj->hColDistance = 0.0f;
    charClassObj->slideCornerHit = 0;
    charClassObj->slideBlocked = 0;
    charClassObj->slipEnded = 0;
    charClassObj->slipStarted = 0;
    charClassObj->slipApplied = 0;
    charClassObj->landingCancelled = 0;
    ResetCharacterClassWaterStatus(charClass);

    UnlinkSecureParentInfo(addr(&charClassObj->hColFindInfo));
    if (charClassObj->vColFindInfo.linked != 0) {
        charClassObj->vColFindInfo.linked = 0;
        DeleteTwoWayLink(addr(charClassObj->vColFindInfo.link));
    }
    if (charClassObj->vColEdgeSearch.found != 0) {
        charClassObj->vColEdgeSearch.found = 0;
        DeleteTwoWayLink(addr(charClassObj->vColEdgeFindLink));
    }
    UnlinkSecureParentInfo(addr(&charClassObj->chainFindInfo));
    charClassObj->nipPlaneFindFlag = 0;
    charClassObj->parentEdgeSearch.found = 0;
    charClassObj->parentEdgeSearch.hasUpperPlane = 0;
    charClassObj->parentColAttr = 0;
    reinterpret_cast<uint32_t&>(charClassObj->parentPlaneSlopeDegree) = 0;
    reinterpret_cast<uint32_t&>(charClassObj->vColEdgeSearch.edgeEffectiveHeight) = 0;
    reinterpret_cast<uint32_t&>(charClassObj->parentPlaneSlopeAverage) = 0;
    reinterpret_cast<uint32_t&>(charClassObj->slopeUpwardAngleAverage) = 0;
    const float* defaultVec = ::YUnitVector;
    charClassObj->pendulumStepDone = 1;
    std::memcpy(charClassObj->parentPlane, defaultVec, 16);
    charClassObj->inFreeFall = 0;
    charClassObj->climbableWallB = 0;
    charClassObj->climbableWallA = 0;
    if (charClassObj->keepColHit != 0) {
        charClassObj->keepColHit = 0;
        DeleteTwoWayLink(addr(&charClassObj->keepColHitLink));
    }
    charClassObj->keepColHitFromRecord = 0;
}
