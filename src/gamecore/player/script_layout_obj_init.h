#pragma once

#include <cstdint>
#include <cstring>                           // std::memcpy (SetGeometryPointerNodePosState leaf stores)
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr -- page-0 shadow

#include "weapon/scr_setup_weapon_player.h"
#include "scr_player_motion.h"
#include "../../manager/character/character_class_struct.h"
#include "weapon_list_struct.h"

namespace gamecore {
namespace weaponfx_re {

// Exact port of player_setWeaponScriptSwitch (RETAIL GAMECORE 0x40179F58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171278 -- character class offsets
// UPGRADED: mods -- player_setWeaponScriptSwitch is hookable
void player_setWeaponScriptSwitch(std::int32_t playerObj, int weaponList) {
    AOM_MOD_HOOK(player_setWeaponScriptSwitch, playerObj, weaponList);
    ::manager::CharacterClass* const cc0 =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)))));
    uint32_t resolved1 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(weaponList) +
                             static_cast<uint32_t>(offsetof(WeaponList, scriptSwitch0Ref));  // 40171294
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolved1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    cc0->scriptSwitches[0] = resolved1;
    ::manager::CharacterClass* const cc1 =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)))));
    uint32_t resolved2 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(weaponList) +
                             static_cast<uint32_t>(offsetof(WeaponList, scriptSwitch1Ref));  // 40171308
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolved2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    cc1->scriptSwitches[1] = resolved2;
}

}  // namespace weaponfx_re
}  // namespace gamecore
