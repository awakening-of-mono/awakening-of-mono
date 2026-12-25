#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "player_start.h"                  // kernel::xff_import rd32 / resolveImport
#include "../../kernel/pad/pad.h"          // kernel::getPadSystem (host pad backend) — leaf #5 seam
#include "../../kernel/math/quaternion.h"  // kernel::SetQuaternionByAxisRotate (0x4000F8B8)
#include "../../kernel/kernel.h"           // kernel::isysGroupForFirst / isysGroupForExit (player-obj fallback)

extern "C" {

// Exact port of GAMEUTIL_get_sight_on_angle_vel_ratio_float (PREVIEW GAMECORE 0x401083E8)
// UPGRADED: mods -- GAMEUTIL_get_sight_on_angle_vel_ratio_float is hookable
inline float GAMEUTIL_get_sight_on_angle_vel_ratio_float() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_angle_vel_ratio_float);
    std::int32_t m =
        static_cast<std::int32_t>(::gamecore::player_start_re::rd32(cell::gamecore::sightOnAngleVelRatio));  // sect 5 base 0x40208df0 + 0x1d8
    if (m == 8)
        return 1.0f;
    if (m < 8) {
        float r = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(m), 0.0f, 8.0f);
        return ::manager::GAMEUTIL_get_interp_value(1.0f, 0.5f, r);
    }
    float r = ::manager::GAMEUTIL_get_dist_ratio(static_cast<float>(m), 8.0f, 15.0f);
    return ::manager::GAMEUTIL_get_interp_value(2.0f, 1.0f, r);
}

}  // extern "C"
