#pragma once
#include "../../manager/lighting/world_layout_struct.h"
#include "seamless_layout_struct.h"
#include "seamless_stage_decls.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/memory/ps2_memory.h"
#include "stage_context_struct.h"
#include "stage_data_struct.h"

// unloadStageSegments3Slot (0x40124428) — global-scope inline def, src/gamecore/stage/stage_segments_4slot_load.h.
extern void unloadStageSegments3Slot(uint32_t segment);
inline void unloadStageSegments(uint32_t segment);
inline void unloadStageSegments2Slot(uint32_t segment);

namespace gamecore {

// Exact port of StageManagerCheckAreaExist (RETAIL GAMECORE 0x4012B9B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40127E60 -- the chip record is 0x9C bytes
// UPGRADED: mods -- StageManagerCheckAreaExist is hookable
inline uint32_t StageManagerCheckAreaExist(const float* position) {
    AOM_MOD_HOOK(StageManagerCheckAreaExist, position);
    using ::vu0::ps2_cvt_w_s;
    using ::vu0::ps2_div;
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    if (g_stageManagerState == 0u || g_stageLayoutData == 0u) {
        return 1;
    }
    const uintptr_t st = static_cast<uintptr_t>(g_stageManagerState);
    const int32_t gridW = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipsX;
    const int32_t gridH = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipsY;
    const float cellW = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipWidth;
    const float cellH = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipHeight;

    const float halfW = ps2_fmul(ps2_fmul(cellW, static_cast<float>(gridW)), 0.5f);
    const float halfH = ps2_fmul(ps2_fmul(cellH, static_cast<float>(gridH)), 0.5f);
    const float offX = ps2_fsub(halfW, position[0]);
    const float offZ = ps2_fadd(position[2], halfH);
    const int32_t gx = ps2_cvt_w_s(ps2_div(offX, cellW));
    const int32_t gz = ps2_cvt_w_s(ps2_div(offZ, cellH));
    if (gx < 0 || gz < 0 || !(gx < gridW) || !(gz < gridH)) {
        return 0;
    }

    const int32_t subDivX = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipDivX;
    const int32_t subDivZ = reinterpret_cast<const ::gamecore::StageManagerStateRec*>(st)->chipDivZ;
    const float subH = ps2_div(cellH, static_cast<float>(subDivZ));
    const float subW = ps2_div(cellW, static_cast<float>(subDivX));
    const float inZ = ps2_fsub(offZ, ps2_fmul(static_cast<float>(gz), cellH));
    const float inX = ps2_fsub(offX, ps2_fmul(static_cast<float>(gx), cellW));
    const int32_t subIndex = ps2_cvt_w_s(ps2_div(inZ, subH)) * subDivX + ps2_cvt_w_s(ps2_div(inX, subW));

    // 0x40127F3C: sect-5 +0xEF4, the flag segmentVariationSwapTask raises during a variation swap.
    if (segmentVariationSwapBusy() != 0) {
        return 1;
    }

    uint32_t* const cell =
        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(g_stageLayoutData) + (gz * gridW + gx) * 0x9C +
                                    offsetof(::manager::WorldLayout, seamlessLayoutRefs));
    uint32_t areaU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cell));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            areaU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    void* const area = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(areaU));
    if (areaU == 0) {
        return 0;
    }
    const uint32_t flags =
        reinterpret_cast<const ::gamecore::SeamlessLayout*>(static_cast<std::uintptr_t>(areaU) + subIndex * 0x3c)
            ->flags;
    return ((((flags >> 2) & 1u) | (flags & 2u)) != 0) ? 1u : 0u;
}

inline void stageLoadCoroutine(int32_t stageDataId, int32_t segVariation);  // stage/stage_manager_lifecycle.h

// Exact port of SetupStageManager (RETAIL GAMECORE 0x4012C3F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401289A8 -- variation 0 (preview -1)
// UPGRADED: mods -- SetupStageManager is hookable
inline void SetupStageManager(int32_t stageId) {
    AOM_MOD_HOOK(SetupStageManager, stageId);
    ::gamecore::stageLoadCoroutine(stageId, 0);
}

