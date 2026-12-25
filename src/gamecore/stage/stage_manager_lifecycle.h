#pragma once
#include "seamless_layout_struct.h"
#include "stage_manager_array_decls.h"
#include "stage_layout_info_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

inline void stageUnloadSegmentLists(void);  // (global namespace)

namespace gamecore {

// Exact port of CheckStageManagerLoadArea (RETAIL GAMECORE 0x4012C420)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401289D8 -- the chip record is 0x9C bytes
// UPGRADED: mods -- CheckStageManagerLoadArea is hookable
// Returns load status bits: bit 0 = loaded, bit 1 = loading/requested
inline uint32_t CheckStageManagerLoadArea(int areaX, int areaZ, int layoutIndex) {
    AOM_MOD_HOOK(CheckStageManagerLoadArea, areaX, areaZ, layoutIndex);
    // 0x401289E0 / 0x401289F0: lw -25388 / -25384 off 0x40210000 = 0x40209CD4 / 0x40209CD8.
    if (g_stageManagerState == 0u) {
        return 0;
    }
    if (g_stageLayoutData == 0u) {
        return 0;
    }

    using ::kernel::ps2mem::ps2ptr;
    const int gridStride =
        ps2ptr<StageLayoutInfo>(static_cast<uint32_t>(g_stageManagerState))->areasPerRow;  // 401289fc
    const uint32_t entryRef =
        static_cast<uint32_t>((areaZ * gridStride + areaX) * 0x9C) + static_cast<uint32_t>(g_stageLayoutData) + 8u;
    uint32_t dataAddr = 0;
    {
        const uint32_t ref = entryRef;  // 40128a28
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            dataAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (dataAddr == 0) {
        return 0;  // 40128a7c
    }

    const uint32_t statusFlags =
        ps2ptr<SeamlessLayout>(static_cast<uint32_t>(layoutIndex * 0x3c) + dataAddr)->flags;  // 40128a94

    // Return bits: (statusFlags >> 2 & 1) | (statusFlags & 2)
    return (statusFlags >> 2 & 1) | (statusFlags & 2);
}

// Forward declarations (real definitions elsewhere in the TU):
void ResetCamFinalizer();  // camera/cameraman_manager.h (GAMECORE 0x40110050)
void scrRun();             // script/scr_condition.h (NICO script-VM cooperative yield)
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* t2);  // boot/gamecore_boot.h

// Exact port of stageLoadCoroutine (RETAIL GAMECORE 0x4012BE50), unnamed FUN_4012be50
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401282F8 -- unloads the current stage for every request, stores the variation as given (no -1 case)
// UPGRADED: mods -- stageLoadCoroutine is hookable
inline void stageLoadCoroutine(int32_t stageDataId, int32_t segVariation) {
    AOM_MOD_HOOK(stageLoadCoroutine, stageDataId, segVariation);
    int32_t* const GC = &segmentStreamReady();                            // +0xfc8 started-flag
    int32_t* const GD = reinterpret_cast<int32_t*>(&segmentVariation());  // +0xfcc
    int32_t* const GE = &segmentVariationSwapBusy();                      // +0xfd0
    int32_t* const GF = &segmentVariationRequest();                       // +0xfd4

    *GC = 0;  // 4012be84, the delay slot of the jal below
    ResetCamFinalizer();

    if (g_stageManagerState != 0u) {
        ::stageUnloadSegmentLists();  // 4012be94
    }
    g_stageManagerState = 0u;
    g_stageLayoutData = 0u;  // 4012bea8, the delay slot of the bltz

    if (stageDataId >= 0) {
        const uint32_t LINK_MASK = ::kernel::ps2mem::kBackRefOffsetMask;
        extern int DldSysUndefSymbol;
        extern uint32_t* g_stageDataBase;  // &SH_StageDataDEFAULT (resolved, or == the marker)
        const uint32_t dldSentinel = static_cast<uint32_t>(DldSysUndefSymbol);

        uint32_t entry = 0;
        {
            const uint32_t sdBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));
            const uint32_t stageTable = (dldSentinel == sdBase) ? 0u : sdBase;  // xor + movz
            if (stageTable != 0u) {
                const uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(stageTable)->dataAdrs;
                entry = tableBase + static_cast<uint32_t>(((stageDataId << 2) + stageDataId) << 2);
            }
        }

