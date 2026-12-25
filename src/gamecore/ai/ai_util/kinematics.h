#pragma once
#include "ai_util_vector_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/motion/motion_kind_struct.h"
#include "../../../manager/geometry/script_obj_def_struct.h"

namespace gamecore {

// Exact port of AI_GetAccelB (PREVIEW GAMECORE 0x4018B150)
// UPGRADED: mods -- AI_GetAccelB is hookable
//   Deceleration formula for approaching a target.
inline float AI_GetAccelB(float currentPos, float targetPos, float velocity, float time) {
    AOM_MOD_HOOK(AI_GetAccelB, currentPos, targetPos, velocity, time);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float dx = (currentPos - targetPos) - (currentPos - ::vu0::ps2_div(velocity, time)) * 3.0f;
    return ::vu0::ps2_div((dx + dx), time);
}

// Exact port of AI_GetAccelA (PREVIEW GAMECORE 0x4018B1A8).
// UPGRADED: mods -- AI_GetAccelA is hookable
//   Kinematic equation: a = 2*(dx - v0*t) / t^2
//   Computes required acceleration to reach target displacement in given time.
inline float AI_GetAccelA(float currentPos, float targetPos, float time, float velocity) {
    AOM_MOD_HOOK(AI_GetAccelA, currentPos, targetPos, time, velocity);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float dx = (targetPos - currentPos) - velocity * time;
    return ::vu0::ps2_div((dx + dx), (time * time));
}

// Exact port of AI_GetAccelA_at0 (PREVIEW GAMECORE 0x4018B1F0)
// UPGRADED: mods -- AI_GetAccelA_at0 is hookable
//   Simplified acceleration when starting velocity = 0.
inline float AI_GetAccelA_at0(float currentPos, float targetPos, float time) {
    AOM_MOD_HOOK(AI_GetAccelA_at0, currentPos, targetPos, time);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    return ::vu0::ps2_div(((targetPos - currentPos) * -2.0f), (time * time));
}

// Exact port of AI_GetAccelB_at0 (PREVIEW GAMECORE 0x4018B238):
// UPGRADED: mods -- AI_GetAccelB_at0 is hookable
//   Simplified deceleration.
inline float AI_GetAccelB_at0(float currentPos, float targetPos, float time) {
    AOM_MOD_HOOK(AI_GetAccelB_at0, currentPos, targetPos, time);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float dx = targetPos - currentPos;
    return ::vu0::ps2_div((dx + dx), time);
}

// Exact port of AI_GetAccelA3 (PREVIEW GAMECORE 0x4018B270)
// UPGRADED: mods -- AI_GetAccelA3 is hookable
//   Cubic acceleration spline.
inline float AI_GetAccelA3(float vel, float pos0, float pos1, float accel, float time, float endVel) {
    AOM_MOD_HOOK(AI_GetAccelA3, vel, pos0, pos1, accel, time, endVel);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float t2 = time * time;
    return (::vu0::ps2_div(-2.0f, t2)) *
           ((((::vu0::ps2_div(6.0f, t2)) * (pos1 - pos0) - (endVel + endVel)) - (::vu0::ps2_div(6.0f, time)) * vel) -
            accel);
}

// Exact port of AI_GetAccelA3XYZ (PREVIEW GAMECORE 0x4018B2E8)
// UPGRADED: mods -- AI_GetAccelA3XYZ is hookable
// All VU0 ops are .xyzw, so all four lanes are computed; the result is written through a0.
//   (time, outVec, velVec, pos0Vec, pos1Vec, accelVec, endVelVec)
//   result = -2/t^2 * (6/t^2*(pos1-pos0) - 2*endVel - 6/t*vel - accel)
inline void AI_GetAccelA3XYZ(float time, float* out, const float* vel, const float* pos0, const float* pos1,
                             const float* accel, const float* endVel) {
    AOM_MOD_HOOK(AI_GetAccelA3XYZ, time, out, vel, pos0, pos1, accel, endVel);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float t2 = time * time;
    float k1 = ::vu0::ps2_div(6.0f, t2);
    float k2 = ::vu0::ps2_div(6.0f, time);
    float k3 = ::vu0::ps2_div(-2.0f, t2);
    for (int i = 0; i < 4; i++) {
        float v = k1 * (pos1[i] - pos0[i]) - 2.0f * endVel[i] - k2 * vel[i] - accel[i];
        out[i] = k3 * v;
    }
}

// Exact port of AI_GetAccelB3 (PREVIEW GAMECORE 0x4018B3E0)
// UPGRADED: mods -- AI_GetAccelB3 is hookable
// Order differs from AI_GetAccelA3: f13 is accel and the position pair is f14/f15 (0x4018B3F4 `sub.s f15,f15,f14`).
inline float AI_GetAccelB3(float vel, float accel, float pos0, float pos1, float time, float endVel) {
    AOM_MOD_HOOK(AI_GetAccelB3, vel, accel, pos0, pos1, time, endVel);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;                    // 4018b3ec/f0/f8
    return (::vu0::ps2_div(6.0f, (time * time))) *  // 4018b434, and f1 on the LEFT
           ((::vu0::ps2_div(4.0f, time)) * (pos1 - pos0) - accel - vel * 3.0f - endVel * time);
}

// Exact port of AI_GetAccelB3XYZ (PREVIEW GAMECORE 0x4018B450)
// UPGRADED: mods -- AI_GetAccelB3XYZ is hookable
// Vectorised AI_GetAccelB3:
//   result = 6/t^2 * (4/t*(pos1-pos0) - accel - 3*vel - endVel*t)
// All VU0 ops are .xyzw, so the w lane is computed too.
inline void AI_GetAccelB3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                             const float* pos1, const float* endVel) {
    AOM_MOD_HOOK(AI_GetAccelB3XYZ, time, out, vel, accel, pos0, pos1, endVel);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float k1 = ::vu0::ps2_div(4.0f, time);
    float k2 = ::vu0::ps2_div(6.0f, (time * time));
    for (int i = 0; i < 4; i++) {
        float v = k1 * (pos1[i] - pos0[i]) - accel[i] - 3.0f * vel[i] - endVel[i] * time;
        out[i] = k2 * v;
    }
}

