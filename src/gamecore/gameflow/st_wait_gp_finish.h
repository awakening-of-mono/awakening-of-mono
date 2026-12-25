#pragma once

#include <cstdint>

namespace gamecore {

inline void scrRun();
// Exact port of st_WaitGPFinish (PREVIEW GAMECORE 0x401174D0)
// UPGRADED: mods -- st_WaitGPFinish is hookable
inline void st_WaitGPFinish(int64_t ticks) {
    AOM_MOD_HOOK(st_WaitGPFinish, ticks);
    int64_t* gpfinishctrCell =
        ::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(cell::gamecore::gpfinishctr));
    int64_t targetCounter = *gpfinishctrCell + ticks;
    while (*gpfinishctrCell < targetCounter) {
        ::gamecore::scrRun();
    }
}

}  // namespace gamecore

#include "../demo/demo_common.h"
// === end transitional wrapper ===
