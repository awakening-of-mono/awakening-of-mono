#pragma once
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // iosGetACosfExact / iosGetASinfExact / iosGetTable{Sin,Cos}
#include <cstdint>
#include "ai_util/animal_work_struct.h"

// GAMECORE 0x4018B968 -- the one definition has C linkage (ai/ai_util/kinematics.h).
extern "C" float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime);

namespace gamecore {

inline int AI_GetSideSignalFromDirLev(const float* dir, const float* level);  // 0x4018BF70
inline void AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel, float* timer,
                                 float* elapsed);                                 // 0x4018B008
inline std::int32_t AI_UpdateVelocity(float target, float rate, float* current);  // 0x4018AFA8
inline void computeDirectionProjection(::gamecore::KiteWork* self, std::uint8_t* outDir, std::uint8_t* data,
                                       float inputScalar, std::int32_t axisSel);  // 0x401939C8
inline float computeDirectionScalarFromQuat(::gamecore::KiteWork* self,
                                            float clampMax);  // 0x401936D0

inline float Kite_UpdateGlideSpeed(::gamecore::KiteWork* work, const float* input,
                                   float scale);  // ai/update_ai_direction_velocity.h

// Exact port of updateAIVelocityRotationAlt (RETAIL GAMECORE 0x401A3188)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40193C68 -- kite work offsets; the glide speed is Kite_UpdateGlideSpeed on record +0x60
// UPGRADED: mods -- updateAIVelocityRotationAlt is hookable
inline void updateAIVelocityRotationAlt(::gamecore::KiteWork* kite, void* pointAIParam) {
    AOM_MOD_HOOK(updateAIVelocityRotationAlt, kite, pointAIParam);
    using namespace vu0;
    ::gamecore::KiteWork* const s2 = kite;
    std::uint8_t* const s1 = static_cast<std::uint8_t*>(pointAIParam);
    ::gamecore::SmallAnimalAIParam* const s1Obj = reinterpret_cast<::gamecore::SmallAnimalAIParam*>(s1);
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const float kHalfPi = 1.5707963f;         // 0x3FC90FDA

    if (s2->isLeader == 0) {
        const float base = s2->editWorkInitData->circleRadius;
        const float spread = s2->editWorkInitData->circleRRange;
        AI_GetRandomVelocity(base - spread, base + spread, 1.0f, 5.0f, &s2->randomVel[0], &s2->rerollPeriods[0],
                             &s2->rerollTimers[0]);
    }
    alignas(16) float projDir[4];
    computeDirectionProjection(s2, reinterpret_cast<std::uint8_t*>(projDir), s1, s2->randomVel[0], s2->circleSide);
    const float turnTime0 = s2->editWorkInitData->noPathTurnTime0;
    const float turnTime180 = s2->editWorkInitData->noPathTurnTime180;
    const vec4f a = load(projDir), b = load(s2->forwardFlat);
    const float facingDot = (a.x * b.x + a.y * b.y) + a.z * b.z;
    const float facingAngle = ::kernel::iosGetACosfExact(facingDot);
    const int side = AI_GetSideSignalFromDirLev(&s2->forwardFlat[0], projDir);
    s2->facingDot = facingDot;
    const float facing = 1.0f - (facingDot + 1.0f) * 0.5f;
    const float turn = AI_GetRotVelocity(((s2->turnRate * 90.0f) * 3.1415925f) / 180.0f,
                                         facingAngle * static_cast<float>(side), turnTime180, turnTime0);
    s2->turnRate = (turn * 180.0f) / 282.74332f;  // 0x438D5F25

    // The tilt from the control record, clamped to +-0.34202009 (0x3EAF1D42).
    ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    float tilt = ::vu0::ps2_div(-s1Obj->dY, s1Obj->dist);
    const bool over = (tilt < 0.0f) ? (0.34202009f < -tilt) : (0.34202009f < tilt);
    if (over)
        tilt = (tilt < 0.0f) ? -0.34202009f : 0.34202009f;
    float pitch = ::kernel::iosGetASinfExact(tilt) + 0.0f;
    if (kHalfPi < pitch) {
        pitch = kHalfPi;
    } else if (pitch < -kHalfPi) {
        pitch = -kHalfPi;
    }
    s2->targetPitch = pitch;
    s2->pitchVelocity = AI_GetRotVelocity(s2->pitchVelocity, pitch - s2->pitch, 3.0f, 0.099999994f);
    s2->pitch = s2->pitch + s2->pitchVelocity * dt;
    AI_UpdateVelocity(s2->pitch, 0.099999994f, &s2->smoothedPitch);

    const float* const rec60 = s2->editWorkInitData->surfForce;
    const float speed = Kite_UpdateGlideSpeed(s2, rec60, 1.0f);

    const float lean = computeDirectionScalarFromQuat(s2, s2->editWorkInitData->circleGroupForceMax);
    s2->randomSpeedRatio = 1.0f;
    AI_UpdateVelocity((lean + 1.0f) + ::vu0::ps2_div(s2->targetPitch, kHalfPi), 2.0f, &s2->leanSpeedRatio);
    const float k = s2->editWorkInitData->surfForce[0];
    float r = ::vu0::ps2_div(speed, s2->editWorkInitData->baseVelocity * s2->velocityScale);
    r = r * r;
    AI_UpdateVelocity((facing * r) * k, 2.0f, &s2->paceSpeedRatio);
    s2->motionSpeedRatio = (s2->leanSpeedRatio + s2->paceSpeedRatio) + 0.0f;
}

