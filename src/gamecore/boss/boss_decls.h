#pragma once

#include "../../kernel/math/vec.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../gamestat/game_flags.h"

#include <cstdint>
#include <vector>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

// Struct sizes confirmed from decompilation
constexpr int BOSS_PART_SIZE = 0x68;
constexpr int BOSS_STATUS_SIZE = 0xB8;
constexpr int BOSS_WEAKPOINT_SIZE = 0x78;
constexpr float BOSS_ARMOR_THRESHOLD = 0x1.9999980000000p-2;  // 0x3ecccccc from IsBossDeathNextAttack
constexpr uint32_t BOSS_COL_ATTR_MASK = 0x3f0;                // from getBossPartsCurDamage
}  // namespace gamecore