// Exact port of SetupStageManagerWithVariationId (PREVIEW GAMECORE 0x401289C0)
// UPGRADED: mods -- SetupStageManagerWithVariationId is hookable
inline void SetupStageManagerWithVariationId(int32_t stageId, int32_t variationId) {
    AOM_MOD_HOOK(SetupStageManagerWithVariationId, stageId, variationId);
    ::gamecore::stageLoadCoroutine(stageId, variationId);  // 401289cc j 0x401282f8
}

// Exact port of SetStageManagerAreaPreload (PREVIEW GAMECORE 0x40128C40)
// UPGRADED: mods -- SetStageManagerAreaPreload is hookable
inline void SetStageManagerAreaPreload(int32_t areaIdx) {
    AOM_MOD_HOOK(SetStageManagerAreaPreload, areaIdx);
    PauseCamFinalizer(1);

    const StageLayoutInfo* info = reinterpret_cast<const StageLayoutInfo*>(static_cast<uintptr_t>(g_stageManagerState));
    // UNRECOVERABLE: the CONTENT of PS2 page 0 is not decidable from the disassembly.  EE
    // [0,0x10000) is Sony's EE kernel; it is in none of the three XFF images, and the boot ELF
    // (SCPS_150.97) has no PT_LOAD below 0x100000 -- its two loads are vaddr 0x100000 and
    // 0x131C00.  So *(0x14), *(0x18), *(0x34), *(0x38) are unknowable.
    // The binary DOES decide one bit of it: the divide at 40128C80/8C is `div s0,v0` guarded by
    // `beql v0,zero ; break` (code 7).  A console that boots never takes that trap, so the word
    // at 0x34 is NOT zero -- and zero is exactly what a fresh host shadow page reads.
    // CHOICE (labelled as a choice): the low-RAM shadow's word at 0x34 is seeded to 1 in
    // kernel/memory/ps2_memory.cpp reserve(); the other three stay 0, because zero is only
    // proven-wrong for the divisor.  Tie-breaker: seed ONLY where the binary excludes zero.
    // The choice is UNOBSERVABLE in the result at this call site: areaIdx is 0, so quotient and
    // remainder are 0 for ANY non-zero divisor, and with cellW = cellH = 0 both world terms
    // collapse to 0 -- pos is exactly (0,0,0,1) whatever value is chosen.
    //
    // LOW-RAM SEAM: same spelling as isysDumpSubThreadStatus (kernel/thread/thread_backend.h:1889)
    // and as this function's own caller (st_opflow.h's 0x49F0/0x49F4).  Only the ADDRESS is
    // translated; no branch is added and no load is skipped.
    const StageLayoutInfo* infoRd = ::kernel::ps2mem::ps2ptr<const StageLayoutInfo>(reinterpret_cast<uintptr_t>(info));
    int32_t areasPerRow = infoRd->areasPerRow;  // 40128c70 lw v0,52(v1)
    int32_t cellZi = areaIdx / areasPerRow;     // 40128ca8 mflo s0  (quotient)
    int32_t cellXi = areaIdx % areasPerRow;     // 40128ca4 mfhi a2  (remainder)

    float halfApr = static_cast<float>(areasPerRow) * 0.5f;
    float cellW = infoRd->cellW;
    float halfCellW = cellW * 0.5f;

    float halfRows = static_cast<float>(infoRd->totalRows) * 0.5f;
    float cellH = infoRd->cellH;
    float halfCellH = cellH * 0.5f;

    float worldX = -(((static_cast<float>(cellXi) - halfApr) * cellW) + halfCellW);
    float worldZ = (((static_cast<float>(cellZi) - halfRows) * cellH) + halfCellH);

    float pos[4] = {worldX, 0.0f, worldZ, 1.0f};
    SetCamFinalizerGeometry(pos, ::ZUnitVector);  // 40128cf4
}

