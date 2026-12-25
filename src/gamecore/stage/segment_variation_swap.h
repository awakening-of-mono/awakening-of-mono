#pragma once
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "stage_segments_4slot_load.h"          // 0x401236F0, 0x40124428, 0x40123928
#include "stage_segments_3slot_load.h"          // 0x40124220
#include "stage_segments_1slot_load.h"          // 0x40123E40
#include "stage_segments_1slot_unload.h"        // 0x40124030
#include "stage_context_struct.h"

namespace gamecore {
inline bool aom_coopSegmentVariationSwap(std::int32_t variation);  // link/bridges/coop_stream.h
}

// Unknown GAMECORE functions in 0x40123xxx range
// These functions handle stage loading and object management

// Globals
namespace gamecore {
extern int32_t DldSysUndefSymbol;  // Null marker
}

// Helper: Calculate segment index from data pointer
inline int32_t calcSegmentIndex(int32_t data_ptr) {
    if (data_ptr == 0)
        return -1;
    return (data_ptr >> 2) * -0x33333333;  // Magic division
}

// Exact port of segmentVariationSwapTask (PREVIEW GAMECORE 0x40124770), unnamed FUN_40124770
// Name invented: not in the binary
// UPGRADED: coop -- while P2 streams, P1's variation reaches only the segments P1 holds
// UPGRADED: mods -- segmentVariationSwapTask is hookable
inline void segmentVariationSwapTask(int32_t variation) {
    AOM_MOD_HOOK(segmentVariationSwapTask, variation);
    // sect-5 base 0x40208DF0 (HI16 sym_idx=2 sect=5) + the LO16 addends 0xEEC / 0xEF0 / 0xEF4.
    int32_t* const readyFlag = &segmentStreamReady();
    int32_t* const variationCell = reinterpret_cast<int32_t*>(&segmentVariation());
    int32_t* const swapBusy = &segmentVariationSwapBusy();
    // sect-11 is NOBITS and loads at 0x4020FA00; LO16 addends 0x4A58 and 0x4A40.  Same two
    // lists stageUnloadSegmentLists walks and stageSegmentStreamTask rebuilds.
    int32_t* const nearList = ::kernel::platform::coop::areaStore(0, &stageNearAreaStore());
    int32_t* const farList = ::kernel::platform::coop::areaStore(1, &stageFarAreaStore());

    while (*readyFlag == 0) {  // 401247A4 / 401247BC
        ::gamecore::scrRun();  // 401247B0
    }
    if (::gamecore::aom_coopSegmentVariationSwap(variation))
        return;

    const int32_t nearHead = *nearList;            // 401247D4, before the stores
    *readyFlag = 0;                                // 401247DC
    *swapBusy = 1;                                 // 401247E4
    const int32_t prevVariation = *variationCell;  // 401247E8
    *variationCell = variation;                    // 401247F0, the bltz delay slot

    if (nearHead >= 0) {              // 401247EC
        const int32_t* p = nearList;  // 401247F4
        int32_t seg = *p;             // 401247F8
        for (;;) {
            ++p;                                                             // 40124800
            ::loadStageSegments4Slot(static_cast<uint32_t>(seg));            // 40124804
            ::gamecore::loadStageSegments3Slot(static_cast<uint32_t>(seg));  // 4012480C
            const int32_t next = *p;                                         // 40124814
            if (next < 0)
                break;   // 40124818 bgezl
            seg = next;  // 4012481C
        }
    }

    if (*farList >= 0) {             // 40124828/2C
        const int32_t* p = farList;  // 40124834
        int32_t seg = *p;            // 40124838
        for (;;) {
            ::gamecore::loadStageSegments1Slot(seg);  // 40124840
            ++p;                                      // 40124844
            const int32_t next = *p;                  // 40124848
            if (next < 0)
                break;   // 4012484C bgezl
            seg = next;  // 40124850
        }
    }

    ::gamecore::scrRun();            // 40124854
    *variationCell = prevVariation;  // 4012485C

    if (*nearList >= 0) {             // 40124860/64, a fresh load
        const int32_t* p = nearList;  // 4012486C
        int32_t seg = *p;             // 40124870
        for (;;) {
            ++p;                                                     // 40124878
            ::unloadStageSegments3Slot(static_cast<uint32_t>(seg));  // 4012487C
            ::unloadStageSegments(static_cast<uint32_t>(seg));       // 40124884
            const int32_t next = *p;                                 // 4012488C
            if (next < 0)
                break;   // 40124890 bgezl
            seg = next;  // 40124894
        }
    }

    if (*farList >= 0) {             // 4012489C/A0
        const int32_t* p = farList;  // 401248A8
        int32_t seg = *p;            // 401248AC
        for (;;) {
            ::gamecore::unloadStageSegments1Slot(seg);  // 401248B0
            ++p;                                        // 401248B4
            const int32_t next = *p;                    // 401248B8
            if (next < 0)
                break;   // 401248BC bgezl
            seg = next;  // 401248C0
        }
    }

    ::gamecore::scrRun();        // 401248C4
    *variationCell = variation;  // 401248CC
    *swapBusy = 0;               // 401248D4
    *readyFlag = 1;              // 401248D8
}

