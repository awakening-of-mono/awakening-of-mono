#ifndef AOM_PLAYER_LOSTWEAPON_RE_H
#define AOM_PLAYER_LOSTWEAPON_RE_H

#include <cstdint>
#include <cstring>
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr -- page-0 shadow
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../script/character_work_struct.h"
#include "../weapon_list_struct.h"

namespace gamecore {

void clearLWSAndSetupWeapon(std::int32_t lwsObj, std::int32_t weaponId);
void* GetSCRCharaAIWorkPtr(void* obj);  // 0x401872F0

extern int32_t DldSysUndefSymbol;

extern "C" {
void CancelSwordEffect();                                                    // 0x401AD8B0
void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);  // 0x401A98D8
extern std::uint32_t SH_WeaponListDEFAULT[8];  // GAMECORE runtime-linked (link_globals.cpp:277)
}
std::int32_t _omakeSelectFlagChk(int id);  // 0x40113A08, gamestat/game_flags.h

// Exact port of setIsWeapon (PREVIEW GAMECORE 0x401B45C8).
// UPGRADED: mods -- setIsWeapon is hookable
inline std::int32_t setIsWeapon(std::int32_t weaponId, int enable) {
    AOM_MOD_HOOK(setIsWeapon, weaponId, enable);
    using ::kernel::ps2mem::ps2ptr;
    std::uint32_t* const cur = &selectWeapon();
    std::uint32_t* const prevCell = &selectWeaponPrev();

    // 0x401B45E4/EC: xor with DldSysUndefSymbol, movz -> a null list base when the import is unresolved.
    const std::uint32_t sentinel = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    const std::uint32_t listSym = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT));
    const std::uintptr_t listSel =
        ((sentinel ^ listSym) == 0) ? 0u : reinterpret_cast<std::uintptr_t>(&SH_WeaponListDEFAULT);
    const std::uint32_t weaponTable = ps2ptr<::kernel::SheetHeader>(listSel)->dataAdrs;  // 0x401B4608 table base

    if (enable != 0) {
        CancelSwordEffect();
        const std::int32_t old = static_cast<std::int32_t>(*cur);
        *cur = static_cast<std::uint32_t>(weaponId);
        *prevCell = static_cast<std::uint32_t>(old);  // 0x401b4630 delay slot
        setWeaponSpriteStatus(static_cast<std::int32_t>(weaponId), old);
        return static_cast<std::int32_t>(*cur);
    }

    // enable == 0 (drop): only act if dropping the CURRENT weapon.
    if (static_cast<std::int32_t>(weaponId) != static_cast<std::int32_t>(*cur)) {
        return static_cast<std::int32_t>(*cur);
    }

    const std::int32_t s1 = static_cast<std::int32_t>(weaponId);
    std::int32_t candidate = s1;
    for (;;) {
        candidate += 1;
        if (!(candidate < 10))
            candidate = 1;      // movz wrap 10 -> 1
        if (candidate == s1) {  // full cycle, none possessed
            const std::int32_t prev = static_cast<std::int32_t>(*prevCell);
            *cur = static_cast<std::uint32_t>(-1);  // 0x401b46ac delay slot
            setWeaponSpriteStatus(-1, prev);
            return static_cast<std::int32_t>(*cur);
        }
        const std::uint32_t entry = weaponTable + static_cast<std::uint32_t>(candidate * 7) * 4u;  // stride 0x1c
        const std::int32_t flag = static_cast<std::int32_t>(ps2ptr<const WeaponList>(entry)->ownedFlagId);
        if (_omakeSelectFlagChk(flag) != 0)
            break;  // possessed -> stop (beql falls through)
    }

    CancelSwordEffect();
    const std::int32_t old = static_cast<std::int32_t>(*cur);
    *cur = static_cast<std::uint32_t>(candidate);
    *prevCell = static_cast<std::uint32_t>(old);  // 0x401b46dc delay slot
    setWeaponSpriteStatus(candidate, old);
    return static_cast<std::int32_t>(*cur);
}

// Exact port of SCRPlayerLostWeapon (RETAIL GAMECORE 0x40179360)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170860 -- the previous weapon (not -1) goes to clearLWSAndSetupWeapon
// UPGRADED: mods -- SCRPlayerLostWeapon is hookable
inline void SCRPlayerLostWeapon(std::int32_t weaponId) {
    AOM_MOD_HOOK(SCRPlayerLostWeapon, weaponId);
    // a0 = gcGlobalVar+0x2B0, the player group's ADDRESS (addiu, not lw).
    const std::int32_t playerObj = static_cast<std::int32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
    if (playerObj == 0)
        return;

    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(playerObj))));
    // The old weapon is read in setIsWeapon's delay slot.
    const std::int32_t oldWeapon = aiWork->weaponType;
    const std::int32_t newWeapon = static_cast<std::int32_t>(setIsWeapon(weaponId, 0));
    aiWork->weaponType = newWeapon;

    if (newWeapon == weaponId)
        return;
    if (newWeapon == -1)
        return;

    clearLWSAndSetupWeapon(playerObj, oldWeapon);
}

}  // namespace gamecore

#endif  // AOM_PLAYER_LOSTWEAPON_RE_H
