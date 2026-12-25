#pragma once

// Exact port of getCameraModeWorkRoll (PREVIEW GAMECORE 0x401CF668)
// Name invented: not in the binary
// Exact port of getCameraModeWorkTimeScaleRatio (PREVIEW GAMECORE 0x401CF670)
// Name invented: not in the binary
// Exact port of isLwsType2378 (PREVIEW GAMECORE 0x401CFF10)
// Name invented: not in the binary

#include <cstdint>
#include "lws_anime_mode_base_struct.h"

namespace gamecore {

inline float getCameraModeWorkRoll(uint8_t* modeWork) {
    ::gamecore::LwsAnimeModeBase* const modeBase = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(modeWork);
    return modeBase->curBaseData.roll;
}

inline float getCameraModeWorkTimeScaleRatio(uint8_t* modeWork) {
    ::gamecore::LwsAnimeModeBase* const modeBase = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(modeWork);
    return modeBase->curBaseData.timeScaleRatio;
}

inline uint32_t isLwsType2378(uint32_t lwsType) {
    uint32_t v0;
    uint32_t v1;

    // Check if a0 < 2
    v0 = static_cast<uint32_t>(static_cast<int32_t>(lwsType) < 2);
    if (v0 != 0) {
        v0 = 0;
        return v0;
    }

    // Check if a0 < 4
    v1 = static_cast<uint32_t>(static_cast<int32_t>(lwsType) < 4);
    if (v1 != 0) {
        v0 = 1;
        return v0;
    }

    // Check if a0 < 9
    v0 = static_cast<uint32_t>(static_cast<int32_t>(lwsType) < 9);
    if (v0 == 0) {
        v0 = 0;
        return v0;
    }

    // Check if a0 < 7
    v0 = static_cast<uint32_t>(static_cast<int32_t>(lwsType) < 7);
    if (v0 != 0) {
        v0 = 0;
        return v0;
    }

    // Range [7,9)
    v0 = 1;
    return v0;
}

}  // namespace gamecore
