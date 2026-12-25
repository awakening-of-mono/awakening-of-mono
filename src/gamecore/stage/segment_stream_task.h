#pragma once
#include <cstdint>

#include "../../kernel/isys/isys_backend.h"  // ::kernel::isysGroupForFirst / ForNext / ForExit
#include "../../kernel/platform/coop_stream_backend.h"

inline void stageGridCoordClamp(std::int32_t outList, std::int32_t srcList);

inline void initSlowManager();                 // GAMECORE 0x40121EB8
inline std::int32_t CheckCamFinalizerReady();  // GAMECORE 0x40110030
inline void computeListDiffCallbacks(std::int32_t* prevList, std::int32_t* curList, void (*onAdded)(std::int32_t),
                                     void (*onRemoved)(std::int32_t),
                                     bool removeFirst);  // GAMECORE 0x401273F0

inline void threadedDispatchCall(std::int32_t segment);  // GAMECORE 0x40129C30

namespace gamecore {

void scrRun();

inline void computeStageGridNeighbors(std::int32_t* outList, std::int32_t* srcList);  // GAMECORE 0x40124C98

inline void setupEntityStageStreaming(std::int32_t segment);  // 0x40129CA8

// The two per-segment callbacks, at `gamecore::` because their bodies are (stage_segments_1slot_load.h,
// stage_segments_1slot_unload.h).
// `inline` to match the definitions, which arrive later in the TU.
inline void loadStageSegments1Slot(std::int32_t segment);    // GAMECORE 0x40123E40
inline void unloadStageSegments1Slot(std::int32_t segment);  // GAMECORE 0x40124030

inline bool aom_coopStreamAreas(std::int32_t* nearList, std::int32_t* farList);  // link/bridges/coop_stream.h
inline void bridgeArchesNear(std::int32_t* nearList, std::int32_t* prevList);    // stage/bridge_arches_backend.h

// Exact port of stageSegmentStreamTask (PREVIEW GAMECORE 0x40127AF0)
// Name invented: not in the binary
// UPGRADED: coop -- while P2 streams, the near and far lists are the union of both players' decisions
// UPGRADED: terrain_far -- outside the shrine the near list keeps the segment with the long bridge's arches
// UPGRADED: mods -- stageSegmentStreamTask is hookable
inline void stageSegmentStreamTask() {
    AOM_MOD_HOOK(stageSegmentStreamTask);
    // 0x40127AF0 `addiu sp,sp,-144`.  sp+0x00 and sp+0x20 are the two 32-byte segment lists;
    // sp+0x40 upward is the callee-save area (0x40127B20 `sd s0,64(sp)`).
    static thread_local const std::uintptr_t s_lists = ::kernel::ps2mem::createPartition(0x40, 0x10);
    std::int32_t* const nearList = reinterpret_cast<std::int32_t*>(s_lists);  // sp+0x00
    std::int32_t* const farList =
        reinterpret_cast<std::int32_t*>(s_lists + 0x20);  // sp+0x20 (0x40127B38 `addiu s2,sp,32`)

    // The three NOBITS cells; see the banner for how each was recovered.
    std::int32_t* const nearListStore =  // s3, +0x4A58
        &stageNearAreaStore();
    const std::int32_t farListStore = cell::gamecore::stageFarAreaStore;  // s4, +0x4A40
    const std::int32_t streamGroup = cell::gamecore::stageStreamGroup;    // +0x4B20

    ::initSlowManager();  // 0x40127B2C

    for (;;) {
        if (::CheckCamFinalizerReady() == 0) {
            scrRun();  // 0x40127B48
            continue;
        }
        if (segmentStreamReady() == 0) {  // 0x40127B5C/60
            scrRun();
            continue;
        }
        // 0x40127B68/6C and 0x40127B74/78: either stage-context cell being null skips the whole
        // recompute and lands on the shared yield at 0x40127C30 -- NOT on the 0x40127B48 one.
        if (reinterpret_cast<const std::int32_t&>(stageManagerState()) != 0 &&
            reinterpret_cast<const std::int32_t&>(stageLayoutData()) != 0) {
            // ---- L_B80: walk the isys group, counting members ------------------------------
            // The walk restarts from the top after every near-list rebuild (0x40127BD8), which
            // is why it is its own loop rather than a straight-line block.
            for (;;) {
                std::int32_t node = ::kernel::isysGroupForFirst(streamGroup);  // 0x40127B80
                std::int32_t count = 0;                                        // 0x40127B88 s1
                std::int32_t last = 0;                                         // 0x40127B90 s0 (delay)
                if (node != 0) {                                               // 0x40127B8C
                    do {
                        // 0x40127BA4 `lw s0,0(v0)` is the jal's DELAY SLOT, so it reads the
                        // CURRENT node's object, not the one the call returns. node->obj is
                        // folded into the host iterator.
                        last = node;
                        node = ::kernel::isysGroupForNext(node);  // 0x40127BA0
                        ++count;                                  // 0x40127BAC, a PLAIN delay slot
                    } while (node != 0);  // 0x40127BA8
                }
                if (last != 0) {                       // 0x40127BB0
                    ::kernel::isysGroupForExit(last);  // 0x40127BB8
                }
                // 0x40127BC0 `blez s1` -- a count of zero (or less) falls through to the
                // full recompute; anything else rebuilds the near list, yields, and re-walks.
                if (count <= 0)
                    break;
                ::gamecore::computeStageGridNeighbors(nearList,
                                                      ::kernel::platform::coop::areaPrev(nearListStore));  // 0x40127BC8
                scrRun();                                                                                  // 0x40127BD0
            }

            // ---- L_BE0 --------------------------------------------------------------------
            // 0x40127BC4 `daddu a0,sp,zero` is the `blez`'s delay slot and runs on both arms,
            // so a0 is the near list here as well.
            if (!aom_coopStreamAreas(nearList, farList)) {
                ::gamecore::computeStageGridNeighbors(nearList, nearListStore);  // 0x40127BE0
                bridgeArchesNear(nearList, nearListStore);
                ::computeListDiffCallbacks(nearListStore, nearList,
                                           &::threadedDispatchCall,                 // 0x40129C30
                                           &::gamecore::setupEntityStageStreaming,  // 0x40129CA8
                                           true);                                   // 0x40127C00/C04 t0 = 1

                ::stageGridCoordClamp(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(farList)),
                                      farListStore);  // 0x40127C0C
                ::computeListDiffCallbacks(reinterpret_cast<std::int32_t*>(
                                               static_cast<std::uintptr_t>(static_cast<std::uint32_t>(farListStore))),
                                           farList,
                                           &::gamecore::loadStageSegments1Slot,    // 0x40123E40
                                           &::gamecore::unloadStageSegments1Slot,  // 0x40124030
                                           false);                                 // 0x40127C28/2C t0 = 0
            }
        }

        // ---- L_C30: the shared yield both the null-context arm and the full pass reach ----
        scrRun();  // 0x40127C30
        // 0x40127C38 `beq zero,zero,0x40127B50` -- straight back to the readiness test.  There
        // is no exit edge and no `jr ra`.
    }
}

}  // namespace gamecore
