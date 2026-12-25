#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// --- Motion speed control ---

constexpr float MOTSPD_TWO_PI = 6.283185f;  // 0x40c90fda
constexpr float MOTSPD_PI = 3.1415925f;
constexpr float MOTSPD_INV_PI = 0.31830987f;  // 1/PI

}  // namespace gamecore
