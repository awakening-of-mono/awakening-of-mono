#pragma once
#include "weapon/weapon_hit_attr.h"

namespace gamecore {

// Exact port of SCRWeaponReload (PREVIEW GAMECORE 0x40171938)
// UPGRADED: mods -- SCRWeaponReload is hookable
// a1 = 0x4016EF28 = cleanupObjectResources (HI16/LO16 @0x4017193c/0x40171944).
inline void SCRWeaponReload(void* charaObj) {
    AOM_MOD_HOOK(SCRWeaponReload, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::cleanupObjectResources));
}

// Exact port of SCRFoodTakeBegin (RETAIL GAMECORE 0x4017A978)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171958 -- a1 is foodTakeBeginStashItem, the retail stash-only body
// UPGRADED: mods -- SCRFoodTakeBegin is hookable
inline void SCRFoodTakeBegin(void* charaObj) {
    AOM_MOD_HOOK(SCRFoodTakeBegin, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::foodTakeBeginStashItem));
}

// Exact port of SCRFoodTakeEnd (PREVIEW GAMECORE 0x40171978)
// UPGRADED: mods -- SCRFoodTakeEnd is hookable
// a1 = 0x4016F070 = handleFruitTailReward (HI16/LO16 @0x4017197c/0x40171984).
inline void SCRFoodTakeEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRFoodTakeEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::handleFruitTailReward));
}

// Exact port of SCRItemTakeBegin (RETAIL GAMECORE 0x4017A9B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171998 -- a1 is itemTakeBeginShift, which also sets the item flag
// UPGRADED: mods -- SCRItemTakeBegin is hookable
inline void SCRItemTakeBegin(void* charaObj) {
    AOM_MOD_HOOK(SCRItemTakeBegin, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::itemTakeBeginShift));
}

// Exact port of SCRItemTakeEnd (RETAIL GAMECORE 0x4017A9D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401719B8 -- a1 is getOmakeItemAndClearAIFields' retail entry
// UPGRADED: mods -- SCRItemTakeEnd is hookable
inline void SCRItemTakeEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRItemTakeEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::getOmakeItemAndClearAIFields));
}

// Exact port of SCRItemTakeDelete (RETAIL GAMECORE 0x4017A9F8)
// UPGRADED: mods -- SCRItemTakeDelete is hookable
inline void SCRItemTakeDelete(void* charaObj) {
    AOM_MOD_HOOK(SCRItemTakeDelete, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::itemTakeDeleteShift));
}

// Exact port of SCRArrowStart (PREVIEW GAMECORE 0x40171A08)
// UPGRADED: mods -- SCRArrowStart is hookable
// a1 = 0x40172B08 = beginWeaponSightMode (HI16/LO16 @0x40171a0c/0x40171a14).
inline void SCRArrowStart(void* charaObj) {
    AOM_MOD_HOOK(SCRArrowStart, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::beginWeaponSightMode));
}

// Exact port of SCRArrowContinue (PREVIEW GAMECORE 0x40171A28)
// UPGRADED: mods -- SCRArrowContinue is hookable
// a1 = 0x4016F598 = manageWeaponLWSMode3 (HI16/LO16 @0x40171a2c/0x40171a34).
inline void SCRArrowContinue(void* charaObj) {
    AOM_MOD_HOOK(SCRArrowContinue, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::manageWeaponLWSMode3));
}

// Exact port of SCRArrowLoopStart (PREVIEW GAMECORE 0x40171A48)
// UPGRADED: mods -- SCRArrowLoopStart is hookable
// a1 = 0x4016F720 = manageWeaponLWSMode5 (HI16/LO16 @0x40171a4c/0x40171a54).
inline void SCRArrowLoopStart(void* charaObj) {
    AOM_MOD_HOOK(SCRArrowLoopStart, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::manageWeaponLWSMode5));
}

