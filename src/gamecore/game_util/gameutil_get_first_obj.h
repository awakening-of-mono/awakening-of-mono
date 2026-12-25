#pragma once

#include "../../kernel/platform/coop_context_backend.h"

namespace gamecore {

// Exact port of GAMEUTIL_get_first_obj (PREVIEW GAMECORE 0x401085C8)
// UPGRADED: coop -- in player 2's context the player and horse groups answer player 2's objects
// UPGRADED: mods -- GAMEUTIL_get_first_obj is hookable
// The host isysGroupForFirst returns the node's object, so the `lw s0,0(v0)` at 0x401085E8 is folded in.
uint64_t GAMEUTIL_get_first_obj(unsigned int groupId) {
    AOM_MOD_HOOK(GAMEUTIL_get_first_obj, groupId);
    if (const std::uint32_t coopObj = ::kernel::platform::coop::groupFirstOverride(groupId))
        return coopObj;
    int32_t obj = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupId));
    if (obj)
        ::kernel::isysGroupForExit(obj);
    return static_cast<uint64_t>(static_cast<uint32_t>(obj));
}

}  // namespace gamecore
