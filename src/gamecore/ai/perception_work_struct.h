#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A record of the scr_relposparam sheet (_SCRPerceptionParam, 0x28, no refs): perceptionExec's thresholds and
// updatePerceptionWork's timer limits.
struct SCRPerceptionParam {
    float nearRange;        // guess
    float nearHeight;       // guess
    float viewRange;        // guess
    float viewYawLimitDeg;  // guess
    float viewPitchMaxDeg;  // guess
    float viewPitchMinDeg;  // guess
    float lostTime;         // guess
    float seenDelay;        // guess
    float nearDelay;        // guess
    float soundHoldTime;    // guess
};
static_assert(offsetof(SCRPerceptionParam, nearRange) == 0x0);
static_assert(offsetof(SCRPerceptionParam, nearHeight) == 0x4);
static_assert(offsetof(SCRPerceptionParam, viewRange) == 0x8);
static_assert(offsetof(SCRPerceptionParam, viewYawLimitDeg) == 0xC);
static_assert(offsetof(SCRPerceptionParam, viewPitchMaxDeg) == 0x10);
static_assert(offsetof(SCRPerceptionParam, viewPitchMinDeg) == 0x14);
static_assert(offsetof(SCRPerceptionParam, lostTime) == 0x18);
static_assert(offsetof(SCRPerceptionParam, seenDelay) == 0x1C);
static_assert(offsetof(SCRPerceptionParam, nearDelay) == 0x20);
static_assert(offsetof(SCRPerceptionParam, soundHoldTime) == 0x24);
static_assert(sizeof(SCRPerceptionParam) == 0x28);

// perceptionExec's 16-byte result (SCRDataCtrlWork::perceptResult holds a copy).
struct PerceptionResult {
    std::uint32_t inView;       // guess
    std::uint32_t inNearRange;  // guess
    float yaw;                  // guess
    float pitch;                // guess
};
static_assert(offsetof(PerceptionResult, inView) == 0x0);
static_assert(offsetof(PerceptionResult, inNearRange) == 0x4);
static_assert(offsetof(PerceptionResult, yaw) == 0x8);
static_assert(offsetof(PerceptionResult, pitch) == 0xC);
static_assert(sizeof(PerceptionResult) == 0x10);

// SCRDataCtrlWork::perceptionWork (0x60): what perceptionExec reads as its paramStruct, and what
// updatePerceptionWork / forceSetPerceptionWork / setPerceptionParam maintain.
struct PerceptionWork {
    float alertPos[4];     // guess
    float lastSeenPos[4];  // guess
    float seenTimer;       // guess
    float nearTimer;       // guess
    float lostTimer;       // guess
    std::uint32_t lost;    // guess
    std::uint8_t pad30[0x10];
    std::uint32_t param;     // guess
    std::uint32_t focusDef;  // guess
    std::uint8_t pad48[0x4];
    std::uint32_t target;  // guess
    float targetDistXZ;    // guess
    float targetDist;      // guess
    float soundTimer;      // guess
    std::uint8_t pad5C[0x4];
};
static_assert(offsetof(PerceptionWork, alertPos) == 0x0);
static_assert(offsetof(PerceptionWork, lastSeenPos) == 0x10);
static_assert(offsetof(PerceptionWork, seenTimer) == 0x20);
static_assert(offsetof(PerceptionWork, nearTimer) == 0x24);
static_assert(offsetof(PerceptionWork, lostTimer) == 0x28);
static_assert(offsetof(PerceptionWork, lost) == 0x2C);
static_assert(offsetof(PerceptionWork, param) == 0x40);
static_assert(offsetof(PerceptionWork, focusDef) == 0x44);
static_assert(offsetof(PerceptionWork, target) == 0x4C);
static_assert(offsetof(PerceptionWork, targetDistXZ) == 0x50);
static_assert(offsetof(PerceptionWork, targetDist) == 0x54);
static_assert(offsetof(PerceptionWork, soundTimer) == 0x58);
static_assert(sizeof(PerceptionWork) == 0x60);

}  // namespace gamecore
