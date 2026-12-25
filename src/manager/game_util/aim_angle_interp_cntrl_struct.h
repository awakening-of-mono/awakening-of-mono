#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

struct AimAngleInterpCntrl {
    int32_t mode = 0;             // +0x00
    float speed = 4.0f;           // +0x04: interpolation speed
    float maxAngle = 1.5707961f;  // +0x08: 0x3FC90FD9
    float currentAngle = 0.0f;    // +0x0c
};
static_assert(offsetof(AimAngleInterpCntrl, mode) == 0x0);
static_assert(offsetof(AimAngleInterpCntrl, speed) == 0x4);
static_assert(offsetof(AimAngleInterpCntrl, maxAngle) == 0x8);
static_assert(offsetof(AimAngleInterpCntrl, currentAngle) == 0xC);
static_assert(sizeof(AimAngleInterpCntrl) == 0x10);

}  // namespace manager
