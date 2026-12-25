#pragma once
#include "ai_util_vector_decls.h"
#include "../../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)

namespace gamecore {

// Exact port of AI_UpdateVelocity (PREVIEW GAMECORE 0x4018AFA8)
// UPGRADED: mods -- AI_UpdateVelocity is hookable
inline int32_t AI_UpdateVelocity(float target, float rate, float* current) {
    AOM_MOD_HOOK(AI_UpdateVelocity, target, rate, current);
    // 0x40209190 == gcGlobalVar+0x190 (reloc-named above), read directly as the binary does.
    const float delta = gcGlobal()->animeDelta;

    float value = *current;
    bool clamped;
    if (value < target) {
        value = value + rate * delta;
        clamped = (target < value);  // c.olt.s f12,f1
    } else {
        value = value - rate * delta;
        clamped = (value < target);  // c.olt.s f1,f12
    }
    bool stillApproaching = true;  // v1 = 1 from the delay slot at 0x4018afb4
    if (clamped) {
        value = target;            // mov.s f1,f12
        stillApproaching = false;  // daddu v1,zero,zero
    }
    *current = value;  // swc1 f1,0(a0) on both exits
    return stillApproaching;
}

// Exact port of AI_GetRandomVelocity (PREVIEW GAMECORE 0x4018B008):
// UPGRADED: mods -- AI_GetRandomVelocity is hookable
inline void AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel, float* timer,
                                 float* elapsed) {
    AOM_MOD_HOOK(AI_GetRandomVelocity, minVel, maxVel, scale, duration, outVel, timer, elapsed);
    if (*timer <= *elapsed) {
        const float rnd = ::kernel::iosGetRandom();  // 4018b058 jal 0x400117F8
        *outVel = (minVel + (maxVel - minVel) * rnd) * scale;
        *timer = duration;
        *elapsed = 0.0f;
    }
}

// Exact port of AI_GetRandomRange (PREVIEW GAMECORE 0x4018B0A8).
// UPGRADED: mods -- AI_GetRandomRange is hookable
inline float AI_GetRandomRange(float minVal, float maxVal) {
    AOM_MOD_HOOK(AI_GetRandomRange, minVal, maxVal);
    float range = maxVal - minVal;
    float rnd = ::kernel::iosGetRandom();
    return minVal + range * rnd;
}

// Exact port of AI_GetMotionBasicVelocity (PREVIEW GAMECORE 0x4018B0E8):
// UPGRADED: mods -- AI_GetMotionBasicVelocity is hookable
inline void AI_GetMotionBasicVelocity(float* out, const float* velocity, float inputParam) {
    AOM_MOD_HOOK(AI_GetMotionBasicVelocity, out, velocity, inputParam);
    using namespace vu0;

    const float timeScale = gcGlobal()->animeDelta;

    // Line b0f4-b0f8: If time scale is zero, use default
    float scaleFactor;
    if (timeScale == 0.0f) {
        // Lines b110-b124: Use constant 0.0333667 (1/30 frame time)
        const float DEFAULT_TIME = 0.0333667f;  // 0x3d08ab85 in hex
        scaleFactor = ::vu0::ps2_div(1.0f, (inputParam * DEFAULT_TIME));
    } else {
        // Lines b100-b130: Use time scale
        scaleFactor = ::vu0::ps2_div(1.0f, (timeScale * inputParam));
    }

    // Lines b138-b144: VU0 SIMD scalar multiply
    // lqc2 vf5, 0(a1) - load velocity vector
    vec4f vf5 = load(velocity);

    // qmtc2 v0, vf6 - move scalar to VU0 register
    // vmulbc.x vf5, vf5, vf6 - multiply vector by scalar (broadcast x)
    vf5 = vmulbc_x(vf5, vec4f{scaleFactor, 0, 0, 0});

    // sqc2 vf5, 0(a0) - store result
    store(out, vf5);
}

}  // namespace gamecore
