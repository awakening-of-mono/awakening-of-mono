#pragma once
#include <cstdint>
#include "arrow_node_struct.h"

namespace manager {
uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag);
}

namespace gamecore {

// Exact port of arrowListStateMachine (RETAIL GAMECORE 0x40134C98), unnamed FUN_40134c98
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130068 -- s16 state at +0xA0 from the hit kind (+0x4C) and weapon kind (+0x48), +0x98 timer, access switch off
// UPGRADED: mods -- arrowListStateMachine is hookable
inline void arrowListStateMachine(ArrowNode* node) {
    AOM_MOD_HOOK(arrowListStateMachine, node);
    node->stateTime = 0.0f;
    ::manager::SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(node->layoutObj), 0);

    int16_t* const state = &node->state;
    const int32_t hitKind = node->hitKind;
    if (hitKind == 1) {
        const int32_t kind = node->kind;
        if (kind == kArrowKindBow || kind == kArrowKindSoundBow)
            *state = kArrowStateStuck;
        else if (kind == kArrowKindBombBow)
            *state = kArrowStateBombHit;
        else if (kind == kArrowKindHarpoon)
            *state = kArrowStateHarpoonStuck;
        return;
    }
    if (hitKind == 0 || hitKind == 2)
        *state = kArrowStateRebound;
}

}  // namespace gamecore
