#pragma once
// Exact port of get_max_min_clip_base_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D1B8).

#include <cstdint>
#include "yaw_pitch_cntrl_update.h"

namespace gamecore {

// Forward declarations for GAMEUTIL helpers (imported from KERNEL/MANAGER)
extern "C" {}

// Exact port of get_max_min_clip_base_yaw_nico_yaw_pitch_cntrl (PREVIEW GAMECORE 0x4010D1B8):
//   Computes max/min yaw clamp values based on context mode flags and applies limit clip.
//   Parameters: a0 = yaw/pitch context pointer, f12 = input value
//   Returns: f0 = clamped yaw value
inline float get_max_min_clip_base_yaw_nico_yaw_pitch_cntrl(std::int32_t* ctx, float inputValue) {
    int32_t mode = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawFlag0;
    if (mode != 1) {
        return ::manager::GAMEUTIL_increase_yaw(inputValue, 0.0f, nullptr);
    }

    float field110 = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawBase;
    float maxYawClamp;

    int32_t flag108 = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawFlag1;
    if (flag108 == 1) {
        maxYawClamp = getClampedMaxYaw(reinterpret_cast<YawPitchCntrl*>(ctx), field110);
    } else {
        float field128 = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawExtendMax;
        maxYawClamp = ::manager::GAMEUTIL_increase_yaw(field110, field128, nullptr);
    }

    float minYawClamp;
    int32_t flag10C = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawFlag2;
    if (flag10C == 1) {
        minYawClamp = getClampedMinYaw(reinterpret_cast<YawPitchCntrl*>(ctx), field110);
    } else {
        float field12C = reinterpret_cast<YawPitchCntrl*>(ctx)->maxMinYawExtendMin;
        minYawClamp = ::manager::GAMEUTIL_increase_yaw(field110, field12C, nullptr);
    }

    return ::manager::GAMEUTIL_increase_yaw_limit_clip(0, 0, inputValue, 0.0f, maxYawClamp, minYawClamp);
}

}  // namespace gamecore
