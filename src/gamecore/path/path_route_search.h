#pragma once

#include <cstdint>
#include <cstring>

#include "point_data_by_area_idx.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"
#include "user_path_work_struct.h"

extern int selectNearestTarget(void* a0, int a1, int a2, int a3, int t0);

namespace gamecore {

// Exact port of pathWorkRouteSearch (RETAIL GAMECORE 0x401F5A58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D7728 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- pathWorkRouteSearch is hookable
inline std::int32_t pathWorkRouteSearch(void* pathWork) {
    AOM_MOD_HOOK(pathWorkRouteSearch, pathWork);
    std::uint8_t* const work = static_cast<std::uint8_t*>(pathWork);  // s2
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);

    // 0x401F5A5C/0x401F5A70/0x401F5A78
    ::gamecore::PathNode* const nodes = ::kernel::ps2mem::ps2ptr<::gamecore::PathNode>(
        static_cast<std::uint32_t>(cell::gamecore::pathNodeTable));                                     // s8
    std::uint8_t* const areas = reinterpret_cast<std::uint8_t*>(::gamecore::coopPathTableOf(workObj));  // a2

    // 0x401F5A98..0x401F5AB8: the area struct is picked up before the early-out
    // (the `addu s3,v1,a2` sits in the branch's delay slot).
    const std::int32_t areaIdx = workObj->areaIdx;                                                            // a1
    const ::gamecore::PathInfo* const area = reinterpret_cast<const ::gamecore::PathInfo*>(areas) + areaIdx;  // s3
    if (workObj->routeSearchDone != 0) {                                                                      // a3
        return 1;                                                                                             // v0 = 1
    }

    // 0x401F5ABC..0x401F5AD4: latch the "already replanned this frame" flag, then
    // bail on an empty or overfull list.  `sltiu` -> the 20 test is UNSIGNED.
    const std::int32_t count = workObj->passageCount;
    workObj->routeSearchDone = 1;
    if (count == 0) {
        return 0;
    }
    if (static_cast<std::uint32_t>(count) >= 20u) {
        return 0;
    }

    // 0x401F5AD8..0x401F5AF4: ask for a route out of the list's head entry.
    // Entry array is work+0xF0 + idx*32; a1 = entry+4 (int16), a2 = entry+0xC.
    const ::gamecore::PassageWork* const head = &workObj->passages[count - 1];
    if (::selectNearestTarget(work, head->pointIdx, head->areaIdx, workObj->routePointIdx, workObj->routeAreaIdx) ==
        0) {
        // 0x401F5B00/04: no route -> drop the whole list.
        workObj->passageCount = 0;
        return 0;
    }

    // 0x401F5AFC..0x401F5B14: both operands are RELOADED after the call.
    std::int32_t node = lookupPathPointByAreaIdx(workObj, workObj->routePointIdx,
                                                 workObj->routeAreaIdx);  // s0
    std::int32_t hops = 0;                                                // s7

    // 0x401F5B18..0x401F5B30: room = 20 - count, computed once, kept at sp+4.
    const std::int32_t room = 20 - workObj->passageCount;  // sp+4

    // 0x401F5B3C..0x401F5B84: climb the parent chain to its root, counting hops.
    // A node whose parent is itself IS the root, so an immediate hit leaves hops 0.
    if (node != nodes[node].parentNode) {
        const std::int32_t limit = area->pointTotal;  // a0
        for (;;) {
            ++hops;  // 0x401F5B50
            if (limit < hops) {
                return 0;  // 0x401F5CF8/FC
            }
            node = nodes[node].parentNode;
            if (node == nodes[node].parentNode) {
                break;  // 0x401F5B7C
            }
        }
    }
    std::int32_t curPointIdx = workObj->routePointIdx;  // s4

    // 0x401F5B88..0x401F5BA0: the hop count is saved (sp+0) for the tail; the walk
    // index starts one below it, and the node is resolved a second time.
    const std::int32_t routeLen = hops;                                 // sp+0
    std::int32_t walk = hops - 1;                                       // s7
    std::int32_t curAreaIdx = workObj->routeAreaIdx;                    // s5
    node = lookupPathPointByAreaIdx(workObj, curPointIdx, curAreaIdx);  // s0

