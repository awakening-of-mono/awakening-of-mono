#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"
#include "ai_util/animal_work_struct.h"

// AI_GetRotVelocity (0x4018B968) is defined `extern "C"` (ai/ai_util/kinematics.h), so this declaration names the same entity.
extern "C" {
float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime);
}
namespace gamecore {
inline float AI_GetAreaDistScale(float maxDist, float curDist);                   // 0x4018BD58
inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level);      // 0x4018BF70
inline std::int32_t AI_UpdateVelocity(float target, float rate, float* current);  // 0x4018AFA8

// Exact port of Kite_UpdateGlideSpeed (RETAIL GAMECORE 0x401A2140)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateGlideSpeed is hookable
inline float Kite_UpdateGlideSpeed(::gamecore::KiteWork* work, const float* input, float scale) {
    AOM_MOD_HOOK(Kite_UpdateGlideSpeed, work, input, scale);
    using namespace vu0;
    auto angle = [](float rad) {
        return static_cast<std::int16_t>(ps2_cvt_w_s(ps2_div(rad * 32768.0f, 3.14159250f)));  // 0x47000000, 0x40490FDA
    };
    const ::gamecore::KiteEditWorkInitData* const init =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(
            static_cast<std::uint32_t>(work->editWorkInitData.addr));

    const float speed = length3(load(work->velocity));
    float drag = -speed * init->air;
    if (work->velocity[2] < 0.0f)
        drag = -drag;

    float lift;
    if (work->animal.type == ::gamecore::kAnimalKiteSpecial && work->mode == ::gamecore::kKiteModeNearPlayer &&
        work->subState == ::gamecore::kKiteNearLeaveHorse) {
        lift = 0.0f;
    } else {
        const float s = ::kernel::iosGetTableSin(angle(work->targetPitch));
        lift = -init->gravityRatio * init->mass * s * input[1];
    }

    float accel = input[2] * scale * (work->leanSpeedRatio - work->paceSpeedRatio);
    accel = accel + lift;
    accel = accel + drag;
    accel = ps2_div(accel, init->mass);
    accel = accel * gcGlobal()->animeDelta;
    const float s = ::kernel::iosGetTableSin(angle(work->pitch));
    const float result = speed + accel;
    work->velocity[1] = result * s;
    const float c = ::kernel::iosGetTableCos(angle(work->pitch));
    work->velocity[2] = result * c;
    return result;
}
}

