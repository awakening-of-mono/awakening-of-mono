#pragma once

#include <cstdint>
#include <cmath>
#include "move_angle_work_struct.h"

namespace gamecore {

// Exact port of GAMEUTIL_constructor_move_angle (RETAIL GAMECORE 0x40109D98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109298 -- 50 / 100 degrees and the deg->rad step 1 ulp up
// UPGRADED: mods -- GAMEUTIL_constructor_move_angle is hookable
inline void GAMEUTIL_constructor_move_angle(MoveAngleWork& w) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_move_angle, w);
    w.velocity = 0;               // jal GAMEUTIL_reset_move_angle -> *(a0) = 0
    w.initVelocity = 0x1.becde4p-1f;  // 0x3F5F66F2  = 50° in radians
    w.accel = 0x1.0c1522p+0f;         // 0x3F860A91  = 60° in radians
    w.slowDownAngle = 0x1.becde4p-1f;    // 0x3F5F66F2  = 50° in radians
    w.slowDownPower = 0x1.999998p-1f;    // 0x3F4CCCCC  ≈ 0.8 (NOT the nearest float to 0.8)
    w.maxVelocity = 0x1.becde4p+0f;      // 0x3FDF66F2  = 100° in radians
    w.slowMaxVelocity = 0x1.1df46ap-6f;  // 0x3C8EFA35  = 1° in radians (the deg->rad constant)
}

// Exact port of GAMEUTIL_reset_move_angle (PREVIEW GAMECORE 0x40109310): TWO instructions, frameless.
// UPGRADED: mods -- GAMEUTIL_reset_move_angle is hookable
inline void GAMEUTIL_reset_move_angle(MoveAngleWork& w) {
    AOM_MOD_HOOK(GAMEUTIL_reset_move_angle, w);
    w.velocity = 0;
}

// Exact port of GAMEUTIL_begin_move_angle (PREVIEW GAMECORE 0x40109398): TWO instructions, frameless,
// UPGRADED: mods -- GAMEUTIL_begin_move_angle is hookable
inline void GAMEUTIL_begin_move_angle(MoveAngleWork& w) {
    AOM_MOD_HOOK(GAMEUTIL_begin_move_angle, w);
    w.velocity = 0;
}

// Exact port of GAMEUTIL_get_cur_velocity_move_angle (PREVIEW GAMECORE 0x40109490).
// UPGRADED: mods -- GAMEUTIL_get_cur_velocity_move_angle is hookable
inline float GAMEUTIL_get_cur_velocity_move_angle(const MoveAngleWork& w) {
    AOM_MOD_HOOK(GAMEUTIL_get_cur_velocity_move_angle, w);
    return w.velocity;
}

// --- Utility ---

}  // namespace gamecore

#include "../math/move_angle_quaternion.h"
// === end transitional wrapper ===