// Exact port of AI_GetAccelC3 (PREVIEW GAMECORE 0x4018B538):
// UPGRADED: mods -- AI_GetAccelC3 is hookable
//   (vel0, vel1, pos0, pos1, accelB, time) -- 3rd derivative of cubic spline.
// The clamp is AI_MIN_TIME_STEP (0x3D08AB85 at 0x4018B538), not the 0.1f floor AI_GetTimeFromAccelC3 uses.
inline float AI_GetAccelC3(float vel0, float vel1, float pos0, float pos1, float accelB, float time) {
    AOM_MOD_HOOK(AI_GetAccelC3, vel0, vel1, pos0, pos1, accelB, time);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    return ::vu0::ps2_div(((::vu0::ps2_div(12.0f, time)) * (pos1 - pos0) - (vel1 + vel0) * 6.0f + accelB * time), time);
}

// Exact port of AI_GetAccelC3XYZ (PREVIEW GAMECORE 0x4018B5A0):
// UPGRADED: mods -- AI_GetAccelC3XYZ is hookable
//   (time, outVec, velVec, accelVec, pos0Vec, pos1Vec, endVelVec)
//   Vectorized version of AI_GetAccelC3.
//   result = (1/t) * (12/t*(pos1-pos0) - 6*(accel+vel) + endVel*t)
inline void AI_GetAccelC3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                             const float* pos1, const float* endVel) {
    AOM_MOD_HOOK(AI_GetAccelC3XYZ, time, out, vel, accel, pos0, pos1, endVel);
    if (time < AI_MIN_TIME_STEP)
        time = AI_MIN_TIME_STEP;
    float k1 = ::vu0::ps2_div(12.0f, time);
    float invT = ::vu0::ps2_div(1.0f, time);
    for (int i = 0; i < 4; i++) {
        float v = k1 * (pos1[i] - pos0[i]) - 6.0f * (accel[i] + vel[i]) + endVel[i] * time;
        out[i] = v * invT;
    }
}

// Exact port of AI_GetTimeFromAccelC3 (PREVIEW GAMECORE 0x4018B688):
// UPGRADED: mods -- AI_GetTimeFromAccelC3 is hookable
//   Compute time from cubic accel parameters using quadratic formula.
//   The 0.099999994f floor is real here: 0x4018B688 loads 0x3DCCCCCC.
inline float AI_GetTimeFromAccelC3(float vel0, float vel1, float accelB, float minTime) {
    AOM_MOD_HOOK(AI_GetTimeFromAccelC3, vel0, vel1, accelB, minTime);
    if (minTime < 0.099999994f)
        minTime = 0.099999994f;
    float sumVel = vel1 + vel0;
    if (accelB < 0.0f)
        accelB = -accelB;
    float discriminant = sumVel * 9.0f * sumVel + minTime * 12.0f * accelB;
    if (discriminant < 0.0f)
        return 0.0f;
    return ::vu0::ps2_div((sumVel * -3.0f + ::vu0::ps2_sqrt(discriminant)), minTime);
}

