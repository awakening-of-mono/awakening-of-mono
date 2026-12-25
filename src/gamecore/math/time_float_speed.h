#pragma once

#include <cstdint>

namespace gamecore {

extern std::uint8_t* const gcGlobalVar;

struct TimeFVECTORInter {
    float startVec[4];    // +0x00
    float endVec[4];      // +0x10
    float currentVec[4];  // +0x20 (output)
    float totalTime;      // +0x30
    float remainingTime;  // +0x34
};

// Exact port of Init_TimeFloatSpeed (RETAIL GAMECORE 0x4015E538)
// UPGRADED: mods -- Init_TimeFloatSpeed is hookable
// UNRECOVERABLE: where the work pointer sits among the float arguments (GPR and FP pools are independent
// on the PS2, and no call site exists). CHOICE: first, as in Init_TimeFloatInter.
inline void Init_TimeFloatSpeed(void* work, float target, float start, float rate) {
    AOM_MOD_HOOK(Init_TimeFloatSpeed, work, target, start, rate);
    float* const w = static_cast<float*>(work);
    w[3] = rate;
    w[1] = target;
    w[2] = start;
    w[0] = start;
}

// Exact port of Update_TimeFloatSpeed (RETAIL GAMECORE 0x4015E550)
// UPGRADED: mods -- Update_TimeFloatSpeed is hookable
inline void Update_TimeFloatSpeed(void* work) {
    AOM_MOD_HOOK(Update_TimeFloatSpeed, work);
    float* const w = static_cast<float*>(work);
    const float target = w[1];
    float direction = 1.0f;
    if (target < w[0])
        direction = -1.0f;
    const float dt = gcGlobal()->gameDelta;
    const float value = w[2] + w[3] * direction * dt;
    w[2] = value;
    const bool overshot = (0.0f < direction) ? (target < value) : (value < target);
    if (overshot)
        w[2] = target;
}

}  // namespace gamecore

#include "../nico/nico_common.h"
// === end transitional wrapper ===
