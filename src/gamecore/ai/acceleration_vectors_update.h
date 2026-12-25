#pragma once
#include <cstdint>
#include "accel_curve_work_struct.h"

namespace gamecore {

// Exact port of updateAccelerationVectors (PREVIEW GAMECORE 0x40191E48)
// Name invented: not in the binary
// UPGRADED: mods -- updateAccelerationVectors is hookable
inline void updateAccelerationVectors(std::uintptr_t kiteAddr, std::uintptr_t accelCurve) {
    AOM_MOD_HOOK(updateAccelerationVectors, kiteAddr, accelCurve);
    AccelCurveWork* const w = reinterpret_cast<AccelCurveWork*>(accelCurve);
    float* vec20 = w->accelC;
    float* vec30 = w->startVel;
    float* vec40 = w->startAccel;
    float* vec50 = w->startPos;
    float* vec60 = w->endPos;
    float* vec70 = w->endVel;
    float value = w->curveTime;

    AI_GetAccelC3XYZ(value, vec20, vec30, vec40, vec50, vec60, vec70);
    AI_GetAccelA3XYZ(value, w->accelA, vec30, vec50, vec60, vec70, vec20);
    AI_GetAccelB3XYZ(value, w->accelB, vec30, vec40, vec50, vec60, vec20);

    float scale = w->scalarTarget;
    if (scale == 0.0f) {
        w->scalarAccelC = 0.0f;
        w->scalarAccelA = 0.0f;
        w->scalarAccelB = 0.0f;
        return;
    }

    w->scalarAccelC = AI_GetAccelC3(0.0f, 0.0f, 0.0f, 0.0f, scale, value);
    w->scalarAccelA = AI_GetAccelA3(0.0f, 0.0f, 0.0f, scale, value, w->scalarAccelC);
    w->scalarAccelB = AI_GetAccelB3(0.0f, 0.0f, 0.0f, 0.0f, value, w->scalarAccelC);
}

}  // namespace gamecore
