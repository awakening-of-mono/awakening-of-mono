#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "seamless_layout_struct.h"

void unloadStageSegments3Slot(uint32_t segment);
void unloadStageSegments(uint32_t segment);
void unloadStageSegments2Slot(uint32_t segment);

namespace gamecore {
extern uint32_t& g_stageLayoutData;  // 0x40209CD8 (sect=5 base 0x40208DF0 + 0xEE8)
extern int32_t DldSysUndefSymbol;
void unloadStageSegments1Slot(int32_t inputCoord);  // 0x40124030 - src/gamecore/stage/stage_segments_1slot_unload.h
inline void aom_coopAreaListsCleared();             // link/bridges/coop_stream.h
}

// Exact port of stageUnloadSegmentLists (RETAIL GAMECORE 0x4012BBD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40128078 -- the chip record is 0x9C bytes; waits on bit 0 only
// UPGRADED: coop -- while P2 streams, the lists are the union stores, each segment unloads with the
// variation it was loaded with, and P2's lists empty with them
// UPGRADED: mods -- stageUnloadSegmentLists is hookable
inline void stageUnloadSegmentLists(void) {
    AOM_MOD_HOOK(stageUnloadSegmentLists);
    // 0x4012807C/84: lui + `addiu v1,v0,19032` (0x4A58) against the sect=11 base.
    int32_t* inputList = ::kernel::platform::coop::areaStore(0, &stageNearAreaStore());
    const uint32_t LINK_MASK = ::kernel::ps2mem::kBackRefOffsetMask;  // s4

    // 0x401280ac: Early exit if list is empty (first element < 0)
    if (!(inputList[0] < 0)) {
        // 0x401280b8-0x401280dc: Initialize loop variables
        {
            int32_t* listBase = inputList;  // s7 = v1
            uint32_t outSlotOffset = 0;     // v1 = 0 (byte offset into list)
            int32_t* inCursor = listBase;   // s1 input iterator
            uint32_t outOffset = 0;         // s3 output offset counter

            // 0x401280e0: Main processing loop
            while (true) {
                int32_t segmentId = *inCursor;  // s0 = current input element

                // 0x401280e4: s2 = &listBase[v1_off / 4] (output slot pointer)
                int32_t* outSlot = reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(listBase) + outSlotOffset);

                // 0x401280e8-0x401280f4: two spawner calls, DIFFERENT callees
                // (truetarget=0x40124428, then truetarget=0x40123928)
                {
                    const ::kernel::platform::coop::VariationScope variation(
                        ::kernel::platform::coop::loadedVariation(0, segmentId));
                    unloadStageSegments3Slot(static_cast<uint32_t>(segmentId));
                    unloadStageSegments(static_cast<uint32_t>(segmentId));
                }

                // 0x40128104 `lw a2,772(v0)`, v0 = gcGlobalVar: the pool initgc stores at +0x304.
                uint32_t taskConfig = gcGlobal()->rootPtn;

                int taskHandle = ::gamecore::createScriptObj(
                    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::handleStageUnload),
                    static_cast<uint32_t>(segmentId), static_cast<uint32_t>(taskConfig), 0x1000u, 0u, 1u, 0u, 0u);

                // 0x40128128-0x40128138: Link task into global list
                ::kernel::isysAddGroupWithLinkParam(taskHandle, static_cast<int32_t>(cell::gamecore::stageStreamGroup),
                                                    0, 0);

                // 0x4012813c-0x40128140: spawner call (truetarget=0x40123cd0)
                unloadStageSegments2Slot(static_cast<uint32_t>(segmentId));

                // 0x40128144 skips the first scrRun; its delay slot performs this load.
                int32_t slotValue = *outSlot;  // v1 = *s2

                for (;;) {  // process_slot
                    // 0x4012815C `lw a2,-25384(s6)`, s6 = 0x40210000: re-read on every pass.
                    const uint32_t stageTable = gamecore::g_stageLayoutData;

                    // 0x40128160-0x4012816c: Extract stage index and slot offset
                    int32_t stageIndex =
                        (slotValue >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;  // a1
                    int32_t slotOffset = (slotValue << 27) >> 27;  // v1 (sign extend 5 bits)

                    // 0x40128170-0x4012818c: Compute stage table offset
                    uint32_t stageOff = static_cast<uint32_t>(stageIndex) * 0x9CU;  // v0

                    // slotOffset * 15 * 4 = slotOffset * 0x3C
                    uint32_t slotOff = static_cast<uint32_t>(slotOffset) * 0x3CU;  // a3

                    // 0x40128190-0x401281ac: the chip record's +8 ref, resolved
                    const uint32_t linkRef = stageTable + stageOff + 8U;
                    const ::kernel::ps2mem::BackRef<void> tag =
                        *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(linkRef);
                    const uint32_t sheetWord =
                        tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(linkRef - tag.back()) : 0u;  // a2

                    // 0x401281b4-0x401281e0: Validate resolved object
                    uint32_t computed = 0;  // v0
                    if (sheetWord != 0 && sheetWord != static_cast<uint32_t>(gamecore::DldSysUndefSymbol)) {
                        const ::kernel::SheetHeader* const sheet =
                            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(sheetWord);
                        computed = sheet->dataAdrs + tag.index() * sheet->type->recordSize;
                    }

                    // 0x401281e4-0x401281ec: the row's flags bit 0
                    const ::gamecore::SeamlessLayout* const row =
                        ::kernel::ps2mem::ps2ptr<const ::gamecore::SeamlessLayout>(computed + slotOff);
                    uint32_t flags = row->flags & 1U;  // v0

                    // 0x401281f0: If slot is active, wait and retry
                    if (flags != 0) {
                        // 0x40128150: Call wait function
                        ::gamecore::scrRun();
                        // 0x40128158: Reload slot value
                        slotValue = *outSlot;  // v1
                        continue;
                    }
                    break;
                }

                // 0x401281f8-0x401281fc: Advance iterators
                inCursor += 1;              // addiu s1,s1,4
                outOffset += 4;             // addiu s3,s3,4
                outSlotOffset = outOffset;  // daddu v1,s3,zero (via delay slot at 0x40128208)

                // 0x40128200-0x40128204: Check next element (loop condition)
                if (*inCursor >= 0) {
                    continue;  // bgez v0,0x401280e0
                }
                break;  // list terminator reached
            }
        }
    }
    // 0x4012820C-0x40128238: clear the near segment list (+0x4A58) -- the SAME cell
    // inputList was read from, re-derived at 0x40128214 by an identical lui/addiu pair.
    {
        int32_t* ptr = inputList;
        for (int32_t i = 4; i >= 0; i--) {
            ptr[i] = -1;
        }
    }

    // 0x4012823C-0x4012826C: walk the far segment list (+0x4A40), calling 0x40124030 per
    // element until a negative terminator.
    {
        int32_t* workPtr = ::kernel::platform::coop::areaStore(1, &stageFarAreaStore());
        if (workPtr[0] >= 0) {
            int32_t idx = 0;
            do {
                const ::kernel::platform::coop::VariationScope variation(
                    ::kernel::platform::coop::loadedVariation(1, workPtr[idx]));
                gamecore::unloadStageSegments1Slot(workPtr[idx]);
                idx++;
            } while (workPtr[idx] >= 0);
        }
    }

    // 0x40128270-0x40128290: clear the far segment list (+0x4A40)
    {
        int32_t* ptr = ::kernel::platform::coop::areaStore(1, &stageFarAreaStore());
        for (int32_t i = 4; i >= 0; i--) {
            ptr[i] = -1;
        }
    }

    // 0x40128294-0x401282C0: clear +0x4B28
    {
        int32_t* ptr = &stageCoveredChipList();
        for (int32_t i = 4; i >= 0; i--) {
            ptr[i] = -1;
        }
    }
    gamecore::aom_coopAreaListsCleared();
}
