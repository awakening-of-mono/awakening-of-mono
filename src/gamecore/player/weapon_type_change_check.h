#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x401c4xxx range

namespace gamecore {
inline void fadeout_weakpoint_effect();  // player/player_clear_lws.h
}

// Exact port of cancel_fadeout_weakpoint_effect (RETAIL GAMECORE 0x4014DB78)
// UPGRADED: mods -- cancel_fadeout_weakpoint_effect is hookable
inline void cancel_fadeout_weakpoint_effect() {
    AOM_MOD_HOOK(cancel_fadeout_weakpoint_effect);
    if (weakpointEffectEnable() == 0) {  // 4014db7c/80
        return;
    }
    ::gamecore::GlowSlot* slot = glowSlots();
    for (int i = 7; i >= 0; --i, ++slot) {  // 4014db88 / 4014dbac
        std::uint32_t* const state = &slot->state;
        if (*state - 2u < 2u) {  // 4014db94/98 sltiu
            *state = 0;          // 4014dba0 sw zero,4(v1)
        }
    }
}

// Exact port of checkChangeWeaponTypeSwordToOther (RETAIL GAMECORE 0x401C4210)
// UPGRADED: mods -- checkChangeWeaponTypeSwordToOther is hookable
inline void checkChangeWeaponTypeSwordToOther(int32_t oldType, int32_t newType) {
    AOM_MOD_HOOK(checkChangeWeaponTypeSwordToOther, oldType, newType);
    if (oldType == newType) {
        return;
    }

    bool oldIsSword = (oldType > 0 && oldType < 4);
    bool newIsSword = (newType > 0 && newType < 4);

    if (oldIsSword && !newIsSword) {
        // Transitioning from sword to other weapon
        ::gamecore::fadeout_weakpoint_effect();
    } else if (!oldIsSword && newIsSword) {
        // Transitioning from other weapon to sword
        cancel_fadeout_weakpoint_effect();
    }
}