// Exact port of checkSegmentInGridCell (RETAIL GAMECORE 0x40128588)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40124AB0 -- the chip record is 0x9C bytes
// UPGRADED: mods -- checkSegmentInGridCell is hookable
inline int32_t checkSegmentInGridCell(int32_t packedSegmentId, uint32_t* segmentRef) {
    AOM_MOD_HOOK(checkSegmentInGridCell, packedSegmentId, segmentRef);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t segmentRefAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(segmentRef));
    uint32_t list = 0;
    {
        const uint32_t ref = segmentRefAddr;  // 40124ab4
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            list = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    if (list == 0)
        return 0;  // 40124b00
    uint32_t count = 0;
    {
        const uint32_t ref = segmentRefAddr;  // 40124b08
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            count = ps2ptr<::kernel::SheetHeader>(base)->count;
    }

    const uint32_t gridIdx = static_cast<uint32_t>((packedSegmentId >> ::gamecore::kStageSegAreaShift) &
                                                   ::gamecore::kStageSegAreaMask);  // 40124b4c
    const uint32_t cell = (segmentVariation() << 2) + stageLayoutData() + gridIdx * 156u + 8u;
    uint32_t target = 0;
    {
        const uint32_t ref = cell;  // 40124b90
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
            target = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t elemIdx = static_cast<int32_t>(static_cast<uint32_t>(packedSegmentId) << 27) >> 27;  // 40124bec
    const uint32_t matchAddr = target + static_cast<uint32_t>(elemIdx * 60);

    if (count == 0)
        return 0;  // 40124c04
    uint32_t entry = list;
    for (int32_t i = static_cast<int32_t>(count) - 1; i != -1; --i, entry += 4u) {  // 40124c20..c88
        uint32_t elem = 0;
        {
            const uint32_t ref = entry;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
                elem = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (elem == matchAddr)
            return 1;  // 40124c7c -> 40124be0
    }
    return 0;
}

namespace gamecore {
inline int getstagenumber(int packedStageId);
}  // 0x40122978

// Exact port of getSegmentIndexFromCoords (RETAIL GAMECORE 0x401283F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40124910 -- the chip record is 0x9C bytes
// UPGRADED: mods -- getSegmentIndexFromCoords is hookable
// a0 is overwritten before any read; the sub-grid coordinates are a1 (x) and a2 (z).
inline int32_t getSegmentIndexFromCoords(int a0 /*a0, dead*/, int x, int z) {
    AOM_MOD_HOOK(getSegmentIndexFromCoords, a0, x, z);
    const uint8_t* const info =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(reinterpret_cast<int32_t&>(stageManagerState())));
    if (z < 0)
        z = 0;  // 4012491C/24 movn
    if (x < 0)
        x = 0;  // 4012492C/30 movn
    const int32_t subDivZ = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipDivZ;  // t0
    const int32_t subDivX = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipDivX;  // a3
    const int32_t chipsX = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipsX;     // t2
    const float chipH = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipHeight;
    const float chipW = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipWidth;
    const float spanZ =
        chipH * static_cast<float>(reinterpret_cast<const ::gamecore::StageManagerStateRec*>(info)->chipsY);
    const float stepZ = ::vu0::ps2_div(chipH, static_cast<float>(subDivZ));
    const float spanX = chipW * static_cast<float>(chipsX);
    const float stepX = ::vu0::ps2_div(chipW, static_cast<float>(subDivX));
    // 0x40124980 `beql a3,zero` + `break` traps a zero subDivX before `div v0,a3`; `div v1,t0`
    // has no trap.  The host cannot take either, so both return the not-found value.
    if (subDivX == 0 || subDivZ == 0)
        return -1;
    const int32_t chipTable = reinterpret_cast<int32_t&>(stageLayoutData());   // t3
    const int32_t variation = reinterpret_cast<int32_t&>(segmentVariation());  // t4

    int32_t cz = static_cast<int32_t>(::vu0::ps2_div(spanZ, stepZ)) - 1;  // 401249C0..C8
    if (z < cz)
        cz = z;                                                           // 401249CC/D0
    int32_t cx = static_cast<int32_t>(::vu0::ps2_div(spanX, stepX)) - 1;  // 401249D4..E0
    if (x < cx)
        cx = x;                                               // 401249E4/E8
    const int32_t chipZ = cz / subDivZ, remZ = cz % subDivZ;  // 401249DC div
    const int32_t chipX = cx / subDivX, remX = cx % subDivX;  // 401249F4 div
    const int32_t chip = chipZ * chipsX + chipX;              // 40124A04/08 s0
    const int32_t sub = remZ * subDivX + remX;                // 401249F8 mult1, 40124A3C

    const uint32_t slot = static_cast<uint32_t>(chipTable + (chip * 39 + variation) * 4 + 8);
    const uint32_t op = *::kernel::ps2mem::ps2ptr<uint32_t>(slot);
    const uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t obj = back ? *::kernel::ps2mem::ps2ptr<int32_t>(slot - back) : 0;
    int32_t loaded = 0;
    if (obj != 0 && obj != ::gamecore::DldSysUndefSymbol)  // DldSysUndefSymbol
        loaded =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(obj))->count);
    if (loaded == 0)
        return -1;  // 40124A98
    const int32_t key =
        (chip << ::gamecore::kStageSegAreaShift) | (sub & ::gamecore::kStageSegSlotMask);  // 40124A78..80
    return (::gamecore::getstagenumber(key) << ::gamecore::kStageSegStageShift) | key;     // 40124A84..94
}

