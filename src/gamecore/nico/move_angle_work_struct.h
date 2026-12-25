#pragma once

#include <cstddef>

namespace gamecore {

struct MoveAngleWork {
    float velocity;  // +0x00: current angular velocity
    float initVelocity;  // guess
    float accel;         // guess
    float slowDownAngle;    // guess
    float slowDownPower;    // guess
    float maxVelocity;      // guess
    float slowMaxVelocity;  // guess
};
static_assert(offsetof(MoveAngleWork, velocity) == 0x0);
static_assert(offsetof(MoveAngleWork, initVelocity) == 0x4);
static_assert(offsetof(MoveAngleWork, accel) == 0x8);
static_assert(offsetof(MoveAngleWork, slowDownAngle) == 0xC);
static_assert(offsetof(MoveAngleWork, slowDownPower) == 0x10);
static_assert(offsetof(MoveAngleWork, maxVelocity) == 0x14);
static_assert(offsetof(MoveAngleWork, slowMaxVelocity) == 0x18);
static_assert(sizeof(MoveAngleWork) == 0x1C);

}  // namespace gamecore
