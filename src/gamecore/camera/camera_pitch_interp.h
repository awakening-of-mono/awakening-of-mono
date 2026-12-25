#pragma once
#include "camera_decls.h"
#include "camera_slope_cntrl_struct.h"
#include "camera_control_block_struct.h"

namespace manager {
float getCurAnimationCurFrame(const ::manager::CharacterClass* charClass);
}

namespace gamecore {

inline void CAM_reset_aim_angle_rot(char* aimAngleRot);

// Exact port of clampedScaledSubtract (PREVIEW GAMECORE 0x401BCBC8)
// Name invented: not in the binary
// UPGRADED: mods -- clampedScaledSubtract is hookable
inline float clampedScaledSubtract(float angle, float threshold, float scale) {
    AOM_MOD_HOOK(clampedScaledSubtract, angle, threshold, scale);
    angle = angle - threshold;
    if (angle < 0.0f) {
        angle = 0.0f;
    }
    return scale * angle;
}

// Exact port of modularSnapInterpolation (PREVIEW GAMECORE 0x401BCBE8)
// Name invented: not in the binary
// UPGRADED: mods -- modularSnapInterpolation is hookable
inline float modularSnapInterpolation(float current, float target, float snapStep) {
    AOM_MOD_HOOK(modularSnapInterpolation, current, target, snapStep);
    if (snapStep == 0.0f) {
        return target;
    }
    float f0 = ::vu0::ps2_div(current, snapStep);
    int32_t v0 = static_cast<int32_t>(f0);
    float f2 = static_cast<float>(v0);
    f0 = f0 - f2;
    v0 = v0 + 1;
    if (f0 <= 0.5f) {
        f2 = snapStep * f2;
    } else {
        f2 = snapStep * static_cast<float>(v0);
    }
    f0 = target - f2;
    f0 = ::vu0::ps2_div(f0, snapStep);
    float f1 = static_cast<float>(static_cast<int32_t>(f0));
    f1 = f1 * snapStep;
    return f2 + f1;
}

// Exact port of computeCameraPitchAngleInterpolated (RETAIL GAMECORE 0x401DACC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BC690 -- retail record fields +0xE0..+0xF8; degrees scaled by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- computeCameraPitchAngleInterpolated is hookable
inline void computeCameraPitchAngleInterpolated(int slopeCntrl, int* commonParamRef) {
    AOM_MOD_HOOK(computeCameraPitchAngleInterpolated, slopeCntrl, commonParamRef);
    const ::gamecore::SCameraModeCommonParam* const config =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(static_cast<std::uint32_t>(*commonParamRef));
    ::gamecore::CameraSlopeCntrl* const cw =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraSlopeCntrl>(static_cast<std::uint32_t>(slopeCntrl));
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    const float interpResult1 = clampedScaledSubtract(cw->riseAngle, cw->riseAngleThreshold, cw->riseAngleScale);
    cw->risePitch = modularSnapInterpolation(cw->risePitch, interpResult1, cw->riseSnapStep);

    const float interpRate = (0.0f <= cw->directionWeight) ? config->slopeRateUp : config->slopeRateDown;

    const float angle1 =
        clampedScaledSubtract(cw->groundSlopeAngle, config->slopeAngleThresholdDeg * kDegToRad, interpRate);
    const float angle2 =
        modularSnapInterpolation(cw->slopePitch, cw->directionWeight * angle1, config->slopeSnapStepDeg * kDegToRad);

    const float prevInterp = cw->risePitch;
    cw->slopePitch = angle2;
    const float finalAngle = prevInterp + angle2;
    cw->pitchAngle = finalAngle;

    // The comparand of the upper clamp is the value just computed; the lower clamp reloads it.
    const float maxAngleRad = config->slopePitchMaxDeg * kDegToRad;
    if (maxAngleRad < finalAngle) {
        cw->pitchAngle = maxAngleRad;
    }
    const float minAngleRad = config->slopePitchMinDeg * kDegToRad;
    if (cw->pitchAngle < minAngleRad) {
        cw->pitchAngle = minAngleRad;
    }
}

// Exact port of reset_pitch_rot_cntrl_camera_target_approach (PREVIEW GAMECORE 0x401BCEE0).
// UPGRADED: mods -- reset_pitch_rot_cntrl_camera_target_approach is hookable
inline void reset_pitch_rot_cntrl_camera_target_approach(int32_t approachWork) {
    AOM_MOD_HOOK(reset_pitch_rot_cntrl_camera_target_approach, approachWork);
    CAM_reset_aim_angle_rot(reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(approachWork))) +
                            0x44);
}

}  // namespace gamecore
