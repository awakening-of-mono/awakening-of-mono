#pragma once
#include <cstdint>
#include "ai_util/animal_work_struct.h"

namespace gamecore {

// Exact port of updateVelocityByState (PREVIEW GAMECORE 0x401A3BD0), unnamed FUN_401a3bd0
// Name invented: not in the binary
// UPGRADED: mods -- updateVelocityByState is hookable
// Moves obj+0x23C toward a limit by state obj+0x170 (16 damp, 17 and 18 approach and clamp).
// f12 = rate, f13 = limit. dt is gcGlobalVar+0x190 (HI16/LO16 on sym 449).
inline void updateVelocityByState(::gamecore::NamazuWork* namazu, float turnAccel, float maxTurnVel) {
    AOM_MOD_HOOK(updateVelocityByState, namazu, turnAccel, maxTurnVel);
    float* const vel = &namazu->turnVel;
    const int32_t state = namazu->turnState;

    if (state == ::gamecore::kNamazuTurnNone) {
        float curVel = *vel;
        float decay = -curVel * 4.0f;
        decay = decay * gcGlobal()->animeDelta;
        *vel = curVel + decay;
        return;
    }

    if (state == ::gamecore::kNamazuTurnL) {
        const float curVel = *vel;  // 0x401A3C44, delay slot of bc1f: runs on both paths
        const bool neg = maxTurnVel < 0.0f;
        const bool add = neg ? (curVel < -maxTurnVel) : (curVel < maxTurnVel);
        const float step = turnAccel * gcGlobal()->animeDelta;
        const float n = add ? curVel + step : curVel - step;
        *vel = n;
        bool clamp;
        if (add)
            clamp = neg ? (-maxTurnVel < n) : (maxTurnVel < n);
        else
            clamp = neg ? (n < -maxTurnVel) : (n < maxTurnVel);
        if (!clamp)
            return;
        *vel = maxTurnVel;
        if (neg)
            *vel = -maxTurnVel;
        return;
    }

    if (state == ::gamecore::kNamazuTurnR) {
        const float curVel = *vel;  // 0x401A3D34, delay slot of bc1f: runs on both paths
        const bool neg = maxTurnVel < 0.0f;
        const bool sub = neg ? (maxTurnVel < curVel) : (-maxTurnVel < curVel);
        const float step = turnAccel * gcGlobal()->animeDelta;
        const float n = sub ? curVel - step : curVel + step;
        *vel = n;
        bool clamp;
        if (sub)
            clamp = neg ? (n < maxTurnVel) : (n < -maxTurnVel);
        else
            clamp = neg ? (maxTurnVel < n) : (-maxTurnVel < n);
        if (!clamp)
            return;
        *vel = maxTurnVel;
        if (!neg)
            *vel = -maxTurnVel;
        return;
    }
}

}  // namespace gamecore