        {
            const uint32_t stageRefAddr = entry + 8u;
            const uint32_t linkVal = *::kernel::ps2mem::ps2ptr<uint32_t>(stageRefAddr);
            const uint32_t rel = linkVal & LINK_MASK;
            uint32_t obj = 0;
            if (rel != 0u) {
                obj = *::kernel::ps2mem::ps2ptr<uint32_t>(stageRefAddr - rel);
            }
            g_stageManagerState =
                (obj != 0u && obj != dldSentinel) ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs : 0u;
        }
        if (g_stageManagerState != 0u) {  // 4012bf30
            const uint32_t slot =
                static_cast<uint32_t>(g_stageManagerState) + offsetof(StageLayoutInfo, worldLayoutRef);
            const uint32_t layoutLink = *::kernel::ps2mem::ps2ptr<uint32_t>(slot);
            const uint32_t rel = layoutLink & LINK_MASK;
            const uint32_t obj = (rel != 0) ? *::kernel::ps2mem::ps2ptr<uint32_t>(slot - rel) : 0u;
            g_stageLayoutData =
                (obj != 0 && obj != dldSentinel) ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs : 0u;
        }
    }

    *GD = segVariation;  // 4012bf98
    *GC = 1;
    *GE = 0;
    *GF = segVariation;

    // The status word is kept by the sheet servicer as a 32-bit word, so it lives in the ps2mem arena.
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);
    ::gamecore::scrRun();
    ::manager::sheetMgrAllReqWait(static_cast<int32_t>(s_status));
    while (static_cast<uint32_t>(status - 0xDEAF) >= 2u) {
        ::gamecore::scrRun();
    }
}

// Exact port of CreateStageManager (RETAIL GAMECORE 0x4012C2F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401288A8 -- variation 0 (preview -1), a 0x1800 stack through gcCreateScriptObj
// UPGRADED: mods -- CreateStageManager is hookable
inline int32_t CreateStageManager(int32_t param) {
    AOM_MOD_HOOK(CreateStageManager, param);
    g_stageManagerState = 0u;
    g_stageLayoutData = 0u;

    int32_t* array1 = &::stageNearAreaStore();
    for (int i = 0; i < 5; i++) {
        array1[i] = -1;
    }

    int32_t* array2 = &::stageFarAreaStore();
    for (int i = 0; i < 5; i++) {
        array2[i] = -1;
    }

    int32_t* array3 = &::stageCoveredChipList();
    for (int i = 0; i < 5; i++) {
        array3[i] = -1;
    }

    isysInitGroup(static_cast<int32_t>(cell::gamecore::stageStreamGroup));  // 4012c3a0, a0 in the delay slot

    stageLoadCoroutine(-1, 0);  // 4012c3ac, a1 = 0 in the delay slot

    // t2 = sect 8 +0xE00 (4012c3d4), which gcCreateScriptObj overwrites.
    return gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stageSegmentStreamTask)),
        nullptr, static_cast<int>(::kernel::rootPtn), 0x1800, 0, param,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStagemanager)));
}

// Exact port of FlushStageManager (PREVIEW GAMECORE 0x401295C0)
// UPGRADED: mods -- FlushStageManager is hookable
inline void FlushStageManager(int segVariation) {
    AOM_MOD_HOOK(FlushStageManager, segVariation);
    // 401295cc: s1 = 0x40209CE8 (the GF cell of stageLoadCoroutine above; no named host storage, so
    // the raw cell IS its single storage -- same convention as GC..GF there).
    int32_t* const modeCell = &segmentVariationRequest();
    if (*modeCell != segVariation) {  // 401295d0 lw / 401295e0 beq
        // Create stage manager task
        uint64_t taskHandle = createScriptObj(
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::
                    segmentVariationSwapTask),  // a0: task entry = segmentVariationSwapTask (401295ec/f4, an `addiu`)
            segVariation,                       // a1: 401295e4 daddu a1,s0,zero (the beq's delay slot)
            gcGlobal()->rootPtn,
            // a2: 401295f0 `lw a2,-27900(v0)`
            0x1000,  // a3: 401295f8
            0,       // t0: 401295fc
            1,       // t1: 40129600
            0,       // t2: 40129604
            0        // t3: 4012960c (the jal's delay slot)
        );

        // Initialize task state.  groupId = .bss + 0x4B20 (40129610/18, an `addiu`), not 0.
        isysAddGroupWithLinkParam(taskHandle, static_cast<int32_t>(cell::gamecore::stageStreamGroup), 0, 0);

        *modeCell = segVariation;  // 40129628 sw s0,0(s1)
    }
}
}  // namespace gamecore
