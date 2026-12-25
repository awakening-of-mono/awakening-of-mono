#pragma once

#include <cstdint>
#include <cstring>
#include "../ai/ai_util/animal_work_struct.h"
#include "../ai/small_manager_work_struct.h"

// Exact port of smallManagerListHasId (PREVIEW GAMECORE 0x401A2068)
// Name invented: not in the binary

namespace gamecore {

inline bool smallManagerListHasId(uint8_t* managerWork, uint32_t targetId) {
    namespace pm = ::kernel::ps2mem;
    uint32_t node = reinterpret_cast<const SmallManagerCandidate*>(managerWork)->list10.head;  // 401a2068 lw a0,20(a0)
    while (node != 0) {
        if (targetId == static_cast<uint32_t>(pm::ps2ptr<SmallManagerNode>(node)->flagId))
            return true;
        node = pm::ps2ptr<SmallManagerNode>(node)->next;  // 401a2080 lw a0,88(a0)
    }
    return false;
}

// Exact port of charaActionCheckSideLimit (PREVIEW GAMECORE 0x401A2508), unnamed FUN_401a2508
// Name invented: not in the binary
// UPGRADED: mods -- charaActionCheckSideLimit is hookable
// Returns 1 when either half's test holds. Armed (a0+0x244 != 0) halves need |a0+0x1F4| >= 0.7071
// and then test the sign of a0+0x1C4; unarmed halves compare a1+0x48 against a0+0x34.
inline uint32_t charaActionCheckSideLimit(::gamecore::NamazuWork* namazu, ::gamecore::SmallAnimalAIParam* aiParam) {
    AOM_MOD_HOOK(charaActionCheckSideLimit, namazu, aiParam);
    const uint32_t armed = static_cast<uint32_t>(namazu->colHit);
    const uint32_t negBits = 0xBF3504F3u;
    const uint32_t posBits = 0x3F3504F3u;
    float negLimit, posLimit;
    std::memcpy(&negLimit, &negBits, 4);
    std::memcpy(&posLimit, &posBits, 4);

    bool hit;
    if (armed == 0) {
        hit = (aiParam->dY + namazu->layout.halfHeight) <= 0.0f;
    } else {
        const float d = namazu->hitPlane[1];
        const bool wide = (d < 0.0f) ? (d <= negLimit) : (posLimit <= d);
        hit = wide && (namazu->localHitVec[1] < 0.0f);
    }
    if (hit)
        return 1;

    if (armed == 0) {
        hit = 0.0f <= (aiParam->dY - namazu->layout.halfHeight);
    } else {
        const float d = namazu->hitPlane[1];
        const bool wide = (d < 0.0f) ? (d <= negLimit) : (posLimit <= d);
        hit = wide && (0.0f < namazu->localHitVec[1]);
    }
    return hit ? 1 : 0;
}

}  // namespace gamecore
