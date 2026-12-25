#pragma once

#include <cstdint>
#include "worm_reset_attain_limit_seeds.h"

namespace gamecore {
inline void _resetBaseMoveWork(void*, void*);                               // 0x401DF408
inline void resetVelocityWormCtrlWork(uint64_t selfObj, int wormCtrlWork);  // 0x401F30B8
}  // namespace gamecore

// Exact port of init_base_move_tuning (RETAIL GAMECORE 0x40213B98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F30D8 -- worm ctrl work offsets; pitch limits -pi/+pi, new fields cleared
// UPGRADED: mods -- init_base_move_tuning is hookable
inline void init_base_move_tuning(std::uint64_t obj, std::uint8_t* wormCtrlWork) {
    AOM_MOD_HOOK(init_base_move_tuning, obj, wormCtrlWork);
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(wormCtrlWork);
    ::gamecore::_resetBaseMoveWork(reinterpret_cast<void*>(obj), wormCtrlWork);
    ::gamecore::resetVelocityWormCtrlWork(obj, static_cast<int>(reinterpret_cast<std::uintptr_t>(wormCtrlWork)));
    // lwc1/swc1: a raw float bit-copy.
    workObj->attainSpeed = workObj->maxAttainSpeed;
    workObj->worldPitchLimitLower = -0x1.921fb4p+1f;  // -pi
    workObj->worldPitchLimitUpper = 0x1.921fb4p+1f;   // pi
    workObj->middleTarget = 1;
    workObj->fallGravCoff = -5.0f;
    workObj->maxFallSpeed = 10.0f;
    workObj->groundFrictionCoff = -0.5f;
    workObj->underFrictionCoff = -2.0f;
    workObj->chkKeepHit = 0;
    workObj->rotColCheck = 0;
    workObj->obstacle = 0;
    workObj->selfEvasionUp = 0;
    wormResetAttainLimitSeeds(wormCtrlWork);
}