    // 0x401F5BA4..0x401F5C70: walk back down the chain writing one record per hop.
    if (walk >= 0) {
        for (;;) {
            // 0x401F5BB0..0x401F5BBC: `slt` -> this bound is SIGNED.
            if (walk < room) {
                // 0x401F5BC0..0x401F5BE0: the slot index reloads the live count,
                // and the line index is read BEFORE the call (delay slot).
                const std::int32_t slot = workObj->passageCount + walk;  // s3
                const std::int16_t nodeLineIdx = nodes[node].lineIdx;    // s6
                void* const pointData =
                    getPointDataByAreaIdx(workObj, static_cast<std::uint32_t>(curPointIdx), curAreaIdx);
                // 0x401F5BE8/EC: null point data skips the record entirely; the
                // 20 test here is SIGNED (`slti`).
                if (pointData != nullptr && slot < 20) {
                    ::gamecore::PassageWork* const rec = workObj->passages + slot;
                    std::memcpy(rec->pos, pointData, 16);  // lq/sq
                    rec->pointIdx = static_cast<std::int16_t>(curPointIdx);
                    rec->areaIdx = curAreaIdx;
                    rec->lineIdx = nodeLineIdx;
                    rec->rayCut = 1;
                    rec->routeEnd = 0;
                    rec->lock = 0;
                    // 0x401F5C2C..0x401F5C3C: the same +0x10 word is then set to 1
                    // through a second base (work + slot*32 + 0x110).  Both stores
                    // hit one cell; the zero above is what the binary writes first.
                    workObj->passages[slot].routeEnd = 1;
                }
            }

            // 0x401F5C44..0x401F5C70: step to the parent and take ITS point/area.
            --walk;
            node = nodes[node].parentNode;
            const ::gamecore::PathNode* const parentRec = &nodes[node];
            curAreaIdx = parentRec->areaIdx;    // s5
            curPointIdx = parentRec->pointIdx;  // s4
            if (walk < 0) {
                break;  // 0x401F5C6C
            }
        }
    }

    // 0x401F5C74..0x401F5CA0: grow the list by the route length, clamped to 20.
    if (routeLen > 0) {
        const std::int32_t grown = workObj->passageCount + routeLen;
        workObj->passageCount = grown;
        if (static_cast<std::uint32_t>(grown) >= 20u) {  // sltiu
            workObj->passageCount = 20;
        }
    }
    std::int32_t tail = workObj->passageCount;  // a0

    // 0x401F5CA4..0x401F5CD8: append a terminator only when there is room (UNSIGNED
    // `sltiu ...,19`) and the entry that would follow still names the current
    // point/area pair.
    if (static_cast<std::uint32_t>(tail) >= 19u) {
        return 1;
    }
    const ::gamecore::PassageWork* const next = &workObj->passages[tail - 1];
    const std::int32_t routePointIdx = workObj->routePointIdx;  // a2
    if (routePointIdx != next->pointIdx) {
        return 1;
    }
    const std::int32_t entryAreaIdx = next->areaIdx;
    const std::int32_t routeAreaIdx = workObj->routeAreaIdx;  // a1
    if (routeAreaIdx != entryAreaIdx) {
        return 1;
    }

    ::gamecore::PassageWork* const dst = (tail < 20) ? &workObj->passages[tail] : nullptr;
    dst->rayCut = 1;
    std::memcpy(dst->pos, workObj->goalPos, 16);  // lq/sq
    dst->pointIdx = static_cast<std::int16_t>(routePointIdx);
    dst->areaIdx = routeAreaIdx;
    dst->lineIdx = -1;
    dst->routeEnd = 0;
    dst->lock = 0;
    workObj->passageCount = workObj->passageCount + 1;
    return 1;
}

}  // namespace gamecore