// Exact port of updateAIVelocityRotation (RETAIL GAMECORE 0x401A3528)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40194150 -- kite work offsets; the glide speed is Kite_UpdateGlideSpeed on record +0x40
// UPGRADED: mods -- updateAIVelocityRotation is hookable
// Unlike the Alt variant: pitch bias record +0x80 (degrees), the +0x2FC target scaled by record +0x84.
inline void updateAIVelocityRotation(::gamecore::KiteWork* kite, void* pointAIParam) {
    AOM_MOD_HOOK(updateAIVelocityRotation, kite, pointAIParam);
    using namespace vu0;
    ::gamecore::KiteWork* const s2 = kite;
    std::uint8_t* const s1 = static_cast<std::uint8_t*>(pointAIParam);
    ::gamecore::SmallAnimalAIParam* const s1Obj = reinterpret_cast<::gamecore::SmallAnimalAIParam*>(s1);
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const float kHalfPi = 1.5707963f;         // 0x3FC90FDA

    if (s2->isLeader == 0) {
        const float base = s2->editWorkInitData->circleRadius;
        const float spread = s2->editWorkInitData->circleRRange;
        AI_GetRandomVelocity(base - spread, base + spread, 1.0f, 5.0f, &s2->randomVel[0], &s2->rerollPeriods[0],
                             &s2->rerollTimers[0]);
    }
    alignas(16) float projDir[4];
    computeDirectionProjection(s2, reinterpret_cast<std::uint8_t*>(projDir), s1, s2->randomVel[0], s2->circleSide);
    const float turnTime0 = s2->editWorkInitData->noPathTurnTime0;
    const float turnTime180 = s2->editWorkInitData->noPathTurnTime180;
    const vec4f a = load(projDir), b = load(s2->forwardFlat);
    const float facingDot = (a.x * b.x + a.y * b.y) + a.z * b.z;
    const float facingAngle = ::kernel::iosGetACosfExact(facingDot);
    const int side = AI_GetSideSignalFromDirLev(&s2->forwardFlat[0], projDir);
    s2->facingDot = facingDot;
    const float facing = 1.0f - (facingDot + 1.0f) * 0.5f;
    const float turn = AI_GetRotVelocity(((s2->turnRate * 90.0f) * 3.1415925f) / 180.0f,
                                         facingAngle * static_cast<float>(side), turnTime180, turnTime0);
    s2->turnRate = (turn * 180.0f) / 282.74332f;  // 0x438D5F25

    // The tilt from the control record, clamped to +-0.34202009 (0x3EAF1D42).
    ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    float tilt = ::vu0::ps2_div(-s1Obj->dY, s1Obj->dist);
    const bool over = (tilt < 0.0f) ? (0.34202009f < -tilt) : (0.34202009f < tilt);
    if (over)
        tilt = (tilt < 0.0f) ? -0.34202009f : 0.34202009f;
    const float bias = s2->editWorkInitData->flyYThetaOfs * 0.0174532924f;  // 0x3C8EFA35
    const float targetScale = s2->editWorkInitData->flyPitchScale;
    float pitch = ::kernel::iosGetASinfExact(tilt) + bias;
    if (kHalfPi < pitch) {
        pitch = kHalfPi;
    } else if (pitch < -kHalfPi) {
        pitch = -kHalfPi;
    }
    s2->targetPitch = pitch;
    s2->pitchVelocity = AI_GetRotVelocity(s2->pitchVelocity, pitch - s2->pitch, 3.0f, 0.099999994f);
    s2->pitch = s2->pitch + s2->pitchVelocity * dt;
    AI_UpdateVelocity(s2->pitch * targetScale, 0.099999994f, &s2->smoothedPitch);

    const float* const rec40 = s2->editWorkInitData->flyForce;
    const float speed = Kite_UpdateGlideSpeed(s2, rec40, 1.0f);

    const float lean = computeDirectionScalarFromQuat(s2, s2->editWorkInitData->circleGroupForceMax);
    s2->randomSpeedRatio = 1.0f;
    AI_UpdateVelocity((lean + 1.0f) + ::vu0::ps2_div(s2->targetPitch, kHalfPi), 2.0f, &s2->leanSpeedRatio);
    const float k = s2->editWorkInitData->flyForce[0];
    float r = ::vu0::ps2_div(speed, s2->editWorkInitData->baseVelocity * s2->velocityScale);
    r = r * r;
    AI_UpdateVelocity((facing * r) * k, 2.0f, &s2->paceSpeedRatio);
    s2->motionSpeedRatio = (s2->leanSpeedRatio + s2->paceSpeedRatio) + 0.0f;
}

