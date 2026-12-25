#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../ios/isys_accessors.h"
#include "../motion/reset_base_move_fields.h"
#include "../boss/worm/worm_base_move_tuning.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of createAttackWork (RETAIL GAMECORE 0x402151B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F44E0 -- script control work offsets
// UPGRADED: mods -- createAttackWork is hookable
inline void createAttackWork(void* selfObj) {
    AOM_MOD_HOOK(createAttackWork, selfObj);
    ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(selfObj);
    reinterpret_cast<uint32_t&>(scrWork->attackCooldown) = 0;
    scrWork->attackTable.addr = 0;
    ::resetAttackWork(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(selfObj)));
}

}  // namespace gamecore
