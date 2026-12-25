#pragma once

#include <cstdint>
#include "ai_util/animal_work_struct.h"

extern "C" {}

namespace gamecore {

inline void Kite_StartEventCheck(int32_t* work, int32_t eventId);  // 0x4019C0A8, ai/kite_ai.h

// Exact port of dispatchActionByState (RETAIL GAMECORE 0x4019BA68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018DAC8 -- bat work tail and kite path work moved into the 0x5A0 layout
// UPGRADED: mods -- dispatchActionByState is hookable
inline void dispatchActionByState(::gamecore::BatWork* obj) {
    AOM_MOD_HOOK(dispatchActionByState, obj);
    ::gamecore::BatWork* s0 = obj;

    ::kernel::isysGetThisSubThread();

    int32_t state = s0->mode;
    if (state != ::gamecore::kBatModeSelectNext)
        return;

    int32_t action = s0->curPathPoint.action;
    if (action >= 9)
        return;

    // Jump table 0x40231FC0: 0 -> bab8, 1..6 -> bb00, 7 -> return, 8 -> bb58.
    switch (action) {
    case ::gamecore::kBatModePass: {
        int32_t pointIdx = s0->curPathPoint.pointIdx;
        if (pointIdx < 0)
            return;

        const ::gamecore::BatEditWorkInitData* innerPtr = s0->editWorkInitData.get();
        float targetDist = s0->aiParamA0.dist;
        float checkRadius = innerPtr->pathCheckRadius;

        // Original: c.olt.s f1,f0; bc1t = branch if f1 < f0 (success)
        if (!(targetDist < checkRadius))
            return;

        s0->mode = action;
        Kite_StartEventCheck(reinterpret_cast<int32_t*>(&s0->eventCheck), s0->curPathPoint.pointIdx);
        break;
    }
    case ::gamecore::kBatModeRest:
    case ::gamecore::kBatModeWaitAmbush:
    case ::gamecore::kBatModeWaitAttack:
    case ::gamecore::kBatModeFlyEvent:
    case ::gamecore::kBatModeFlyAmbush:
    case ::gamecore::kBatModeAttack: {
        void* ptr2c = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<const uint32_t>(s0->isLeader)));
        if (ptr2c == nullptr) {
            int32_t val3f9c = s0->kitePathWork.pointArrived;
            if (val3f9c == 0)
                return;
        } else {
            int32_t val4110 = s0->curPathPoint.pointIdx;
            int32_t val4130 = s0->pendingPathPoint.pointIdx;
            if (val4110 == val4130)
                return;
        }

        s0->mode = action;
        Kite_StartEventCheck(reinterpret_cast<int32_t*>(&s0->eventCheck), s0->curPathPoint.pointIdx);
        break;
    }
    case ::gamecore::kBatModeSelectNext: {
        int32_t val4134 = s0->pendingPathPoint.action;
        s0->mode = val4134;
        break;
    }
    default:
        break;
    }
}

}  // namespace gamecore