// Exact port of SCRArrowLoopEnd (PREVIEW GAMECORE 0x40171A68)
// UPGRADED: mods -- SCRArrowLoopEnd is hookable
// a1 = 0x4016F8B8 = setupArrowLWSWithDirection (HI16/LO16 @0x40171a6c/0x40171a74).
inline void SCRArrowLoopEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRArrowLoopEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setupArrowLWSWithDirection));
}

// Exact port of SCRHarpoonStart (PREVIEW GAMECORE 0x40171A88)
// UPGRADED: mods -- SCRHarpoonStart is hookable
inline void SCRHarpoonStart(void* charaObj) {
    AOM_MOD_HOOK(SCRHarpoonStart, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::updateCharaMotionPos));
}

// Exact port of SCRHarpoonContinue (PREVIEW GAMECORE 0x40171AA8)
// UPGRADED: mods -- SCRHarpoonContinue is hookable
// a1 = 0x4016FA98 = setupWeaponLWSMode3Simple (HI16/LO16 @0x40171aac/0x40171ab4).
inline void SCRHarpoonContinue(void* charaObj) {
    AOM_MOD_HOOK(SCRHarpoonContinue, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setupWeaponLWSMode3Simple));
}

// Exact port of SCRHarpoonLoopStart (PREVIEW GAMECORE 0x40171AC8)
// UPGRADED: mods -- SCRHarpoonLoopStart is hookable
// a1 = 0x4016FBC8 = cleanupMotionIkWork (HI16/LO16 @0x40171acc/0x40171ad4).
inline void SCRHarpoonLoopStart(void* charaObj) {
    AOM_MOD_HOOK(SCRHarpoonLoopStart, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::cleanupMotionIkWork));
}

// Exact port of SCRHarpoonLoopEnd (PREVIEW GAMECORE 0x40171AE8)
// UPGRADED: mods -- SCRHarpoonLoopEnd is hookable
// a1 = 0x4016FCF8 = setupArrowLWSSimple (HI16/LO16 @0x40171aec/0x40171af4).
inline void SCRHarpoonLoopEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRHarpoonLoopEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setupArrowLWSSimple));
}

// Exact port of SCRPlayerSendDamageStart (PREVIEW GAMECORE 0x40171B08)
// UPGRADED: mods -- SCRPlayerSendDamageStart is hookable
// a1 = 0x40172BC8 = setWeaponCollisionBusy (HI16/LO16 @0x40171b0c/0x40171b14).
inline void SCRPlayerSendDamageStart(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDamageStart, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::player_weapon_collision_busy_on));
}

// Exact port of SCRPlayerSendDamageEnd (PREVIEW GAMECORE 0x40171B28)
// UPGRADED: mods -- SCRPlayerSendDamageEnd is hookable
// a1 = 0x40172BF0 = clearWeaponCollisionBusyFlag (HI16/LO16 @0x40171b2c/0x40171b34).
inline void SCRPlayerSendDamageEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDamageEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::player_weapon_collision_busy_off));
}

// Exact port of SCRPlayerSendDamageLater (RETAIL GAMECORE 0x4017ABA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171B48 -- a1 is testWeaponBoneCollision's retail entry
// UPGRADED: mods -- SCRPlayerSendDamageLater is hookable
inline void SCRPlayerSendDamageLater(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDamageLater, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::testWeaponBoneCollision));
}

// Exact port of SCRPlayerSendDiveDamageLater (RETAIL GAMECORE 0x4017ABE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171B68 -- a1 is testWeaponBoneCollisionMode5's retail entry
// UPGRADED: mods -- SCRPlayerSendDiveDamageLater is hookable
inline void SCRPlayerSendDiveDamageLater(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDiveDamageLater, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::testWeaponBoneCollisionMode5));
}

// Exact port of SCRPlayerSowrdHitSound (RETAIL GAMECORE 0x4017AC28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171B88 -- a1 is the RETAIL dispatchByFieldType
// UPGRADED: mods -- SCRPlayerSowrdHitSound is hookable
inline void SCRPlayerSowrdHitSound(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSowrdHitSound, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::dispatchByFieldType));
}