// Exact port of AI_GetVelocity2 (PREVIEW GAMECORE 0x4018B710):
// UPGRADED: mods -- AI_GetVelocity2 is hookable
//   Quadratic velocity: v(t) = vel0 + 0.5*accelA*t^2 + accelB*t
//   Association order is the binary's ((vel0 + accelTerm) + velTerm); float addition is not associative.
inline float AI_GetVelocity2(float accelA, float accelB, float vel0, float time) {
    AOM_MOD_HOOK(AI_GetVelocity2, accelA, accelB, vel0, time);
    return vel0 + accelA * 0.5f * time * time + accelB * time;
}

// Exact port of AI_GetVelocity3 (PREVIEW GAMECORE 0x4018B738) -- ALL SEVENTEEN instructions:
// UPGRADED: mods -- AI_GetVelocity3 is hookable
//   Cubic velocity: v(t) = vel0 + accelC*t + 0.5*accelB*t^2 + (accelA/3)*t^3
// Association order is load-bearing: the binary multiplies by t three times in sequence, (((a/3)*t)*t)*t.
inline float AI_GetVelocity3(float accelA, float accelB, float accelC, float vel0, float time) {
    AOM_MOD_HOOK(AI_GetVelocity3, accelA, accelB, accelC, vel0, time);
    return vel0 + (((accelA / 3.0f) * time) * time) * time + (accelB * 0.5f) * time * time + accelC * time;
}

// Exact port of AI_GetVelocity3XYZ (PREVIEW GAMECORE 0x4018B780)
// UPGRADED: mods -- AI_GetVelocity3XYZ is hookable
// All VU0 ops are .xyzw, so the w lane is computed too.
inline void AI_GetVelocity3XYZ(float time, float* out, const float* accelA, const float* accelB, const float* accelC,
                               const float* vel0) {
    AOM_MOD_HOOK(AI_GetVelocity3XYZ, time, out, accelA, accelB, accelC, vel0);
    float t2 = time * time;
    float t3 = t2 * time;
    float k_a = t3 / 3.0f;
    float k_b = t2 * 0.5f;
    for (int i = 0; i < 4; i++) {
        out[i] = accelA[i] * k_a + accelB[i] * k_b + accelC[i] * time + vel0[i];
    }
}

// Exact port of AI_GetPosition3 (PREVIEW GAMECORE 0x4018B820)
// UPGRADED: mods -- AI_GetPosition3 is hookable
//   Cubic position evaluation: p(t) = pos0 + vel*t + 0.5*accelC*t^2 + accelB*t^3/6 + accelA*t^4/12
inline float AI_GetPosition3(float accelA, float accelB, float accelC, float pos0, float vel, float time) {
    AOM_MOD_HOOK(AI_GetPosition3, accelA, accelB, accelC, pos0, vel, time);
    float t3 = time * time * time;
    return pos0 + (accelA * t3 * time) / 12.0f + (accelB * t3) / 6.0f + accelC * 0.5f * time * time + vel * time;
}

// Exact port of AI_GetPosition3XYZ (PREVIEW GAMECORE 0x4018B888)
// UPGRADED: mods -- AI_GetPosition3XYZ is hookable
// All VU0 ops are .xyzw; accumulation order is accelA, accelB, accelC, vel*time, pos0 (the binary's).
//   Vectorized cubic position evaluation.
inline void AI_GetPosition3XYZ(float time, float* out, const float* accelA, const float* accelB, const float* accelC,
                               const float* pos0, const float* vel) {
    AOM_MOD_HOOK(AI_GetPosition3XYZ, time, out, accelA, accelB, accelC, pos0, vel);
    float t2 = time * time;
    float t3 = t2 * time;
    float k_a = (t3 * time) / 12.0f;
    float k_b = t3 / 6.0f;
    float k_c = t2 * 0.5f;
    for (int i = 0; i < 4; i++) {
        out[i] = accelA[i] * k_a + accelB[i] * k_b + accelC[i] * k_c + vel[i] * time + pos0[i];
    }
}

