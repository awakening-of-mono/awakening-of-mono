#pragma once

#include "nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

extern "C" inline float player_GetBoundDamageLevel(uint32_t obj);  // GAMECORE 0x40171398

// Exact port of nico_SendPlayerBoundDamageMail (PREVIEW GAMECORE 0x40111510).
// UPGRADED: mods -- nico_SendPlayerBoundDamageMail is hookable
inline void nico_SendPlayerBoundDamageMail(uint32_t playerObj) {
    AOM_MOD_HOOK(nico_SendPlayerBoundDamageMail, playerObj);
    const float damageLevel = player_GetBoundDamageLevel(playerObj);  // 40111524, a0 forwarded

    ::manager::SendCharaAttackMsg(damageLevel,                                           // f12, 40111548
                                  static_cast<int32_t>(playerObj),                       // a0, 40111534
                                  static_cast<int32_t>(playerObj),                       // a1, 40111544
                                  ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(  // a2 = InitialGeometryPointer
                                      static_cast<std::uint32_t>(cell::manager::InitialGeometryPointer)),
                                  ::manager::kDamageWeaponBound);  // a3, 4011154c
}

// Exact port of nico_GetCharacterAttackedFlag (PREVIEW GAMECORE 0x40111558):
// UPGRADED: mods -- nico_GetCharacterAttackedFlag is hookable
inline bool nico_GetCharacterAttackedFlag(void* charaObj) {
    AOM_MOD_HOOK(nico_GetCharacterAttackedFlag, charaObj);
    ::manager::DamageClass* damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    return static_cast<int>(damage->damageType) == ::manager::kDamageTypeLetter;
}

// Exact port of nico_GetCharacterAttackedGPAttr (PREVIEW GAMECORE 0x40111580):
// UPGRADED: mods -- nico_GetCharacterAttackedGPAttr is hookable
inline uint64_t nico_GetCharacterAttackedGPAttr(void* charaObj, uint64_t attrMask) {
    AOM_MOD_HOOK(nico_GetCharacterAttackedGPAttr, charaObj, attrMask);
    ::manager::DamageClass* damage = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    uint64_t gpAttr = 0;
    if (static_cast<int>(damage->damageType) == ::manager::kDamageTypeLetter) {
        gpAttr = ::manager::GetGeometryPointerCharColAttr(&damage->hitGeometryPointer);
        gpAttr = gpAttr & attrMask;
    }
    return gpAttr;
}

// Exact port of nico_GetCharacterParentGPAttr (RETAIL GAMECORE 0x40112588)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401115C8 -- character class offsets
// UPGRADED: mods -- nico_GetCharacterParentGPAttr is hookable
inline uint64_t nico_GetCharacterParentGPAttr(void* charaObj, uint64_t attrMask) {
    AOM_MOD_HOOK(nico_GetCharacterParentGPAttr, charaObj, attrMask);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    uint64_t gpAttr = 0;
    if (charaClass->layout.hasGeometryPointer != 0) {
        gpAttr = charaClass->parentColAttr & attrMask;
    }
    return gpAttr;
}

// Exact port of nico_CheckCharacterVColPlaneAttribute (RETAIL GAMECORE 0x40112610)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111650 -- character class offsets
// UPGRADED: mods -- nico_CheckCharacterVColPlaneAttribute is hookable
inline uint32_t nico_CheckCharacterVColPlaneAttribute(void* charaObj, uint64_t attrMask, uint64_t attrValue) {
    AOM_MOD_HOOK(nico_CheckCharacterVColPlaneAttribute, charaObj, attrMask, attrValue);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    bool matches = false;
    if (charaClass->vColFindInfo.linked != 0) {
        matches = true;
        if ((static_cast<uint64_t>(charaClass->vColPlaneAttr) & attrMask) != attrValue) {
            matches = false;
        }
    }
    return matches;
}

// Exact port of nico_CheckCharacterGPColPlaneAttribute (RETAIL GAMECORE 0x40112668)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401116A8 -- character class offsets
// UPGRADED: mods -- nico_CheckCharacterGPColPlaneAttribute is hookable
inline uint32_t nico_CheckCharacterGPColPlaneAttribute(void* charaObj, uint64_t attrMask, uint64_t attrValue) {
    AOM_MOD_HOOK(nico_CheckCharacterGPColPlaneAttribute, charaObj, attrMask, attrValue);
    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));
    bool matches = false;
    if (charaClass->layout.hasGeometryPointer != 0) {
        matches = true;
        if ((charaClass->parentColAttr & attrMask) != attrValue) {
            matches = false;
        }
    }
    return matches;
}

// Exact port of nico_GetGeometryPointerAttr (PREVIEW GAMECORE 0x40111700):
// UPGRADED: mods -- nico_GetGeometryPointerAttr is hookable
inline uint64_t nico_GetGeometryPointerAttr(void* geo) {
    AOM_MOD_HOOK(nico_GetGeometryPointerAttr, geo);
    return ::manager::GetGeometryPointerCharColAttr(geo);
}

// Exact port of nico_timeSlow (RETAIL GAMECORE 0x401126D8)
// UPGRADED: mods -- nico_timeSlow is hookable
inline void nico_timeSlow(std::int32_t obj) {
    AOM_MOD_HOOK(nico_timeSlow, obj);
    // 40111724 `jal GetAnimationClass` (MANAGER 0x4023BA80) with this handler's own a0: the
    // control-row walker's object (collisionSubtaskDispatch 0x4009B62C `lw a0,16(sp)`).
    int* animClass = ::kernel::ps2mem::ps2ptr<int>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))));
    float ratio = ::gamecore::GetCurrentGameAnimeTimeScaleRatio();
    float diff = 0.75f - ratio;
    uint8_t frameRateByte =
        reinterpret_cast<::manager::MotionKind*>(static_cast<std::intptr_t>(*animClass))->timeSlowFrames;
    float transitionTime = ::vu0::ps2_div((diff * 30.0f), static_cast<float>(frameRateByte));
    ChangeGameAnimeTimeScaleRatio(0.75f, transitionTime);
}

// Exact port of nico_timeResume (RETAIL GAMECORE 0x40112740)
// UPGRADED: mods -- nico_timeResume is hookable
inline void nico_timeResume(std::int32_t obj) {
    AOM_MOD_HOOK(nico_timeResume, obj);
    // 4011178c `jal GetAnimationClass`, a0 forwarded as in nico_timeSlow.
    int* animClass = ::kernel::ps2mem::ps2ptr<int>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))));
    float targetRatio = GetGameAnimeTimeScaleRatio();
    float curRatio = ::gamecore::GetCurrentGameAnimeTimeScaleRatio();
    ChangeGameAnimeTimeScaleRatio(
        targetRatio,
        ::vu0::ps2_div(
            ((targetRatio - curRatio) * 30.0f),
            static_cast<float>(
                reinterpret_cast<::manager::MotionKind*>(static_cast<std::intptr_t>(*animClass))->timeResumeFrames)));
}

}  // namespace gamecore
