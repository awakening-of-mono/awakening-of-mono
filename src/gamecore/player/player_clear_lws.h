#pragma once

#include "../../kernel/memory/ps2_memory.h"
#include <cstdint>

#include "weapon/player_lost_weapon.h"

#include "../gamestat/game_flags.h"
#include "../script/character_work_struct.h"
#include "weapon_list_struct.h"

inline void checkChangeWeaponTypeSwordToOther(int32_t oldType, int32_t newType);  // player/weapon_type_change_check.h

// In-scope callee decls (match the canonical ported bodies' linkage/ABI).
namespace gamecore {
namespace weaponfx_re {
std::int32_t SCRSetupWeaponPlayer(std::int32_t, std::uint32_t);
}  // 0x401B4390
extern "C" void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);  // 0x401A98D8
}

namespace gamecore {
// Exact port of fadeout_weakpoint_effect (RETAIL GAMECORE 0x4014DB30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40147E60 -- returns unless the weak-point active flag is set
// UPGRADED: mods -- fadeout_weakpoint_effect is hookable
inline void fadeout_weakpoint_effect() {
    AOM_MOD_HOOK(fadeout_weakpoint_effect);
    if (weakpointEffectEnable() == 0)
        return;
    GlowSlot* const base = glowSlots();
    for (int i = 0; i < 8; ++i) {  // bgez v1: v1=7..0 (8 slots)
        GlowSlot* slot = base + i;
        *reinterpret_cast<std::int32_t*>(&slot->strength) = 0;  // sw zero,0x10(v0)
        slot->state = 2;                                        // sw a0(=2),4(v0)
    }
}
}  // namespace gamecore

// Exact port of _omakeGetFlagCls (PREVIEW GAMECORE 0x401138B8)
// UPGRADED: mods -- _omakeGetFlagCls is hookable
// Global C++ symbol, not extern "C": the player LWS files declare it at `::`.
void _omakeGetFlagCls(int flagClass) {
    AOM_MOD_HOOK(_omakeGetFlagCls, flagClass);
    std::uint8_t* const p = omakeGetFlags() + (((flagClass < 0) ? flagClass + 7 : flagClass) >> 3);  // kGcBss+0xB82
    *p = static_cast<std::uint8_t>(*p & ~(1u << (flagClass & 7)));
}

namespace gamecore {

// Exact port of _omakeSelectFlagCls (PREVIEW GAMECORE 0x40113928)
// 0x4011392C/30 copy 8 bytes from the sect-8 table at 0x4020B508 = { 0x40209508, 0 }: only the
// {8..14} select group is consulted, where _omakeSelectFlagSet walks all three.
// UPGRADED: mods -- _omakeSelectFlagCls is hookable
void _omakeSelectFlagCls(int flagClass) {
    AOM_MOD_HOOK(_omakeSelectFlagCls, flagClass);
    static const std::uint8_t kGroup8to14[] = {8, 9, 10, 11, 12, 13, 14, 0};  // 0x40209508
    const std::uint8_t* const groups[2] = {kGroup8to14, nullptr};
    const std::uint8_t* found = nullptr;  // t0
    for (const std::uint8_t* grp : groups) {
        if (grp == nullptr)
            break;
        for (const std::uint8_t* q = grp; *q != 0; ++q) {
            if (flagClass == *q) {
                found = grp;
                break;
            }
        }
        if (found != nullptr)
            break;
    }
    std::uint8_t* const bits = omakeSelectFlags();
    std::uint8_t* const p = bits + (((flagClass < 0) ? flagClass + 7 : flagClass) >> 3);
    *p = static_cast<std::uint8_t>(*p & ~(1u << (flagClass & 7)));
    if (found != nullptr && gameDataExistIcoData() != 0) {
        bits[1] = static_cast<std::uint8_t>(bits[1] | 4);  // select id 10
    }
}

}  // namespace gamecore