// Exact port of stageGridCoordClamp (PREVIEW GAMECORE 0x401276E8)
// Name invented: not in the binary
// UPGRADED: mods -- stageGridCoordClamp is hookable
// the seamless-stage neighbour segment resolver.
inline void stageGridCoordClamp(std::int32_t farList, std::int32_t prevFarList) {
    AOM_MOD_HOOK(stageGridCoordClamp, farList, prevFarList);
    using ::kernel::ps2mem::ps2ptr;
    // *(int32_t*)0x40209CD4 is the stage-grid context POINTER, re-read wherever the binary
    // re-reads it: 0x4012772C / 0x401277C4 / 0x401277F0 / 0x4012780C / 0x40127904.

    const float gv340 = gcGlobal()->cameraPos[0];  // 0x40127730 lwc1 f5,0(v1)
    const float gv348 = gcGlobal()->cameraPos[2];  // 0x4012774C lwc1 f2,8(v1)

    const std::int32_t s2 = farList;      // 0x4012777C daddu s2,a0,zero (bltz delay, ALWAYS)
    const std::int32_t s5 = prevFarList;  // 0x401276FC daddu s5,a1,zero

    std::int32_t ctx = reinterpret_cast<std::int32_t&>(stageManagerState());  // 0x4012772C
    const float stageExtentX =
        ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipWidth *
        static_cast<float>(ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipsX);
    const float stageExtentZ =
        ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipHeight *
        static_cast<float>(ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipsY);
    std::int32_t cellX = static_cast<std::int32_t>(stageExtentX * 0.5f - gv340);  // 0x40127758..0x4012776C
    std::int32_t cellZ = static_cast<std::int32_t>(gv348 + stageExtentZ * 0.5f);  // 0x4012775C..0x40127774

    if (cellX < 0) {
        cellX = 0;  // 0x401277B8/BC
    } else {
        const float cellXf = static_cast<float>(cellX);                 // 0x40127780/84
        std::int32_t clampedX = static_cast<std::int32_t>(cellXf);      // 0x4012778C/90
        if (stageExtentX < cellXf) {                                    // 0x40127788 c.olt.s
            clampedX = static_cast<std::int32_t>(stageExtentX - 1.0f);  // 0x4012779C..AC
        }
        cellX = clampedX;  // both delay slots
    }

    ctx = reinterpret_cast<std::int32_t&>(stageManagerState());  // 0x401277C4, bltz delay slot -- ALWAYS
    if (cellZ < 0) {
        cellZ = 0;  // 0x40127818
    } else {
        const float cellZf = static_cast<float>(cellZ);  // 0x401277C8/CC
        const float stageDepth =
            ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipHeight *
            static_cast<float>(ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipsY);
        cellZ = static_cast<std::int32_t>(cellZf);                 // 0x401277DC/E0
        if (stageDepth < cellZf) {                                 // 0x401277E8 c.olt.s
            cellZ = static_cast<std::int32_t>(stageDepth - 1.0f);  // 0x401277F4..0x40127804
        }
        ctx = reinterpret_cast<std::int32_t&>(stageManagerState());  // 0x401277F0 / 0x4012780C, both paths
    }

    // ---- L781C ----------------------------------------------------------------
    std::int32_t parkIdx = 0;  // 0x40127820 sw zero,0(sp)
    const std::int32_t divWidth = static_cast<std::int32_t>(::vu0::ps2_div(
        ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipWidth,
        static_cast<float>(ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipDivX)));
    const std::int32_t divX = cellX / divWidth;      // 0x4012785C div / mflo
    const std::int32_t cellXRem = cellX % divWidth;  // mfhi, spilled to sp+4
    const std::int32_t divDepth = static_cast<std::int32_t>(::vu0::ps2_div(
        ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipHeight,
        static_cast<float>(ps2ptr<::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(ctx))->chipDivZ)));
    std::int32_t probeDivX = divX;                   // 0x4012787C
    const std::int32_t divZ = cellZ / divDepth;      // 0x40127884 div / mflo
    const std::int32_t cellZRem = cellZ % divDepth;  // mfhi, spilled to sp+8
    std::int32_t probeDivZ = divZ;                   // 0x40127890

    // 0x4012789C -- NOTE a0 is s5 here (set 0x4012781C), not s2 as in the other three calls.
    const std::int32_t seg = getSegmentIndexFromCoords(s5, probeDivX, probeDivZ);

    // 0x401278A8..0x401278FC: is `seg` already present in the s5 list (terminated by the
    // first negative entry)?  If so, jump straight to the L79DC retry.
    bool alreadyListed = false;
    if (seg >= 0) {                                                                 // 0x401278A8 bltz v1
        if (*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s5)) >= 0) {           // 0x401278B4 bltzl
            std::int32_t p = s5;                                                    // 0x401278BC
            std::int32_t w = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(p));  // 0x401278C0
            for (;;) {
                if (w == seg) {
                    alreadyListed = true;
                    break;
                }  // 0x401278C8 beq
                p += 4;                                                    // delay, ALWAYS
                w = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(p));  // 0x401278D0
                if (w < 0) {
                    alreadyListed = false;
                    break;
                }  // 0x401278E4 bgez
            }
        }
    }
    std::int32_t retryDivX = divX;  // 0x40127900, the bne delay slot -- ALWAYS
    std::int32_t retryDivZ = divZ;
    // true: straight to the park at L7AAC; false: the retry at L79DC.
    const bool parked = !alreadyListed && [&]() {
        {
            // ---- 0x40127904: recompute the grid cell from the packed id in farList[0] ----
            const std::int32_t stateRec = reinterpret_cast<std::int32_t&>(stageManagerState());  // 0x40127904
            const std::int32_t packed = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s2));   // 0x40127908
            const std::int32_t chipIndex =
                (packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;  // sra 5 ; andi 0x3ff
            const std::int32_t subDivIndex = (packed << 27) >> 27;                           // sll 27 ; sra 27
            const std::int32_t ctx34 =
                ps2ptr<const ::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(stateRec))->chipsX;
            const std::int32_t ctx3C =
                ps2ptr<const ::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(stateRec))->chipDivX;
            const std::int32_t ctx40 =
                ps2ptr<const ::gamecore::StageManagerStateRec>(static_cast<std::uint32_t>(stateRec))->chipDivZ;
            const std::int32_t q0 = chipIndex / ctx34;     // 0x40127924 div / mflo
            const std::int32_t r0 = chipIndex % ctx34;     // mfhi
            const std::int32_t q1 = subDivIndex / ctx3C;   // 0x4012793C div / mflo
            const std::int32_t r1 = subDivIndex % ctx3C;   // mfhi (see the mult1 note)
            const std::int32_t curDivZ = q0 * ctx40 + q1;  // mult1 ; addu (delay)
            const std::int32_t curDivX = r0 * ctx3C + r1;  // mult ; addu

            if (curDivX < 0) {  // 0x40127954 bgez -> L7990
                // 0x4012795C..0x40127988
                const std::int32_t r = getSegmentIndexFromCoords(s2, divX, divZ);
                bool ok;
                if (r < 0) {
                    ok = false;
                }  // 0x4012796C bltzl
                else {
                    *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s2)) = r;
                    ok = true;
                }  // 0x40127974/78
                if (ok)
                    parkIdx = 1;  // 0x40127984/88
                return true;      // 0x4012797C / 0x40127984
            }

            // ---- L7990 ----------------------------------------------------------------
            std::int32_t d = divX - curDivX;  // 0x40127990
            if (d < 0)
                d = curDivX - divX;  // 0x40127994 bltzl
            retryDivX = divX;        // 0x401279A4, ALWAYS
            if (!(d < 2))
                return false;  // 0x401279A0 beq

            const std::int32_t e = divZ - curDivZ;  // 0x401279A8
            if (e < 0) {                            // 0x401279AC bltz
                if (!((curDivZ - divZ) < 2)) {      // 0x401279C8/CC/D0
                    retryDivX = divX;               // 0x401279D8
                    return false;
                }
            } else {
                // 0x401279B4 beql to L79E0 with retryDivZ = divZ in its delay slot: L79DC's own store.
                if (!(e < 2))
                    return false;
            }

            // ---- L7A08: nudge the probe one cell toward the true position ---------------
            if (divX < curDivX && (divWidth - 20) < cellXRem) {  // 0x40127A08 / 0x40127A18/24
                probeDivX = divX + 1;
            } else if (curDivX < divX) {                       // 0x40127A30
                probeDivX = divX - ((cellXRem < 20) ? 1 : 0);  // 0x40127A3C/40
            }
            if (divZ < curDivZ && (divDepth - 20) < cellZRem) {  // 0x40127A48 / 0x40127A58/64
                probeDivZ = divZ + 1;
            } else if (curDivZ < divZ) {                       // 0x40127A70
                probeDivZ = divZ - ((cellZRem < 20) ? 1 : 0);  // 0x40127A7C/80
            }
            {
                const std::int32_t r = getSegmentIndexFromCoords(s2, probeDivX, probeDivZ);  // 0x40127A8C
                bool ok;
                if (r < 0) {
                    ok = false;
                }  // 0x40127A94 bltzl
                else {
                    *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s2)) = r;
                    ok = true;
                }  // 0x40127A9C/A0
                parkIdx = ok ? 1 : 0;  // 0x40127AA4 sltu
            }
            return true;
        }
    }();
    if (!parked) {
        retryDivZ = divZ;  // 0x401279DC
        {
            const std::int32_t r = getSegmentIndexFromCoords(s2, retryDivX, retryDivZ);  // 0x401279E0
            bool ok;
            if (r < 0) {
                ok = false;
            }  // 0x401279E8 bltzl
            else {
                *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s2)) = r;
                ok = true;
            }  // 0x401279F0/F4
            if (ok)
                parkIdx = 1;  // 0x40127A00/04
        }
    }

    // L7AAC, 0x40127AAC..0x40127AE4: park -1 in farList[parkIdx].
    *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s2 + parkIdx * 4)) = -1;
}

#include "seamless_stage.h"
// === end transitional wrapper ===
