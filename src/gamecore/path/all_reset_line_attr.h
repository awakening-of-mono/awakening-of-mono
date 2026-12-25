#pragma once

#include <cstdint>

#include "point_data_from_event.h"  // ::getPathInfo + manager::getLineData
#include "path_info_struct.h"
#include "user_path_work_struct.h"

namespace gamecore {

// Exact port of allResetLineAttr (PREVIEW GAMECORE 0x401DA6A8)
// UPGRADED: mods -- allResetLineAttr is hookable
inline void allResetLineAttr(intptr_t scrWork) {
    AOM_MOD_HOOK(allResetLineAttr, scrWork);
    // 0x401DA6C4: s3 = getPathInfo(a0); s4 = 0 is set in the jal delay slot.
    uint8_t* const area = reinterpret_cast<uint8_t*>(::getPathInfo(reinterpret_cast<void*>(scrWork)));

    // 0x401DA6D0/0x401DA6D4: entry count at +0x90, `blez` skips everything.
    int32_t entryCount = reinterpret_cast<PathInfo*>(area)->entryCount;
    if (entryCount <= 0) {
        return;
    }

    int32_t entry = 0;           // s4
    uint8_t* cursor = area + offsetof(PathAreaInfo, lineDataHeader);  // s2, stride 36 (0x401DA73C)
    do {
        // A 4-byte word under a beql-on-zero test of the register: no ps2ptr, or the test goes dead.
        uint8_t* const lineArray =
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(*reinterpret_cast<const uint32_t*>(cursor)));
        if (lineArray != nullptr) {
            // 0x401DA6EC/0x401DA6F0: line count at +0. The delay slot
            // `daddu s1,zero,zero` is a PLAIN branch's, so it always runs.
            if (*reinterpret_cast<uint32_t*>(lineArray) != 0) {
                uint32_t idx = 0;  // s1, pre-increment index in a1
                do {
                    uint8_t* const line = ::manager::getLineData(lineArray, static_cast<int32_t>(idx));

                    // 0x401DA70C..0x401DA718: restore the two runtime fields from
                    // their authored originals.
                    const int32_t attr =
                        static_cast<int32_t>(reinterpret_cast<UserPathLineData*>(line)->defaultAttrFlags);
                    const uint16_t dir = reinterpret_cast<UserPathLineData*>(line)->defaultPriority;
                    reinterpret_cast<UserPathLineData*>(line)->attrFlags = static_cast<uint32_t>(attr);
                    reinterpret_cast<UserPathLineData*>(line)->priority = dir;

                    ++idx;
                    // 0x401DA720 `sltu` -- the count is compared UNSIGNED and
                    // re-read every iteration.
                } while (idx < *reinterpret_cast<uint32_t*>(lineArray));
                // 0x401DA72C: only this path reloads the entry count.
                entryCount = reinterpret_cast<PathInfo*>(area)->entryCount;
            }
        }
        ++entry;       // 0x401DA730
        cursor += 36;  // 0x401DA73C (delay slot, always runs)
    } while (entry < entryCount);  // 0x401DA734/0x401DA738
}

}  // namespace gamecore
