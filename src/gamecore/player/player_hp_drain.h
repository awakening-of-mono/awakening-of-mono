#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// Unknown GAMECORE functions in 0x40145xxx range

namespace gamecore {
void addPlayerHp(float delta);  // 0x4011B360
float getPlayerHp();            // 0x4011B2B8
void setPlayerHp(float hp);     // 0x4011B2C8
}

namespace gamecore {
inline void updateArrowThrustWork(void* obj, uint8_t* work);
}

// Exact port of runPlayerHpDrainLoop (RETAIL GAMECORE 0x4014AED8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401453D8 -- each frame also runs updateArrowThrustWork on the start
// UPGRADED: mods -- runPlayerHpDrainLoop is hookable
// argument's +0x10 block
//   Per-frame player HP drain script. When script state at GetDamageClass()
//   equals 3, subtracts 1.0 HP and clamps negative HP back to 1.0.
inline void runPlayerHpDrainLoop(void* arg) {
    AOM_MOD_HOOK(runPlayerHpDrainLoop, arg);
    uint8_t* const thrustWork = static_cast<uint8_t*>(arg) + 0x10;
    uint64_t work = ::kernel::isysGetThisSubThread();
    while (true) {
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)));
        auto* state = reinterpret_cast<int32_t*>(
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work))));
        if (*state == 3) {
            ::gamecore::addPlayerHp(-1.0f);
            if (::gamecore::getPlayerHp() < 0.0f) {
                ::gamecore::setPlayerHp(1.0f);
            }
        }
        ::gamecore::updateArrowThrustWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)), thrustWork);
        ::gamecore::scrRunM(1);
    }
}

#include "../animation/pendulum_side_friction.h"
// === end transitional wrapper ===
