#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of CloseTimeAttackMenu (RETAIL GAMECORE 0x401C71A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0CC0 -- g_TimeAttack menu flags at +0xC (preview +0x8)
// UPGRADED: mods -- CloseTimeAttackMenu is hookable
inline void CloseTimeAttackMenu(uint32_t param) {
    AOM_MOD_HOOK(CloseTimeAttackMenu, param);
    std::uint32_t* const menuFlags = &g_TimeAttack()->closeFlags;
    if (param == 1) {        // 401c71ac bne a0,v0
        *menuFlags |= ::gamecore::kTaCloseAll;  // 401c71bc ori / 401c71c4 sw
    } else {
        *menuFlags |= param;  // 401c71d0 or  / 401c71d8 sw
    }
}

}  // namespace gamecore
