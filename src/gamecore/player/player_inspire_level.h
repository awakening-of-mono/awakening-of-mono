#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of st_changePlayerInspireLevel (PREVIEW GAMECORE 0x401119E8)
// UPGRADED: mods -- st_changePlayerInspireLevel is hookable
inline void st_changePlayerInspireLevel(uint64_t level) {
    AOM_MOD_HOOK(st_changePlayerInspireLevel, level);
    stagemanager_createsubthread(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::loadStageAndUnloadPrevious), level, 0);
}

}  // namespace gamecore
