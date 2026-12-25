#pragma once
#include <cstdint>
#include <cstring>
#include "../../motion/move_ctrl_work_struct.h"

// Exact port of clearBirdCtrlState (RETAIL GAMECORE 0x40204428)
// Name invented: not in the binary
// UPGRADED: mods -- clearBirdCtrlState is hookable
inline void clearBirdCtrlState(uint8_t* work) {
    AOM_MOD_HOOK(clearBirdCtrlState, work);
    ::gamecore::BirdCtrlWork* const w = reinterpret_cast<::gamecore::BirdCtrlWork*>(work);
    w->moveSpeed = 0.0f;

    w->moveAccel = 0.0f;

    w->prevMoveAccel = 0.0f;

    w->roll = 0.0f;

    w->rollSpeed = 0.0f;

    alignas(16) static const uint32_t vf0[4] = {0, 0, 0, 0x3f800000u};  // (0,0,0,1.0f)
    std::memcpy(w->rotQuat, vf0, 16);

    std::memcpy(w->routeQuat, vf0, 16);
}