// Exact port of updateAIDirectionVelocity (RETAIL GAMECORE 0x401A2330)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40192CC0 -- kite work offsets; the glide speed is Kite_UpdateGlideSpeed(work, sp0, block +0x1C)
// UPGRADED: mods -- updateAIDirectionVelocity is hookable
// a0 = work, a1/a2 = the two blend sources (+0x20/+0x30 quads, +0x44/+0x48 distances),
// a3 = the nine-float steering block, t0 = a quad copied to sp+0.
inline void updateAIDirectionVelocity(::gamecore::KiteWork* kite, ::gamecore::SmallAnimalAIParam* fromParam,
                                      ::gamecore::SmallAnimalAIParam* toParam, std::uint8_t* flightParams,
                                      std::uint8_t* gainParamsSrc) {
    AOM_MOD_HOOK(updateAIDirectionVelocity, kite, fromParam, toParam, flightParams, gainParamsSrc);
    using namespace vu0;
    ::gamecore::KiteWork* const s2 = kite;
    const float* const s4 = reinterpret_cast<const float*>(flightParams);
    const float dt = gcGlobal()->animeDelta;
    const float kPi = 3.14159250f;      // 0x40490FDA
    const float kHalfPi = 1.57079625f;  // 0x3FC90FDA
    auto init = [s2]() {
        return ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(s2->editWorkInitData.addr);
    };
    alignas(16) float gainParams[4];
    std::memcpy(gainParams, gainParamsSrc, 16);
    gainParams[2] = gainParams[2] * s2->velocityScale;
    alignas(16) float blendDirXZ[4];
    {  // blend b toward a by AI_GetAreaDistScale's ratio (all four lanes), then normalise xyz.
        const vec4f blendT = qmtc2(::gamecore::AI_GetAreaDistScale(init()->lineAreaLev, toParam->distXZ));
        const vec4f v =
            vmaddbc_w(vmulabc_x(load(toParam->dirXZ), blendT), load(fromParam->dirXZ), vsubbc_x(VF00, blendT));
        store(blendDirXZ, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }

    // Turn toward sp+0x10.
    const float turnTime0 = init()->flyTurnTime0;
    const float turnTime180 = init()->flyTurnTime180;
    const float* const forwardFlat = &s2->forwardFlat[0];
    const float facingDot =
        (blendDirXZ[0] * forwardFlat[0] + blendDirXZ[1] * forwardFlat[1]) + blendDirXZ[2] * forwardFlat[2];
    const float deg180 = 180.0f;
    const float facingAngle = ::kernel::iosGetACosfExact(facingDot);
    const int side = ::gamecore::AI_GetSideSignalFromDirLev(forwardFlat, blendDirXZ);
    s2->facingDot = facingDot;
    const float facing = 1.0f - (facingDot + 1.0f) * 0.5f;
    const float rot = ::AI_GetRotVelocity(::vu0::ps2_div(((s2->turnRate * 90.0f) * kPi), deg180),
                                          facingAngle * static_cast<float>(side), turnTime180, turnTime0);
    s2->turnRate = (rot * deg180) / 282.743317f;  // 0x438D5F25

    const float dist0 = (s2->playerParented != 0) ? init()->pParentLineAreaVer : init()->lineAreaVer;
    alignas(16) float blendDir[4];
    {
        const vec4f blendT = qmtc2(::gamecore::AI_GetAreaDistScale(dist0, toParam->dY));
        const vec4f v = vmaddbc_w(vmulabc_x(load(toParam->dir), blendT), load(fromParam->dir), vsubbc_x(VF00, blendT));
        store(blendDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }

    // Pitch from asin(y) of a1+0x20 in state 2, and in state 16 off the special path; else of sp+0x20.
    const std::int32_t state = s2->moveRequest;
    const bool fromSource =
        state == ::gamecore::kKiteMoveTakeoff || (state == ::gamecore::kKiteMoveLeave && s2->playerParented == 0);
    const float ySrc = fromSource ? fromParam->dir[1] : blendDir[1];
    float pitch = ::kernel::iosGetASinfExact(ySrc) + s4[0];
    if (kHalfPi < pitch) {
        pitch = kHalfPi;
    } else if (pitch < -kHalfPi) {
        pitch = -kHalfPi;
    }
    s2->targetPitch = pitch;
    const float rv = ::AI_GetRotVelocity(s2->pitchVelocity, pitch - s2->pitch, 3.0f,
                                         0.099999994f);  // 0x3DCCCCCC
    s2->pitchVelocity = rv;
    const float pitchNow = s2->pitch + rv * dt;
    s2->pitch = pitchNow;
    ::gamecore::AI_UpdateVelocity(pitchNow * s4[1], 0.099999994f, &s2->smoothedPitch);

    const float speed = ::gamecore::Kite_UpdateGlideSpeed(s2, gainParams, s4[0x1c / 4]);

    float* const s1v = &s2->leanSpeedRatio;
    float* const s0v = &s2->paceSpeedRatio;
    const std::int32_t mode = s2->mode;
    float total;
    if (mode == ::gamecore::kKiteModePass || mode == ::gamecore::kKiteModePassSlow) {
        const float turn = s2->goalCornerAngle;
        const float gain = gainParams[3] + gainParams[0];
        const float weight = ((turn < 0.0f) ? (::vu0::ps2_div(-turn, kPi)) : (::vu0::ps2_div(turn, kPi))) + facing;
        const float base = s4[8 / 4] + (::vu0::ps2_div(s2->targetPitch, kHalfPi)) * s4[0x10 / 4];
        const float extra = s4[0x20 / 4];
        ::gamecore::AI_UpdateVelocity(base, s4[0xc / 4], s1v);
        float r = ::vu0::ps2_div(speed, (init()->baseVelocity * s2->velocityScale));
        r = r * r;
        ::gamecore::AI_UpdateVelocity((weight * r) * gain, 10.0f, s0v);
        total = (*s1v + *s0v) + extra;
    } else {
        const float base = s4[8 / 4] + (::vu0::ps2_div(s2->targetPitch, kHalfPi)) * s4[0x10 / 4];
        const float gain = gainParams[0];
        const float extra = s4[0x20 / 4];
        ::gamecore::AI_UpdateVelocity(base, s4[0xc / 4], s1v);
        float r = ::vu0::ps2_div(speed, (init()->baseVelocity * s2->velocityScale));
        r = r * r;
        ::gamecore::AI_UpdateVelocity((facing * r) * gain, 2.0f, s0v);
        total = (*s1v + *s0v) + extra;
    }
    s2->motionSpeedRatio = total;
}
