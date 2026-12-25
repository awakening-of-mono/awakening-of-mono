#pragma once
#include "../player_common_decls.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../weapon_list_struct.h"
#include <cstdint>

namespace gamecore {

// Exact port of getWeaponName (PREVIEW GAMECORE 0x401B47C8)
// UPGRADED: mods -- getWeaponName is hookable
inline uint32_t getWeaponName(int32_t weaponId) {
    AOM_MOD_HOOK(getWeaponName, weaponId);
    // xor with DldSysUndefSymbol, movz: an unresolved SH_WeaponListDEFAULT reads its table base from page 0.
    const std::uintptr_t weaponList =
        ((static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ^
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT))) == 0)
            ? 0u
            : reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT);
    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(weaponList)->dataAdrs;  // 401b47ec
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(tableBase + static_cast<std::uint32_t>(weaponId) * 0x1c);
}

// Exact port of selectWeaponBefore (PREVIEW GAMECORE 0x401B4800)
// UPGRADED: mods -- selectWeaponBefore is hookable
extern "C" inline std::int32_t selectWeaponBefore(std::int32_t curWeapon) {
    AOM_MOD_HOOK(selectWeaponBefore, curWeapon);
    // xor with DldSysUndefSymbol, movz: an unresolved SH_WeaponListDEFAULT reads its table base from page 0.
    const std::uintptr_t weaponList =
        ((static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ^
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT))) == 0)
            ? 0u
            : reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT);
    std::uint32_t listData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(weaponList)->dataAdrs;  // 401b483c
    int candidate = curWeapon;
    std::int32_t owned;

    do {
        candidate = candidate - 1;
        if (candidate < 1) {
            candidate = 9;
        }
    } while ((candidate != curWeapon) &&
             (owned = _omakeSelectFlagChk(static_cast<int>(
                  ::kernel::ps2mem::ps2ptr<WeaponList>(static_cast<std::uint32_t>(candidate) * 0x1c + listData)
                      ->ownedFlagId)),
              owned == 0));

    CancelSwordEffect();  // 401b4874
    std::uint32_t* const curCell = &selectWeapon();
    std::uint32_t* const prevCell = &selectWeaponPrev();
    const std::uint32_t oldW = *curCell;               // 401b488c
    *curCell = static_cast<std::uint32_t>(candidate);  // 401b4890
    *prevCell = oldW;                                  // 401b489c
    setWeaponSpriteStatus(candidate, oldW);            // 401b4898 a1=OLD
    return candidate;
}

// Exact port of selectWeaponNext (PREVIEW GAMECORE 0x401B48C0):
// UPGRADED: mods -- selectWeaponNext is hookable
extern "C" inline std::int32_t selectWeaponNext(std::int32_t curWeapon) {
    AOM_MOD_HOOK(selectWeaponNext, curWeapon);
    // xor with DldSysUndefSymbol, movz: an unresolved SH_WeaponListDEFAULT reads its table base from page 0.
    const std::uintptr_t weaponList =
        ((static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ^
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT))) == 0)
            ? 0u
            : reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT);
    std::uint32_t listData =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(weaponList)->dataAdrs;  // 401b48fc lw s2,16(v1)
    int candidate = curWeapon;
    std::int32_t owned;

    do {
        candidate = candidate + 1;
        if (9 < candidate) {
            candidate = 1;
        }
    } while ((candidate != curWeapon) &&
             (owned = _omakeSelectFlagChk(static_cast<int>(
                  ::kernel::ps2mem::ps2ptr<WeaponList>(static_cast<std::uint32_t>(candidate) * 0x1c + listData)
                      ->ownedFlagId)),
              owned == 0));

    CancelSwordEffect();
    std::uint32_t* const curCell = &selectWeapon();
    std::uint32_t* const prevCell = &selectWeaponPrev();
    const std::uint32_t oldW = *curCell;
    *curCell = static_cast<std::uint32_t>(candidate);
    *prevCell = oldW;
    setWeaponSpriteStatus(candidate, oldW);  // a1 = the OLD weapon, not the module base
    return candidate;
}

// Exact port of chkPossessWeapon (PREVIEW GAMECORE 0x401B4980) — the address was only ever written inside the body
// UPGRADED: mods -- chkPossessWeapon is hookable
extern "C" std::int64_t chkPossessWeapon(std::int32_t weaponId) {
    AOM_MOD_HOOK(chkPossessWeapon, weaponId);
    // xor with DldSysUndefSymbol, movz: an unresolved SH_WeaponListDEFAULT reads its table base from page 0.
    const std::uintptr_t weaponList =
        ((static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ^
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT))) == 0)
            ? 0u
            : reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT);
    std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(weaponList)->dataAdrs;  // 401b49a8
    std::uint32_t flagId =
        ::kernel::ps2mem::ps2ptr<WeaponList>(static_cast<std::uint32_t>(weaponId) * 0x1c + tableBase)->ownedFlagId;
    return _omakeSelectFlagChk(static_cast<int>(flagId));  // 401b49bc j: v0 passes through
}

// Exact port of initWeapon (PREVIEW GAMECORE 0x401B47A0):
// UPGRADED: mods -- initWeapon is hookable
inline void initWeapon() {
    AOM_MOD_HOOK(initWeapon);
    initWeaponSpriteStatus();
}

// Exact port of getSelectWeapon (PREVIEW GAMECORE 0x401B47B8):
// UPGRADED: mods -- getSelectWeapon is hookable
inline int getSelectWeapon() {
    AOM_MOD_HOOK(getSelectWeapon);
    return static_cast<int>(selectWeapon());  // v0 = *(int32_t*)0x4020A690
}

// Exact port of sprWeaponSetMarker (PREVIEW GAMECORE 0x401B49C8)
// UPGRADED: mods -- sprWeaponSetMarker is hookable
inline void sprWeaponSetMarker(const uint8_t* pos, const uint8_t* dir, int enable) {
    AOM_MOD_HOOK(sprWeaponSetMarker, pos, dir, enable);
    if (enable != 0 && pos != nullptr) {
        std::memcpy(::weaponMarkerPos(), pos, 16);
        std::memcpy(weaponMarkerDir(), dir, 16);
    }
    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::gamecore::weaponMarkerEnable)) =
        enable;  // delay slot
}

// Exact port of setSelectWeapon (PREVIEW GAMECORE 0x401B4AA0)
// UPGRADED: mods -- setSelectWeapon is hookable
inline void setSelectWeapon(std::int32_t weapon) {
    AOM_MOD_HOOK(setSelectWeapon, weapon);
    CancelSwordEffect();
    auto* const cur = reinterpret_cast<std::int32_t*>(&selectWeapon());
    const std::int32_t old = *cur;
    *cur = weapon;
    reinterpret_cast<std::int32_t&>(selectWeaponPrev()) = old;
    setWeaponSpriteStatus(weapon, old);
}
}  // namespace gamecore
