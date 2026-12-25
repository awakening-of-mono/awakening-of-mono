#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "ai_util/animal_work_struct.h"

// Unknown GAMECORE functions in 0x40194xxx range

extern "C" {
float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime);
}

namespace gamecore {
inline void AI_GetTrgDir(float gravity, float* outDir, const int* params);
inline float Kite_UpdateGlideSpeed(::gamecore::KiteWork* work, const float* input,
                                   float scale);  // ai/update_ai_direction_velocity.h
}

// Exact port of updateAITurnAndVelocity (RETAIL GAMECORE 0x401A3CB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40194B80 -- kite work offsets; the glide speed is Kite_UpdateGlideSpeed on record +0x70
// UPGRADED: mods -- updateAITurnAndVelocity is hookable
inline void updateAITurnAndVelocity(::gamecore::KiteWork* kite, ::gamecore::SmallAnimalAIParam* aiParam) {
    AOM_MOD_HOOK(updateAITurnAndVelocity, kite, aiParam);
    using namespace vu0;
    const float kHalfPi = 1.5707962f;  // 0x3FC90FDA
    const float kRate = 0.099999994f;  // 0x3DCCCCCC
    const float* const dt = &gcGlobal()->animeDelta;
    auto init = [kite]() {
        return ::kernel::ps2mem::ps2ptr<const ::gamecore::KiteEditWorkInitData>(kite->editWorkInitData.addr);
    };

    const float* const target = &aiParam->dirXZ[0];
    ::kernel::isysGetThisSubThread();
    const float turnRate = init()->landTurnTime180;
    const vec4f own = load(kite->forwardFlat);
    const float dot = (target[0] * own.x + target[1] * own.y) + target[2] * own.z;
    const float angle = ::kernel::iosGetACosfExact(dot);
    const int side = ::gamecore::AI_GetSideSignalFromDirLev(&kite->forwardFlat[0], target);
    const float facing = 1.0f - (dot + 1.0f) * 0.5f;
    kite->facingDot = dot;
    const float yaw = AI_GetRotVelocity((kite->turnRate * 90.0f * 3.1415925f) / 180.0f,
                                        angle * static_cast<float>(side), turnRate, kRate);
    kite->turnRate = (yaw * 180.0f) / 282.74332f;  // 0x438D5F25

    // The target direction, with record +0xE0 dropped to 0 below the +0x48 plane.
    const float lift = (aiParam->dY < 0.0f) ? 0.0f : init()->landPitchOfsScale;
    alignas(16) float trgDir[4];
    ::gamecore::AI_GetTrgDir(lift, trgDir, reinterpret_cast<const int*>(aiParam));
    float pitch = ::kernel::iosGetASinfExact(trgDir[1]) + 0.0f;
    if (kHalfPi < pitch) {
        pitch = kHalfPi;
    } else if (pitch < -kHalfPi) {
        pitch = -kHalfPi;
    }
    kite->targetPitch = pitch;
    const float pitchVel = AI_GetRotVelocity(kite->pitchVelocity, pitch - kite->pitch, 3.0f, kRate);
    kite->pitchVelocity = pitchVel;
    kite->pitch = kite->pitch + pitchVel * *dt;
    ::gamecore::AI_UpdateVelocity(kite->pitch, kRate, &kite->smoothedPitch);

    const float newSpeed = ::gamecore::Kite_UpdateGlideSpeed(kite, init()->landForce, 1.0f);
    const float thrustGain = init()->landForce[0];
    ::gamecore::AI_UpdateVelocity(::vu0::ps2_div(kite->targetPitch, kHalfPi) + 1.0f, 1.0f, &kite->leanSpeedRatio);
    float ratio = ::vu0::ps2_div(newSpeed, init()->baseVelocity * kite->velocityScale);
    ratio = ratio * ratio;
    ::gamecore::AI_UpdateVelocity((facing * ratio) * thrustGain, 2.0f, &kite->paceSpeedRatio);
    kite->motionSpeedRatio = (kite->leanSpeedRatio + kite->paceSpeedRatio) + 0.0f;
}