// Exact port of SCRPlayerSowrdHitSoundMiddle (RETAIL GAMECORE 0x4017AC48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171BA8 -- a1 is the RETAIL dispatchByFieldTypeMiddle
// UPGRADED: mods -- SCRPlayerSowrdHitSoundMiddle is hookable
inline void SCRPlayerSowrdHitSoundMiddle(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSowrdHitSoundMiddle, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::dispatchByFieldTypeMiddle));
}

// Exact port of SCRPlayerSowrdHitSoundLarge (RETAIL GAMECORE 0x4017AC68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171BC8 -- a1 is the RETAIL dispatchByFieldTypeLarge
// UPGRADED: mods -- SCRPlayerSowrdHitSoundLarge is hookable
inline void SCRPlayerSowrdHitSoundLarge(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSowrdHitSoundLarge, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::dispatchByFieldTypeLarge));
}

// Exact port of SCRPlayerFullPower (PREVIEW GAMECORE 0x40171BE8)
// UPGRADED: mods -- SCRPlayerFullPower is hookable
// a1 = 0x40172EF8 = playerFullPowerMotionShift (HI16/LO16 @0x40171bec/0x40171bf4).
inline void SCRPlayerFullPower(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerFullPower, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerFullPowerMotionShift));
}

// Exact port of SCRPlayerSowrdDiveHitSound (RETAIL GAMECORE 0x4017AC88)
// UPGRADED: mods -- SCRPlayerSowrdDiveHitSound is hookable
inline void SCRPlayerSowrdDiveHitSound(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSowrdDiveHitSound, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::swordDiveHitEffect));
}

// Exact port of SCRDirectionalArrowBegin (PREVIEW GAMECORE 0x401AF4C0)
// UPGRADED: mods -- SCRDirectionalArrowBegin is hookable
// a1 = 0x401AD968 = beginPlayerHoistSwordState (HI16/LO16 @0x401af4c4/0x401af4cc, addends
// 0x000b0000 / -9880).  Retail agrees structurally (0x401C427C passes 0x401C2738).
inline void SCRDirectionalArrowBegin(void* charaObj) {
    AOM_MOD_HOOK(SCRDirectionalArrowBegin, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::beginPlayerHoistSwordState));
}

// Exact port of SCRDirectionalArrowEnd (PREVIEW GAMECORE 0x401AF4E0)
// UPGRADED: mods -- SCRDirectionalArrowEnd is hookable
// a1 = 0x401AF500 = wrapTailCall, the CancelSwordEffect thunk
// (sword_effect.h) -- HI16/LO16 @0x401af4e4/0x401af4ec, addends
// 0x000b0000 / -2816.  Retail agrees structurally (0x401C429C passes 0x401C42B0).
inline void SCRDirectionalArrowEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRDirectionalArrowEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::wrapTailCall));
}

// Exact port of SCRPlayerNonCombatMode (PREVIEW GAMECORE 0x40171EF0)
// UPGRADED: mods -- SCRPlayerNonCombatMode is hookable
// a1 = 0x40172F68 = clearWeaponAndResolveRefs (HI16/LO16 @0x40171ef4/0x40171efc).
inline void SCRPlayerNonCombatMode(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerNonCombatMode, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearWeaponAndResolveRefs));
}

// Exact port of SCRPlayerTorchThrow (PREVIEW GAMECORE 0x40171F10)
// UPGRADED: mods -- SCRPlayerTorchThrow is hookable
// a1 = 0x401704C0 = clearLWSForPickupWeapon (HI16/LO16 @0x40171f14/0x40171f1c).
// (The old 0x40188320 belonged to retail SCRPlayerSowrdDeathHitSound @0x4017AC08, 0x10000 high.)
inline void SCRPlayerTorchThrow(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerTorchThrow, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearLWSForPickupWeapon));
}
}  // namespace gamecore
