#pragma once

#include "../../../kernel/memory/ps2_memory.h"
#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncSetFallRockTimer (RETAIL GAMECORE 0x40160E70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A258 -- character work offsets
// UPGRADED: mods -- SCRFuncSetFallRockTimer is hookable
inline void SCRFuncSetFallRockTimer() {
    AOM_MOD_HOOK(SCRFuncSetFallRockTimer);
    uint64_t boss =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (boss != 0) {  // 0x40160e84 beq v0,zero,0x40160ecc
        ::gamecore::KirinWork* const aiWork = static_cast<::gamecore::KirinWork*>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(boss)))));
        if (aiWork->fallRockTimerSetFlag != 0) {         // 0x40160ea0/0x40160ea4
            float timer = aiWork->fallRockTimer + 0.5f;  // 0x40160eac/0x40160eb8
            aiWork->fallRockTimer = timer;               // 0x40160ec4 (delay slot)
            if (5.0f < timer) {                          // 0x40160ebc c.olt.s f2,f0
                aiWork->fallRockTimer = 5.0f;            // 0x40160ec8 swc1 f2
            }
        }
    }
}

}  // namespace gamecore
