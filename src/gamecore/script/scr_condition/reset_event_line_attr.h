#pragma once

#include "script_conditions_path_decls.h"
#include <cstdint>
#include "../../path/path_info_struct.h"
#include "../../path/user_path_work_struct.h"

namespace gamecore {
// Exact port of resetEventLineAttr (PREVIEW GAMECORE 0x401DA5D0):
// UPGRADED: mods -- resetEventLineAttr is hookable
inline void resetEventLineAttr(intptr_t scrWork, int16_t lineId) {
    AOM_MOD_HOOK(resetEventLineAttr, scrWork, lineId);
    intptr_t globalStruct = ::getPathInfo(reinterpret_cast<void*>(scrWork));
    int groupCount = reinterpret_cast<PathInfo*>(globalStruct)->entryCount;

    for (int groupIdx = 0; groupIdx < groupCount; groupIdx++) {
        // A 4-byte word under a beql-on-zero test of the register: no ps2ptr, or the test goes dead.
        uint32_t* lineArray = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(
            *reinterpret_cast<const uint32_t*>(globalStruct + offsetof(PathAreaInfo, lineDataHeader) + groupIdx * 36)));
        if (lineArray == nullptr || lineArray[0] == 0) {
            continue;
        }

        uint32_t lineCount = lineArray[0];
        for (uint32_t lineIdx = 0; lineIdx < lineCount; lineIdx++) {
            uint8_t* lineData =
                ::manager::getLineData(reinterpret_cast<uint8_t*>(lineArray), static_cast<int32_t>(lineIdx));
            if (lineId == reinterpret_cast<UserPathLineData*>(lineData)->eventLineIdA ||
                lineId == reinterpret_cast<UserPathLineData*>(lineData)->eventLineIdB) {
                reinterpret_cast<UserPathLineData*>(lineData)->attrFlags =
                    reinterpret_cast<UserPathLineData*>(lineData)->defaultAttrFlags;
            }
        }
    }
}

extern void execPointListSort(void* pathWork, void* list, void* pos);
// GAMECORE 0x401DB2E0 -- eight INTEGER arguments (a0..a3, t0..t3) and no floats;
// see path/point_data_by_area_idx.h for the derivation.  No caller in this file.
extern int32_t getNearPoint(void* pathWork, int32_t mode, int32_t* outPointIdx, int32_t* outAreaIdx, void* list,
                            void* refPos, int32_t searchMode, int32_t pass);
extern int32_t gStatGobjDispGflagChk(int flagID);
extern std::int32_t _gameIWorkChk(int index);

// --- Group Point (GP) Conditions ---
// GP = group point, used for navigation/waypoint paths.

// --- Direction Point (DP) Conditions ---
// DP = direction point, likely used for orientation/facing targets.

// --- Damage/Attack Conditions ---
// These check if the boss/character was damaged and what type of attack hit.

// --- Boss/Control Mode Conditions ---

// --- Horse/Player Interaction Conditions ---

// --- Character Control Functions ---

// --- Waypoint/Orientation Conditions ---

// --- Game Object Conditions ---

// --- Hint System Conditions ---

}  // namespace gamecore
