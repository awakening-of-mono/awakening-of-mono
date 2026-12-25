#pragma once
// getPointDataFromEvent — PREVIEW GAMECORE 0x401DB618.

#include <cstdint>

#include "../../manager/ai/point_data.h"  // manager::getPointData (0x402E3C80)
#include "path_info_struct.h"
#include "coop_path_backend.h"
#include "user_path_work_struct.h"

extern intptr_t getPathInfo(void* work);

// Exact port of getPathInfo (RETAIL GAMECORE 0x401F9420)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA258 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getPathInfo is hookable
inline intptr_t getPathInfo(void* workRaw) {
    AOM_MOD_HOOK(getPathInfo, workRaw);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    const int32_t areaIdx = work->areaIdx;
    return static_cast<intptr_t>(reinterpret_cast<uintptr_t>(&::gamecore::coopPathTableOf(work)[areaIdx]));
}

namespace gamecore {

// Exact port of getPointDataFromEvent (PREVIEW GAMECORE 0x401DB618):
// UPGRADED: mods -- getPointDataFromEvent is hookable
inline intptr_t getPointDataFromEvent(intptr_t work, int32_t eventId, int32_t* outIdx) {
    AOM_MOD_HOOK(getPointDataFromEvent, work, eventId, outIdx);
    const intptr_t pathInfo = ::getPathInfo(reinterpret_cast<void*>(work));

    if (outIdx != nullptr) {
        *outIdx = -1;
    }

    int32_t entryCount = reinterpret_cast<const ::gamecore::PathInfo*>(pathInfo)->entryCount;
    if (entryCount <= 0) {
        return 0;
    }

    int32_t entryIdx = 0;
    intptr_t entryCursor = pathInfo + 4;

    do {
        // A 4-byte word under a beql-on-zero test of the register: no ps2ptr, or the test goes dead.
        uint8_t* pointList =
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(*reinterpret_cast<const uint32_t*>(entryCursor)));

        if (pointList != nullptr) {
            int32_t pointCount = *reinterpret_cast<const int32_t*>(pointList);
            int32_t pointIdx = 0;

            if (pointCount != 0) {
                for (;;) {
                    uint8_t* record = ::manager::getPointData(pointList, pointIdx);

                    if (record != nullptr &&
                        eventId == reinterpret_cast<const ::gamecore::UserPathPointData*>(record)->eventId) {
                        if (outIdx != nullptr) {
                            *outIdx = pointIdx;
                        }
                        return reinterpret_cast<intptr_t>(record);
                    }

                    pointCount = *reinterpret_cast<const int32_t*>(pointList);
                    ++pointIdx;
                    if (static_cast<uint32_t>(pointIdx) >= static_cast<uint32_t>(pointCount)) {
                        break;
                    }
                }
                entryCount = reinterpret_cast<const ::gamecore::PathInfo*>(pathInfo)->entryCount;
            }
        }

        ++entryIdx;
        entryCursor += 36;
    } while (entryIdx < entryCount);

    return 0;
}

}  // namespace gamecore
