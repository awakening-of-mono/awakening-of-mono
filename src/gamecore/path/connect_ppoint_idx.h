#pragma once

#include <cstdint>
#include "user_path_work_struct.h"

extern void* getGoalPointDataByAreaIdx(void* obj, std::uint32_t idx, std::int32_t areaIdx);
extern void* getChildSubPointIdxArrayByAreaIdx(::gamecore::UserPathWork* obj, std::uint32_t idx, std::int32_t areaIdx);
extern void* getSubPointDataByAreaIdx(::gamecore::UserPathWork* obj, std::uint32_t idx, std::int32_t areaIdx);

namespace gamecore {

// Exact port of getConnectPPointIdx (PREVIEW GAMECORE 0x401DD4C0)
// UPGRADED: mods -- getConnectPPointIdx is hookable
inline intptr_t getConnectPPointIdx(void* scrWork, uint32_t pointIdx, uint32_t areaIdx) {
    AOM_MOD_HOOK(getConnectPPointIdx, scrWork, pointIdx, areaIdx);
    ::gamecore::UserPathWork* const scrWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(scrWork);
    int32_t hits = 0;  // s1

    // 0x401DD4EC / 0x401DD500: both helpers get this function's own (a0, a1, a2),
    // restored from s5/s0/s4 between the two calls.
    const intptr_t goal = reinterpret_cast<intptr_t>(getGoalPointDataByAreaIdx(scrWork, pointIdx, areaIdx));
    const intptr_t subIdxArray =
        reinterpret_cast<intptr_t>(getChildSubPointIdxArrayByAreaIdx(scrWorkObj, pointIdx, areaIdx));

    if (goal == 0 || subIdxArray == 0) {
        return 0;
    }

    // 0x401DD514 (the taken `bnel` delay slot): the entry count at goal+0x14.
    if (reinterpret_cast<::gamecore::UserPathGoalPointData*>(goal)->childSubPointCount == 0) {
        return hits;  // 0x401DD564
    }

    uint32_t i = 0;                                                         // s2
    const int16_t* cursor = reinterpret_cast<const int16_t*>(subIdxArray);  // s0
    do {
        // 0x401DD530 `lh` -- SIGNED halfword, sign-extended into a1.
        const int16_t idx = *cursor;
        ++cursor;  // 0x401DD534

        const intptr_t sub = reinterpret_cast<intptr_t>(
            getSubPointDataByAreaIdx(scrWorkObj, static_cast<uint32_t>(static_cast<int32_t>(idx)), areaIdx));

        // 0x401DD548 / 0x401DD554 / 0x401DD560: `movn s1,a0,v1` with a0 = s1 + 1
        // computed at 0x401DD544, i.e. a conditional increment on flag bit 1.
        const int32_t flags = static_cast<int32_t>(reinterpret_cast<::gamecore::UserPathSubPointData*>(sub)->flags);
        ++i;  // 0x401DD54C
        if ((flags & ::gamecore::kPathSubPointRandomPick) != 0) {
            hits = hits + 1;
        }
        // 0x401DD550/0x401DD558: the count is RE-READ from goal+0x14 every
        // iteration and compared UNSIGNED.
    } while (i < reinterpret_cast<::gamecore::UserPathGoalPointData*>(goal)->childSubPointCount);

    return hits;  // 0x401DD564
}

}  // namespace gamecore
