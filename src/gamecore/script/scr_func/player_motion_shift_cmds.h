#pragma once
#include "../scr_functions_unresolved_decls.h"

namespace gamecore {

// Exact port of SCRPlayerCombatMode (PREVIEW GAMECORE 0x40171ED0)
// UPGRADED: mods -- SCRPlayerCombatMode is hookable
inline void SCRPlayerCombatMode(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerCombatMode, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setupWeaponPlayerIfNeeded));
}

// Exact port of SCRPlayerPauseDisable (RETAIL GAMECORE 0x4017B038)
// UPGRADED: mods -- SCRPlayerPauseDisable is hookable
inline void SCRPlayerPauseDisable(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerPauseDisable, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPauseDisableCallback));
}

// Exact port of SCRPlayerPauseEnable (RETAIL GAMECORE 0x4017B058)
// UPGRADED: mods -- SCRPlayerPauseEnable is hookable
// RETAIL-ONLY, same inserted run as PauseDisable above.
// a1 = 0x4017C1F0, RETAIL-space prologue, unported and unnamed.
inline void SCRPlayerPauseEnable(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerPauseEnable, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPauseEnableCallback));
}

// Exact port of SCRWeaponSword (RETAIL GAMECORE 0x4017B098)
// UPGRADED: mods -- SCRWeaponSword is hookable
// RETAIL-ONLY, same inserted run.
// a1 = 0x4017C210, RETAIL-space prologue (`addiu sp,sp,-32`), unported and unnamed.
inline void SCRWeaponSword(void* charaObj) {
    AOM_MOD_HOOK(SCRWeaponSword, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponSwordShift));
}

// Exact port of SCRWeaponHand (RETAIL GAMECORE 0x4017B0B8)
// UPGRADED: mods -- SCRWeaponHand is hookable
// RETAIL-ONLY, same inserted run.
// a1 = 0x4017C260, RETAIL-space prologue (`addiu sp,sp,-32`), unported and unnamed.
inline void SCRWeaponHand(void* charaObj) {
    AOM_MOD_HOOK(SCRWeaponHand, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponHandShift));
}

// Exact port of SCRPlayerSendDamage (RETAIL GAMECORE 0x4017AB88)
// UPGRADED: mods -- SCRPlayerSendDamage is hookable
inline void SCRPlayerSendDamage(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDamage, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerSendDamageShift));
}

// Exact port of SCRPlayerFullPowerAndHp (RETAIL GAMECORE 0x4017ACC8)
// UPGRADED: mods -- SCRPlayerFullPowerAndHp is hookable
// RETAIL-ONLY: preview goes SCRPlayerFullPower 0x40171BE8 -> torchAttached 0x40171C10, no slot.
// a1 = 0x4017C020, RETAIL-space prologue, unported and unnamed.
inline void SCRPlayerFullPowerAndHp(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerFullPowerAndHp, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerFullPowerAndHpShift));
}

}  // namespace gamecore