// Exact port of SetStageManagerAreaPreloadWithAreaOffset (PREVIEW GAMECORE 0x40128D10)
// UPGRADED: mods -- SetStageManagerAreaPreloadWithAreaOffset is hookable
inline void SetStageManagerAreaPreloadWithAreaOffset(int32_t areaIdx, const float* offset) {
    AOM_MOD_HOOK(SetStageManagerAreaPreloadWithAreaOffset, areaIdx, offset);
    PauseCamFinalizer(1);

    const StageLayoutInfo* info = reinterpret_cast<const StageLayoutInfo*>(static_cast<uintptr_t>(g_stageManagerState));
    const StageLayoutInfo* infoRd = ::kernel::ps2mem::ps2ptr<const StageLayoutInfo>(reinterpret_cast<uintptr_t>(info));
    // Note: original PS2 div traps via `beql v0,zero ; break` when areasPerRow==0;
    // we leave it as a divide that will fault to mirror that behavior.
    int32_t areasPerRow = infoRd->areasPerRow;  // 40128d40 lw v0,52(v1)
    int32_t cellZi = areaIdx / areasPerRow;     // 40128d74 mflo s0  (quotient)
    int32_t cellXi = areaIdx % areasPerRow;     // 40128d70 mfhi a0  (remainder)

    float halfApr = static_cast<float>(areasPerRow) * 0.5f;
    float cellW = infoRd->cellW;
    float halfCellW = cellW * 0.5f;

    float halfRows = static_cast<float>(infoRd->totalRows) * 0.5f;
    float cellH = infoRd->cellH;
    float halfCellH = cellH * 0.5f;

    float worldX = -(((static_cast<float>(cellXi) - halfApr) * cellW) + halfCellW);
    float worldZ = (((static_cast<float>(cellZi) - halfRows) * cellH) + halfCellH);

    // vadd.xyz vf5,vf5,vf6 — apply external offset to x/y/z, keep w=1.0
    float pos[4] = {worldX + offset[0], 0.0f + offset[1], worldZ + offset[2], 1.0f};
    gamecore::SetCamFinalizerGeometry(pos, ::ZUnitVector);  // 40128ddc
}

// stagemanager_getSegmentVariation -- PREVIEW 0x401295B0 (retail 0x4012D0C8).  NO BODY HERE; the

// Exact port of addStageSlotRefByIndex (RETAIL GAMECORE 0x4012D428)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129820 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- addStageSlotRefByIndex is hookable
inline void addStageSlotRefByIndex(uint64_t stage_index) {
    AOM_MOD_HOOK(addStageSlotRefByIndex, stage_index);
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(
        0x10, 0x10);  // the 0(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(statusCell);

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount + 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 1) {
        return;
    }

    sheetMgrLoadSegmentIndex(0, static_cast<int>(stage_index), status);
    ::manager::sheetMgrNopSegmentIndex(0);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }

    if (status[0] != 0xdeb0) {
        initstage(::kernel::rootPtn, stage_index, 0xffffffffffffffffULL, 0xffffffffffffffffULL, 1, 0);
    }
}

// Exact port of releaseStageSlotRefByIndex (RETAIL GAMECORE 0x4012D530)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129938 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- releaseStageSlotRefByIndex is hookable
inline void releaseStageSlotRefByIndex(uint64_t stage_index) {
    AOM_MOD_HOOK(releaseStageSlotRefByIndex, stage_index);
    static std::uintptr_t s_status =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(s_status);

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount - 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 0) {
        return;
    }

    sheetMgrUnloadSegmentIndex(0, static_cast<int>(stage_index), status);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }
}

// Exact port of addStageSlotRefPacked (RETAIL GAMECORE 0x4012D5F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129A00 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- addStageSlotRefPacked is hookable
inline void addStageSlotRefPacked(int32_t packed) {
    AOM_MOD_HOOK(addStageSlotRefPacked, packed);
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(
        0x10, 0x10);  // the 0(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(statusCell);

    const uint32_t stage_index =
        static_cast<uint32_t>((packed >> ::gamecore::kStageSegStageShift) & ::gamecore::kStageSegStageMask);
    const uint32_t area_hi =
        static_cast<uint32_t>((packed >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask);
    const int32_t area_low = (packed << 27) >> 27;

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount + 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 1) {
        return;
    }

    sheetMgrLoadSegmentIndex(0, static_cast<int>(stage_index), status);
    ::manager::sheetMgrNopSegmentIndex(0);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }

    if (status[0] != 0xdeb0) {
        initstage(::kernel::rootPtn, stage_index, area_hi, static_cast<uint64_t>(area_low), 1, 0);
    }
}

