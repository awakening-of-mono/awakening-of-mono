#pragma once
#include "../gamecore_cells_scalar.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of resetBirdCtrlParams (RETAIL GAMECORE 0x40204370)
// Name invented: not in the binary
// UPGRADED: mods -- resetBirdCtrlParams is hookable
inline void resetBirdCtrlParams(uint8_t* birdCtrlRaw) {
    AOM_MOD_HOOK(resetBirdCtrlParams, birdCtrlRaw);
    float constant = birdCtrlResetValue();
    BirdCtrlWork* const w = reinterpret_cast<BirdCtrlWork*>(birdCtrlRaw);

    w->steerTargetPos[3] = 1.0f;
    w->steerTargetPos[2] = constant;
    w->approachLocked = 0;
    w->attainReached = 0;
    w->steerTargetSpeed = 0.0f;
    w->steerTargetPos[0] = constant;
    w->steerTargetPos[1] = constant;
}

// Exact port of transformVectorWithNegation (PREVIEW GAMECORE 0x401E5088)
// Name invented: not in the binary
// UPGRADED: mods -- transformVectorWithNegation is hookable
//   VU0 pattern: vmulbc.x (negate via broadcast), vadd.
inline void transformVectorWithNegation(uint8_t* tmpRaw, uint8_t* dir, uint8_t* outPos) {
    AOM_MOD_HOOK(transformVectorWithNegation, tmpRaw, dir, outPos);
    using namespace vu0;

    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(tmpRaw);
    BirdCtrlWork* const birdCtrl = tmp->birdCtrlWork.get();

    float negFactor = -birdCtrl->routeAttackRadius;

    vec4f input = load(dir);
    vec4f scaled = vmulbc_x(input, {negFactor, negFactor, negFactor, negFactor});

    float yOffset = birdCtrl->routeAttackHeight;
    scaled.y += yOffset;

    vec4f base = load(tmp->passagePos);
    vec4f result = vadd_xyz(base, scaled);

    result.w = 1.0f;
    store(outPos, result);

    store(birdCtrl->routeAttackPos, result);
}

// Exact port of set_debug_camera_move_diff (RETAIL GAMECORE 0x401E52C8)
// UPGRADED: mods -- set_debug_camera_move_diff is hookable
inline void set_debug_camera_move_diff(float diffX, float diffY) {
    AOM_MOD_HOOK(set_debug_camera_move_diff, diffX, diffY);
    debugManualCameraBiasX() = diffX;
    debugManualCameraBiasY() = diffY;
}

}  // namespace gamecore