// Exact port of aiVelocityRotationUpdateV2 (RETAIL GAMECORE 0x401A38F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40194668 -- kite work offsets; the glide speed is Kite_UpdateGlideSpeed on record +0x50
// updateAIVelocityRotation on record +0x90 (pitch bias), +0x94 (target scale) and +0x50 (speed terms).
// UPGRADED: mods -- aiVelocityRotationUpdateV2 is hookable
inline void aiVelocityRotationUpdateV2(::gamecore::KiteWork* kite, void* pointAIParam) {
    AOM_MOD_HOOK(aiVelocityRotationUpdateV2, kite, pointAIParam);
    using namespace vu0;
    ::gamecore::KiteWork* const s2 = kite;
    std::uint8_t* const s1 = static_cast<std::uint8_t*>(pointAIParam);
    ::gamecore::SmallAnimalAIParam* const s1Obj = reinterpret_cast<::gamecore::SmallAnimalAIParam*>(s1);
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const float kHalfPi = 1.5707963f;         // 0x3FC90FDA

    if (s2->isLeader == 0) {
        const float base = s2->editWorkInitData->circleRadius;
        const float spread = s2->editWorkInitData->circleRRange;
        AI_GetRandomVelocity(base - spread, base + spread, 1.0f, 5.0f, &s2->randomVel[0], &s2->rerollPeriods[0],
                             &s2->rerollTimers[0]);
    }
    alignas(16) float projDir[4];
    computeDirectionProjection(s2, reinterpret_cast<std::uint8_t*>(projDir), s1, s2->randomVel[0], s2->circleSide);
    const float turnTime0 = s2->editWorkInitData->noPathTurnTime0;
    const float turnTime180 = s2->editWorkInitData->noPathTurnTime180;
    const vec4f a = load(projDir), b = load(s2->forwardFlat);
    const float facingDot = (a.x * b.x + a.y * b.y) + a.z * b.z;
    const float facingAngle = ::kernel::iosGetACosfExact(facingDot);
    const int side = AI_GetSideSignalFromDirLev(&s2->forwardFlat[0], projDir);
    s2->facingDot = facingDot;
    const float facing = 1.0f - (facingDot + 1.0f) * 0.5f;
    const float turn = AI_GetRotVelocity(((s2->turnRate * 90.0f) * 3.1415925f) / 180.0f,
                                         facingAngle * static_cast<float>(side), turnTime180, turnTime0);
    s2->turnRate = (turn * 180.0f) / 282.74332f;  // 0x438D5F25

    // The tilt from the control record, clamped to +-0.34202009 (0x3EAF1D42).
    ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    float tilt = ::vu0::ps2_div(-s1Obj->dY, s1Obj->dist);
    const bool over = (tilt < 0.0f) ? (0.34202009f < -tilt) : (0.34202009f < tilt);
    if (over)
        tilt = (tilt < 0.0f) ? -0.34202009f : 0.34202009f;
    const float bias = s2->editWorkInitData->diveYThetaOfs * 0.0174532924f;  // 0x3C8EFA35
    const float targetScale = s2->editWorkInitData->divePitchScale;
    float pitch = ::kernel::iosGetASinfExact(tilt) + bias;
    if (kHalfPi < pitch) {
        pitch = kHalfPi;
    } else if (pitch < -kHalfPi) {
        pitch = -kHalfPi;
    }
    s2->targetPitch = pitch;
    s2->pitchVelocity = AI_GetRotVelocity(s2->pitchVelocity, pitch - s2->pitch, 3.0f, 0.099999994f);
    s2->pitch = s2->pitch + s2->pitchVelocity * dt;
    AI_UpdateVelocity(s2->pitch * targetScale, 0.099999994f, &s2->smoothedPitch);

    const float* const rec50 = s2->editWorkInitData->diveForce;
    const float speed = Kite_UpdateGlideSpeed(s2, rec50, 1.0f);

    const float lean = computeDirectionScalarFromQuat(s2, s2->editWorkInitData->circleGroupForceMax);
    AI_UpdateVelocity((lean + 1.0f) + ::vu0::ps2_div(s2->targetPitch, kHalfPi), 2.0f, &s2->leanSpeedRatio);
    const float k = s2->editWorkInitData->diveForce[0];
    float r = ::vu0::ps2_div(speed, s2->editWorkInitData->baseVelocity * s2->velocityScale);
    r = r * r;
    AI_UpdateVelocity((facing * r) * k, 2.0f, &s2->paceSpeedRatio);
    s2->randomSpeedRatio = 1.0f;
    s2->motionSpeedRatio = (s2->leanSpeedRatio + s2->paceSpeedRatio) + 0.0f;
}

}  // namespace gamecore
