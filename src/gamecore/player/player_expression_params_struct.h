#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The player's expression type: bits 10..14 of the playing motion's MotionKind::cameraFlags, 1 with no motion.
// Named from the animations the retail ph_motion_def PLAYER rows of each type play, and the sound table
// (+0x48) that tells the bow rows from the harpoon rows (tools/list_motion_animations.py). Each End type
// holds the end1a / end2 / cancel rows of the type before it; isExpressionTypeUsePrev is 1 for exactly those.
enum PlayerExpressionType : std::int32_t {
    kPlayerExpressionDefault = 1,
    kPlayerExpressionBow = 2,  // arrow_shoot_*, on foot
    kPlayerExpressionHorseBow = 3,
    kPlayerExpressionHorseBowEnd = 4,
    kPlayerExpressionHorseBowLeft = 5,  // uma_arrow_shoot_l_*
    kPlayerExpressionHorseBowLeftEnd = 6,
    kPlayerExpressionHorseBowRight = 7,  // uma_arrow_shoot_r_*
    kPlayerExpressionHorseBowRightEnd = 8,
    kPlayerExpressionHorseStandBow = 9,  // standing on the horse (uma_standing)
    kPlayerExpressionHorseStandBowEnd = 10,
    kPlayerExpressionHorseStandBowBack = 11,  // uma_standing_back / turn_r / turn_l
    kPlayerExpressionHorseStandBowBackEnd = 12,
    kPlayerExpressionHarpoon = 13,  // harpoon_shoot_*, on foot
    kPlayerExpressionHorseHarpoon = 14,
    kPlayerExpressionHorseHarpoonEnd = 15,
    kPlayerExpressionHorseHarpoonLeft = 16,
    kPlayerExpressionHorseHarpoonLeftEnd = 17,
    kPlayerExpressionHorseHarpoonRight = 18,
    kPlayerExpressionHorseHarpoonRightEnd = 19,
    kPlayerExpressionHorseStandHarpoon = 20,
    kPlayerExpressionHorseStandHarpoonEnd = 21,
    kPlayerExpressionHorseStandHarpoonBack = 22,
    kPlayerExpressionHorseStandHarpoonBackEnd = 23,
    kPlayerExpressionSwordHoist = 24,  // hoist_sword_*, on foot
    kPlayerExpressionHorseSwordHoist = 25,
    kPlayerExpressionHorseStandSwordHoist = 26,
};

// The 40-byte record initPlayerExpressionParams fills.

struct PlayerExpressionParams {
    float interpDuration;     // guess
    float baseYaw;            // guess
    float posDeltaLimit;      // guess
    std::uint32_t posMotion;  // guess
    float negDeltaLimit;      // guess
    std::uint32_t negMotion;  // guess
    float yawScalePos;        // guess
    float yawScaleNeg;        // guess
    float pitchScalePos;      // guess
    float pitchScaleNeg;      // guess
};
static_assert(offsetof(PlayerExpressionParams, interpDuration) == 0x0);
static_assert(offsetof(PlayerExpressionParams, baseYaw) == 0x4);
static_assert(offsetof(PlayerExpressionParams, posDeltaLimit) == 0x8);
static_assert(offsetof(PlayerExpressionParams, posMotion) == 0xC);
static_assert(offsetof(PlayerExpressionParams, negDeltaLimit) == 0x10);
static_assert(offsetof(PlayerExpressionParams, negMotion) == 0x14);
static_assert(offsetof(PlayerExpressionParams, yawScalePos) == 0x18);
static_assert(offsetof(PlayerExpressionParams, yawScaleNeg) == 0x1C);
static_assert(offsetof(PlayerExpressionParams, pitchScalePos) == 0x20);
static_assert(offsetof(PlayerExpressionParams, pitchScaleNeg) == 0x24);
static_assert(sizeof(PlayerExpressionParams) == 0x28);

}  // namespace gamecore
