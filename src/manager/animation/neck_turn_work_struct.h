#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The neck-turn work begin_neck_turn, doit_neck_turn and request_end_neck_turn share (their int32 word array).
// No size: no allocation of it is ported.
struct NeckTurnWork {              // guess
    std::int32_t returningToRest;  // set past an angle limit by motionBlendWeightUpdate  // guess
    std::uint8_t pad04[0xC];
    float quat10[4];
    float quat20[4];
    std::int32_t active;        // begin_neck_turn sets it; doit_neck_turn does nothing while 0  // guess
    std::int32_t endRequested;  // request_end_neck_turn sets it while active  // guess
};
static_assert(offsetof(NeckTurnWork, returningToRest) == 0x00);
static_assert(offsetof(NeckTurnWork, quat10) == 0x10);
static_assert(offsetof(NeckTurnWork, quat20) == 0x20);
static_assert(offsetof(NeckTurnWork, active) == 0x30);
static_assert(offsetof(NeckTurnWork, endRequested) == 0x34);

// One of the three 0x28-byte records of the neck-turn sheet doit_neck_turn resolves (one per axis); every angle is in
// degrees, scaled by pi/180 where it is read.
struct NeckTurnLimit {
    std::uint8_t pad00[0xC];
    float limitDeg;      // past it motionBlendWeightUpdate sends the neck back to rest  // guess
    float lowDeg;        // guess
    float lowRateDeg;    // guess
    float highSpanDeg;   // guess
    float highStartDeg;  // guess
    float highEndDeg;    // guess
    std::uint8_t pad24[0x4];
};
static_assert(offsetof(NeckTurnLimit, limitDeg) == 0x0C);
static_assert(offsetof(NeckTurnLimit, lowDeg) == 0x10);
static_assert(offsetof(NeckTurnLimit, lowRateDeg) == 0x14);
static_assert(offsetof(NeckTurnLimit, highSpanDeg) == 0x18);
static_assert(offsetof(NeckTurnLimit, highStartDeg) == 0x1C);
static_assert(offsetof(NeckTurnLimit, highEndDeg) == 0x20);
static_assert(sizeof(NeckTurnLimit) == 0x28);

}  // namespace manager