// Exact port of releaseStageSlotRefPacked (RETAIL GAMECORE 0x4012D720)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129B38 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- releaseStageSlotRefPacked is hookable
inline void releaseStageSlotRefPacked(int32_t packed) {
    AOM_MOD_HOOK(releaseStageSlotRefPacked, packed);
    static std::uintptr_t s_status =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(s_status);

    const uint32_t stage_index =
        static_cast<uint32_t>((packed >> ::gamecore::kStageSegStageShift) & ::gamecore::kStageSegStageMask);

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount - 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 0) {
        return;
    }

    sheetMgrUnloadSegmentIndex(0, static_cast<int>(stage_index), status);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }
}

// Exact port of setupEntityStageStreaming (PREVIEW GAMECORE 0x40129CA8), unnamed FUN_40129ca8
// Name invented: not in the binary
// UPGRADED: mods -- setupEntityStageStreaming is hookable
inline void setupEntityStageStreaming(int32_t segment) {
    AOM_MOD_HOOK(setupEntityStageStreaming, segment);
    ::unloadStageSegments3Slot(static_cast<uint32_t>(segment));  // 0x40129CB4
    ::unloadStageSegments(static_cast<uint32_t>(segment));       // 0x40129CBC
    // a0 = 0x40123560 handleStageUnload; a2 = *(gcGlobalVar+0x304), a `lw` at 0x40129CD0.
    uint64_t unloadObj = createScriptObj(static_cast<uint32_t>(::kernel::name_registry::handleOf(
                                             ::kernel::name_registry::fn::gamecore::handleStageUnload)),
                                         static_cast<uint32_t>(segment), gcGlobal()->rootPtn, 0x1000, 0, 1,
                                         static_cast<uintptr_t>(0), 0);  // 0x40129CE8
    isysAddGroupWithLinkParam(unloadObj, static_cast<int>(cell::gamecore::stageStreamGroup), 0,
                              0);                                // 0x40129D00, .bss+0x4B20
    ::unloadStageSegments2Slot(static_cast<uint32_t>(segment));  // 0x40129D14 tail j
}

// Exact port of addStageSlotRefSplit (RETAIL GAMECORE 0x4012D908)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129D20 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- addStageSlotRefSplit is hookable
inline void addStageSlotRefSplit(int32_t packed) {
    AOM_MOD_HOOK(addStageSlotRefSplit, packed);
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(
        0x10, 0x10);  // the 0(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(statusCell);

    const int32_t stage_index = packed >> 16;
    const uint32_t low_arg = static_cast<uint32_t>(packed) & 0xffffu;

    uint32_t* sd = gcGetStageData(stage_index);
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount + 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 1) {
        return;
    }

    sheetMgrLoadSegmentIndex(0, static_cast<int>(stage_index), status);
    ::manager::sheetMgrNopSegmentIndex(0);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }

    if (status[0] != 0xdeb0) {
        initstage(::kernel::rootPtn, static_cast<uint64_t>(static_cast<int64_t>(stage_index)), low_arg,
                  0xffffffffffffffffULL, 1, 0);
    }
}

// Exact port of releaseStageSlotRefFinal (RETAIL GAMECORE 0x4012DA18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40129E40 -- no +0x12 loaded flag; the sheet manager's skip info holds it
// UPGRADED: mods -- releaseStageSlotRefFinal is hookable
inline void releaseStageSlotRefFinal(uint64_t stage_index) {
    AOM_MOD_HOOK(releaseStageSlotRefFinal, stage_index);
    static std::uintptr_t s_status =
        ::kernel::ps2mem::createPartition(0x10, 0x10);  // low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(s_status);

    uint32_t* sd = gcGetStageData(static_cast<int>(stage_index));
    uint8_t* slot = (sd != nullptr) ? reinterpret_cast<uint8_t*>(sd)
                                    : reinterpret_cast<uint8_t*>(::kernel::ps2mem::ps2lowp<uint8_t>(0x00000000u));

    uint16_t ref_count = static_cast<uint16_t>(reinterpret_cast<::gamecore::StageData*>(slot)->refCount - 1);
    reinterpret_cast<::gamecore::StageData*>(slot)->refCount = ref_count;
    if (ref_count != 0) {
        return;
    }

    sheetMgrUnloadSegmentIndex(0, static_cast<int>(stage_index), status);
    while (static_cast<uint32_t>(status[0] - 0xdeaf) > 1) {
        scrRun();
    }
}
}  // namespace gamecore