// Exact port of AI_GetTimeOfCurrMotion (RETAIL GAMECORE 0x401995F0) -- ALL 24 instructions:
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018BAA8 -- character class offsets
// UPGRADED: mods -- AI_GetTimeOfCurrMotion is hookable
// UNRECOVERABLE: the ARGUMENT ORDER.  a0 (the character class) and f12 (the scale) come from
// the PS2 EABI's two INDEPENDENT register pools, so `(float, ptr)` and `(ptr, float)` compile
// to byte-identical PS2 code and the binary cannot decide between them.  CHOICE: float FIRST,
// because that is the order every host call site uses (ai/perpendicular_axis_accel.h,
// ai/small_manager_update.h) -- CLAUDE.md rule 8's tie-breaker.
inline float AI_GetTimeOfCurrMotion(float scale, uintptr_t charClassRaw) {
    AOM_MOD_HOOK(AI_GetTimeOfCurrMotion, scale, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    int32_t motion = static_cast<int32_t>(charClass->animation.curAnimation.addr);  // 4018bacc
    if (motion == 0) {
        return 0.0f;  // 4018bb18
    }

    int32_t res = static_cast<int32_t>(charClass->classDef);  // 4018bad8
    float rate =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(static_cast<std::uint32_t>(res))->speedRate;  // 4018bae0

    int32_t frames = ::manager::GetMotionResourceFrames(motion + 0x50);  // 4018bad4/badc

    float count = static_cast<float>(::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motion))
                                         ->frameRate);       // 4018bae4/bae8
    float mul = charClass->animation.invMotionStretchRatio;  // 4018baec

    // 4018baf0..bb0c
    return ::vu0::ps2_div((static_cast<float>(frames) * mul), (count * rate * scale));
}

// Exact port of AI_GetInterRatio (PREVIEW GAMECORE 0x4018BB38)
// value f12, rangeMin f13, rangeMax f14, outMin f15, outMax f16:
// UPGRADED: mods -- AI_GetInterRatio is hookable
//   Linear interpolation: maps value from [rangeMin,rangeMax] to [outMin,outMax].
inline float AI_GetInterRatio(float value, float rangeMin, float rangeMax, float outMin, float outMax) {
    AOM_MOD_HOOK(AI_GetInterRatio, value, rangeMin, rangeMax, outMin, outMax);
    if (rangeMax - rangeMin != 0.0f) {
        return ::vu0::ps2_div(((value - rangeMin) * (outMax - outMin)), (rangeMax - rangeMin)) + outMin;
    }
    return outMin;
}

// Exact port of AI_GetInterRatioOutCut (PREVIEW GAMECORE 0x4018BB70)
// UPGRADED: mods -- AI_GetInterRatioOutCut is hookable
// The two early exits are the reason the delay slots are NOT likely: f0 is loaded with the
// answer before the test that returns it, so reading them as nullified would lose both clamps.
//   Clamped interpolation: clamps output to [outMin,outMax] range.
inline float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin, float outMax) {
    AOM_MOD_HOOK(AI_GetInterRatioOutCut, value, rangeMin, rangeMax, outMin, outMax);
    if (value <= rangeMin)
        return outMin;
    if (value >= rangeMax)
        return outMax;
    if (rangeMax - rangeMin != 0.0f) {
        return ::vu0::ps2_div(((value - rangeMin) * (outMax - outMin)), (rangeMax - rangeMin)) + outMin;
    }
    return outMin;
}

}  // namespace gamecore

// Exact port of AI_GetRotVelocity (RETAIL GAMECORE 0x401994B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018B968 -- the time step is gcGlobalVar+0x190 unclamped; only the span is floored
// UPGRADED: mods -- AI_GetRotVelocity is hookable
//   `mov.s f16,f15` is argument setup: AI_GetInterRatio reads f16 as its fifth argument.
// extern "C" to match the reachable declarations in ai/update_ai_*.h (inside extern "C" walls).
extern "C" float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime) {
    AOM_MOD_HOOK(AI_GetRotVelocity, curVelocity, angleDelta, maxTime, minTime);
    float angle = angleDelta;
    if (angleDelta < 0.0f) {
        angle = -angleDelta;
    }

    // f12=|f13|, f13=PI, f14=0.0, f15=f14, f16=f15
    float t = ::gamecore::AI_GetInterRatio(angle, 3.14159250259399414f, 0.0f, maxTime, minTime);

    const float delta = gcGlobal()->animeDelta;

    // The second max against delta (0x4019951C) is a no-op; dt is delta itself.
    float span = (t < delta) ? delta : t;
    if (span < delta)
        span = delta;
    const float dt = delta;
    float dur = (span < ::gamecore::AI_MIN_TIME_STEP) ? ::gamecore::AI_MIN_TIME_STEP : span;

    // vel = 2*((curVelocity - 0.0) - (curVelocity - angleDelta/dur)*3.0) / dur
    float vel = (curVelocity - 0.0f) - (curVelocity - ::vu0::ps2_div(angleDelta, dur)) * 3.0f;
    vel = ::vu0::ps2_div((vel + vel), dur);

    float acc = (0.0f - curVelocity) - vel * dur;
    acc = ::vu0::ps2_div((acc + acc), (dur * dur));
    acc = acc * 0.5f;
    acc = acc * dt;
    acc = acc * dt;
    return (curVelocity + acc) + vel * dt;
}
