#pragma once

#include "../../../kernel/memory/ps2_memory.h"
#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncSetFallRockTimerAndSetGroundDestFlag (RETAIL GAMECORE 0x40160E00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A1E8 -- character work offsets
// UPGRADED: mods -- SCRFuncSetFallRockTimerAndSetGroundDestFlag is hookable
inline void SCRFuncSetFallRockTimerAndSetGroundDestFlag() {
    AOM_MOD_HOOK(SCRFuncSetFallRockTimerAndSetGroundDestFlag);
    uint64_t boss =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));

    if (boss != 0) {  // 0x40160e14 beq v0,zero,0x40160e64
        ::gamecore::KirinWork* const aiWork = static_cast<::gamecore::KirinWork*>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(boss)))));

        if (aiWork->fallRockTimerSetFlag != 0) {  // 0x40160e30/0x40160e34
            float timer = aiWork->fallRockTimer + 0.5f;
            aiWork->fallRockTimer = timer;  // 0x40160e54 (delay slot)

            if (5.0f < timer) {                // 0x40160e4c c.olt.s f2,f0
                aiWork->fallRockTimer = 5.0f;  // 0x40160e58 swc1 f2
            }

            aiWork->groundDestFlag = 1;  // ground-dest flag
        }
    }
}

}  // namespace gamecore
