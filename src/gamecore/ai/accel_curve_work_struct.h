#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// updateAccelerationVectors' work: the DeathTentacleCurve vector block, then scalar curve terms.
struct AccelCurveWork {   // guess
    float accelA[4];      // guess
    float accelB[4];      // guess
    float accelC[4];      // guess
    float startVel[4];    // guess
    float startAccel[4];  // guess
    float startPos[4];    // guess
    float endPos[4];      // guess
    float endVel[4];      // guess
    std::uint8_t pad80[0x10];
    float curveTime;  // guess
    float
        scalarTarget;  // the scalar curve end value (0 or 1); AI_GetAccelC3 accelB, AI_GetTimeFromAccelC3 minTime // guess
    float scalarAccelA;  // guess
    float scalarAccelB;  // guess
    float scalarAccelC;  // guess
};
static_assert(offsetof(AccelCurveWork, accelA) == 0x0);
static_assert(offsetof(AccelCurveWork, accelB) == 0x10);
static_assert(offsetof(AccelCurveWork, accelC) == 0x20);
static_assert(offsetof(AccelCurveWork, startVel) == 0x30);
static_assert(offsetof(AccelCurveWork, startAccel) == 0x40);
static_assert(offsetof(AccelCurveWork, startPos) == 0x50);
static_assert(offsetof(AccelCurveWork, endPos) == 0x60);
static_assert(offsetof(AccelCurveWork, endVel) == 0x70);
static_assert(offsetof(AccelCurveWork, curveTime) == 0x90);
static_assert(offsetof(AccelCurveWork, scalarTarget) == 0x94);
static_assert(offsetof(AccelCurveWork, scalarAccelA) == 0x98);
static_assert(offsetof(AccelCurveWork, scalarAccelB) == 0x9C);
static_assert(offsetof(AccelCurveWork, scalarAccelC) == 0xA0);

}  // namespace gamecore
