#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// selectWeapon / PlayerWork::weaponType: the SH_WeaponListDEFAULT record index. Names from the table's
// own strings; GetWeaponRange agrees (500 for 1..3, ScrParam_bow_range for 4/6/7, harpoon_range for 5).
enum WeaponId : std::int32_t {
    kWeaponNone = 0,
    kWeaponSword = 1,
    kWeaponSunSword = 2,
    kWeaponIcoSword = 3,
    kWeaponBow = 4,
    kWeaponHarpoon = 5,
    kWeaponWhistleBow = 6,
    kWeaponExplosiveBow = 7,
    kWeaponBareHands = 8,
    kWeaponTorch = 9,
};

// One record of the table player_setWeaponScriptSwitch's caller indexes: tableBase + weaponIdx * 0x1C.
struct WeaponList {
    std::uint32_t name;         // getWeaponName's result
    std::uint32_t ownedFlagId;  // the omake flag playerLostWeapon's search tests with _omakeSelectFlagChk  // guess
    ::kernel::ps2mem::BackRef<void> iconRef;           // omakeUpdateSelectionDisplay's weapon icon sprite  // guess
    ::kernel::ps2mem::BackRef<void> unused_0C;         // sheet ref, never resolved
    ::kernel::ps2mem::BackRef<void> scriptLayoutRef;   // SCRSetupWeaponPlayer's script layout def  // guess
    ::kernel::ps2mem::BackRef<void> scriptSwitch0Ref;  // guess
    ::kernel::ps2mem::BackRef<void> scriptSwitch1Ref;  // guess
};
static_assert(offsetof(WeaponList, name) == 0x0);
static_assert(offsetof(WeaponList, ownedFlagId) == 0x4);
static_assert(offsetof(WeaponList, iconRef) == 0x8);
static_assert(offsetof(WeaponList, unused_0C) == 0xC);
static_assert(offsetof(WeaponList, scriptLayoutRef) == 0x10);
static_assert(offsetof(WeaponList, scriptSwitch0Ref) == 0x14);
static_assert(offsetof(WeaponList, scriptSwitch1Ref) == 0x18);
static_assert(sizeof(WeaponList) == 0x1C);

}  // namespace gamecore