namespace gamecore {

inline void loadWeaponObjectWithRayTrace(std::int32_t param1);  // player/weapon/weapon_lws_setup.h

// Exact port of clearLWSAndSetupWeapon (RETAIL GAMECORE 0x40178EA8), unnamed FUN_40170370.  a0=lwsObj, a1=the previous weapon.
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170370 -- no fadeout_weakpoint_effect; losing the torch reloads the weapon object when none is held; ends in checkChangeWeaponTypeSwordToOther
// UPGRADED: mods -- clearLWSAndSetupWeapon is hookable
// The AIWork is lwsObj's (a0 forwarded), not the running fiber's.
inline void clearLWSAndSetupWeapon(std::int32_t lwsObj, std::int32_t weaponId) {
    AOM_MOD_HOOK(clearLWSAndSetupWeapon, lwsObj, weaponId);
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(lwsObj))));

    std::int32_t lwsHandle = static_cast<std::int32_t>(aiWork->lwsHandle2);
    if (lwsHandle != 0) {
        if (aiWork->lwsHold2 == 0) {
            if (aiWork->lwsEnd2 == 0)
                ::kernel::isysRequestDeleteObj(lwsHandle);
        } else {
            ::kernel::isysRequestDeleteObj(lwsHandle);
        }
        aiWork->lwsHandle2 = 0;
        aiWork->lwsEnd2 = 1;
        aiWork->lwsHold2 = 0;
    }

    lwsHandle = static_cast<std::int32_t>(aiWork->lwsHandle);
    if (lwsHandle != 0) {
        if (aiWork->lwsHold == 0) {
            if (aiWork->lwsEnd == 0)
                ::kernel::isysRequestDeleteObj(lwsHandle);
        } else {
            ::kernel::isysRequestDeleteObj(lwsHandle);
        }
        aiWork->lwsHandle = 0;
        aiWork->lwsEnd = 1;
        aiWork->lwsHold = 0;
    }

    lwsHandle = static_cast<std::int32_t>(aiWork->weaponObj.addr);
    if (lwsHandle != 0) {
        ::kernel::isysRequestDeleteObj(lwsHandle);
        aiWork->weaponObj.addr = 0;
    }

    {
        const std::uint32_t weaponKind = static_cast<std::uint32_t>(aiWork->weaponType);
        const std::int32_t h =
            ::gamecore::weaponfx_re::SCRSetupWeaponPlayer(static_cast<std::int32_t>(lwsObj), weaponKind);
        aiWork->weaponObj.addr = static_cast<std::uint32_t>(h);
    }

    if (weaponId == ::gamecore::kWeaponTorch) {
        ::gamecore::SCRPlayerLostWeapon(::gamecore::kWeaponTorch);
        ::_omakeGetFlagCls(0x10);
        ::gamecore::_omakeSelectFlagCls(0x10);
        if (aiWork->torchObj.addr == 0)
            loadWeaponObjectWithRayTrace(static_cast<std::int32_t>(lwsObj));
    }
    ::checkChangeWeaponTypeSwordToOther(weaponId, aiWork->weaponType);
}

inline void setSelectWeapon(std::int32_t weapon);     // player/weapon/weapon_selection.h
inline void gameflowSetPauseEnable(int enable);       // ui/time_attack.h
inline void gameflowSetCaptionPause(int32_t enable);  // gameflow/gameflow_controls.h

// Exact port of playerPauseDisableCallback (RETAIL GAMECORE 0x4017C1D0)
// Name invented: not in the binary
// UPGRADED: mods -- playerPauseDisableCallback is hookable
inline void playerPauseDisableCallback() {
    AOM_MOD_HOOK(playerPauseDisableCallback);
    gameflowSetPauseEnable(0);
    gameflowSetCaptionPause(1);
}

// Exact port of playerPauseEnableCallback (RETAIL GAMECORE 0x4017C1F0)
// Name invented: not in the binary
// UPGRADED: mods -- playerPauseEnableCallback is hookable
inline void playerPauseEnableCallback() {
    AOM_MOD_HOOK(playerPauseEnableCallback);
    gameflowSetPauseEnable(1);
    gameflowSetCaptionPause(0);
}

// Exact port of weaponSwordShift (RETAIL GAMECORE 0x4017C210)
// Name invented: not in the binary
// UPGRADED: mods -- weaponSwordShift is hookable
// The SCRWeaponSword motion-shift callback: select the sword (1) and rebuild the weapon LWS.
inline void weaponSwordShift(std::int32_t obj) {
    AOM_MOD_HOOK(weaponSwordShift, obj);
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t oldWeapon = aiWork->weaponType;
    aiWork->weaponSet = 1;
    aiWork->weaponType = 1;
    setSelectWeapon(1);
    clearLWSAndSetupWeapon(obj, oldWeapon);
}

// Exact port of weaponHandShift (RETAIL GAMECORE 0x4017C260)
// Name invented: not in the binary
// UPGRADED: mods -- weaponHandShift is hookable
// The SCRWeaponHand motion-shift callback: as weaponSwordShift with the bare hand (8).
inline void weaponHandShift(std::int32_t obj) {
    AOM_MOD_HOOK(weaponHandShift, obj);
    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t oldWeapon = aiWork->weaponType;
    aiWork->weaponSet = 8;
    aiWork->weaponType = 8;
    setSelectWeapon(8);
    clearLWSAndSetupWeapon(obj, oldWeapon);
}

}  // namespace gamecore
