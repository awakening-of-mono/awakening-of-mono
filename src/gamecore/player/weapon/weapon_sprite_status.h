#pragma once

#include <cstdint>
#include <cstring>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport (ScrParam_*_range)
#include "../weapon_sprite_status_struct.h"
#include "../../script/scr_param_struct.h"
#include "../weapon_list_struct.h"

namespace gamecore {
void gauge_effect_update(int sel);  // GAMECORE 0x401A7200

// Exact port of setWeaponSpriteStatus (PREVIEW GAMECORE 0x401A98D8)
// UPGRADED: mods -- setWeaponSpriteStatus is hookable
// The tail jump passes a0 = 2 (0x401a98dc), not the weapon index.
extern "C" void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon) {
    AOM_MOD_HOOK(setWeaponSpriteStatus, newWeapon, oldWeapon);
    using ::kernel::ps2mem::ps2ptr;

    const std::int32_t newIdx = newWeapon - 1;
    const std::uintptr_t tbl = cell::gamecore::weaponSpriteStatus;  // gWeaponSpriteStatus: .bss (sect 11) + 0x1B590
    const std::uintptr_t newEntry = tbl + (static_cast<std::uintptr_t>(newIdx) << 5);
    const std::uintptr_t g_cur = cell::gamecore::weaponSpriteCurSel;
    const std::uintptr_t g_prev = cell::gamecore::weaponSpritePrevSel;
    const float spawnAlpha =
        __builtin_bit_cast(float, *reinterpret_cast<std::uint32_t*>(&gcGlobal()->gameTime));  // gcGlobalVar+0x178

    const std::int32_t newState = ps2ptr<WeaponSpriteStatus>(newEntry)->state;
    *ps2ptr<std::uint32_t>(g_cur) = static_cast<std::uint32_t>(static_cast<std::int32_t>(oldWeapon) - 1);
    // 401a9920: the delay slot of a plain beq, so this store runs on both paths.
    *ps2ptr<std::uint32_t>(g_prev) = static_cast<std::uint32_t>(newIdx);
    if (newState != 2) {
        ps2ptr<WeaponSpriteStatus>(newEntry)->state = 1;
        ps2ptr<WeaponSpriteStatus>(newEntry)->stateTime = spawnAlpha;
    }
    const std::int32_t curSel = static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(g_cur));
    const std::int32_t prevSel = static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(g_prev));
    if (curSel != prevSel) {
        const std::uintptr_t e = tbl + (static_cast<std::uintptr_t>(curSel) << 5);
        if (ps2ptr<WeaponSpriteStatus>(e)->state != 0) {
            ps2ptr<WeaponSpriteStatus>(e)->state = 3;
            ps2ptr<WeaponSpriteStatus>(e)->stateTime = spawnAlpha;
        }
    }
    gauge_effect_update(2);  // 401a98dc a0 = 2; 401a9970 j 0x401A7200
}
}  // namespace gamecore

namespace gamecore {
inline float _gameFWorkChk(int32_t index);  // GAMECORE 0x40113050, gamestat/game_f_work.h

// Exact port of getPlayerMaxGripRatio (RETAIL GAMECORE 0x4011EC98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011B868 -- one work cell, 0x0C, over 100
// UPGRADED: mods -- getPlayerMaxGripRatio is hookable
inline float getPlayerMaxGripRatio() {
    AOM_MOD_HOOK(getPlayerMaxGripRatio);
    return ::gamecore::_gameFWorkChk(0x0c) / 100.0f;  // 4011ecbc div.s
}
}  // namespace gamecore

// Exact port of GetWeaponRange (PREVIEW GAMECORE 0x401B4A18)
// UPGRADED: mods -- GetWeaponRange is hookable
extern "C" inline float GetWeaponRange() {
    AOM_MOD_HOOK(GetWeaponRange);
    using ::kernel::ps2mem::ps2ptr;

    // 0x401b4a20 — sect5+0x18a0.  (Was 0x4021A690: +0x10000 off, retail-shaped.)
    const std::int32_t kind = static_cast<std::int32_t>(selectWeapon());
    const std::int32_t idx = kind - 1;
    if (static_cast<std::uint32_t>(idx) >= 7u)
        return 0.0f;  // 0x401b4a90 mtc1 zero,f0

    // Jump table 0x4020F050 (was 0x4021F050: +0x10000 off, retail-shaped).
    switch (idx) {
    case ::gamecore::kWeaponSword - 1:
    case ::gamecore::kWeaponSunSword - 1:
    case ::gamecore::kWeaponIcoSword - 1:
        return 500.0f;  // table[0..2] = 0x401b4a50, 0x43fa0000
    case ::gamecore::kWeaponBow - 1:
    case ::gamecore::kWeaponWhistleBow - 1:
    case ::gamecore::kWeaponExplosiveBow - 1: {                   // table[3],[5],[6] = 0x401b4a60
        const float ratio = ::gamecore::getPlayerMaxGripRatio();  // 0x401b4a60, before the import read
        const std::uint32_t p1 =
            *ps2ptr<std::uint32_t>(::kernel::xff_import::resolveImport("ScrParam_bow_range"));  // 0x401b4a68/6c
        return ratio * ps2ptr<::gamecore::ScrParam>(p1)->value;                                 // mul.s f0,f0,f1
    }
    case ::gamecore::kWeaponHarpoon - 1: {  // table[4] = 0x401b4a80
        const std::uint32_t p2 =
            *ps2ptr<std::uint32_t>(::kernel::xff_import::resolveImport("ScrParam_harpoon_range"));  // 0x401b4a80/84
        return ps2ptr<::gamecore::ScrParam>(p2)->value;
    }
    default:
        return 0.0f;  // unreachable: idx is 0..6 here
    }
}
