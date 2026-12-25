#pragma once
#include "seamless_stage_env_struct.h"
#include "stage_decls.h"
#include "../player/player_start.h"  // player_start_re::resolveImport / rd32, kernel::ps2mem
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "seamless_common_layout_struct.h"
#include "slow_obj_def_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "stage_layout_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeLeave(std::uint32_t matBlock);
}

namespace gamecore {

// unloadObj (GAMECORE 0x40119868) -- gamecore/stage/stage_layout_geometry_pointer.h.
void unloadObj(int objHandle);

// Exact port of DeleteLoadAreaGroupData (PREVIEW GAMECORE 0x40121228):
// UPGRADED: mods -- DeleteLoadAreaGroupData is hookable
//   Removes groupDataAddr from the global LoadAreaGroupData linked list and calls
//   KERNEL iosFree to cleanup/free the node.
//   MIPS: walks singly-linked list (next at +0x20), unlinks, then jal/j to cleanup.
inline void DeleteLoadAreaGroupData(std::uint32_t groupDataAddr) {
    AOM_MOD_HOOK(DeleteLoadAreaGroupData, groupDataAddr);
    LoadAreaGroupData* const target = ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(groupDataAddr);

    if (g_loadAreaGroupDataHead == groupDataAddr) {  // 0x40121240 bne v1,a1
        g_loadAreaGroupDataHead = target->next;      // 0x40121248 lw v0,32(a1)
        ::kernel::iosFree(target);                   // 0x40121250 j iosFree
        return;
    }

    std::uint32_t current = g_loadAreaGroupDataHead;
    while (current != 0) {  // 0x40121258 beq v1,zero
        LoadAreaGroupData* const cur = ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(current);
        if (cur->next == groupDataAddr) {  // 0x40121260 lw v0,32(v1) / 0x40121274 bnel
            cur->next = target->next;      // 0x4012127C lw v0,32(a1) / 0x40121288 sw
            ::kernel::iosFree(target);
            return;
        }
        current = cur->next;
    }
}

// Exact port of DeleteNoUseLoadAreaGroupData (PREVIEW GAMECORE 0x4011FA90)
// UPGRADED: mods -- DeleteNoUseLoadAreaGroupData is hookable
//   Grid block 0x402097E8 (lui 0x4021 / addiu -26648): +0x08 is a PS2 POINTER to the 0x18-byte
//   cells, +0x48 width, +0x4C height.  The list head is the separate cell 0x402097B8.
inline void DeleteNoUseLoadAreaGroupData(std::uint32_t node) {
    AOM_MOD_HOOK(DeleteNoUseLoadAreaGroupData, node);
    using ::kernel::ps2mem::ps2ptr;

    const std::int32_t height = seamlessStageEnv()->chipGridHeight;
    const std::int32_t width = seamlessStageEnv()->chipGridWidth;
    for (std::int32_t y = 0; y < height; ++y) {
        for (std::int32_t x = 0; x < width; ++x) {
            // 0x4011FAD8..0x4011FB10: out-of-range -> -1; the cell's node is `lw v1,8(t0)` / `lw 16(v0)`.
            const std::int32_t w = seamlessStageEnv()->chipGridWidth;
            const std::int32_t idx =
                (x < 0 || x >= w || y < 0 || y >= seamlessStageEnv()->chipGridHeight) ? -1 : y * w + x;
            const std::uint32_t tagged = static_cast<std::uint32_t>(
                ps2ptr<SeamlessStageChip>(seamlessStageEnv()->stageChipParam + static_cast<std::uint32_t>(idx) * 0x18u)
                    ->areaGroup);
            const std::int32_t tag = (tagged != 0) ? ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(tagged)->tileType : 0;
            if (tag != 5)
                continue;  // 0x4011FB38 bnel a0,t3
            // 0x4011FB40..0x4011FB74: the same lookup again.
            const std::int32_t w2 = seamlessStageEnv()->chipGridWidth;
            const std::int32_t idx2 =
                (x < 0 || x >= w2 || y < 0 || y >= seamlessStageEnv()->chipGridHeight) ? -1 : y * w2 + x;
            if (static_cast<std::uint32_t>(ps2ptr<SeamlessStageChip>(seamlessStageEnv()->stageChipParam +
                                                                     static_cast<std::uint32_t>(idx2) * 0x18u)
                                               ->areaGroup) == node)
                return;  // 0x4011FB90 beq v1,a3
        }
    }

    LoadAreaGroupData* const target = ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(node);
    if (g_loadAreaGroupDataHead == node) {       // 0x4011FBC0 bne v1,a3
        g_loadAreaGroupDataHead = target->next;  // 0x4011FBD0 sw (jal delay)
        ::kernel::iosFree(target);               // 0x4011FBCC jal iosFree
        return;
    }
    std::uint32_t current = g_loadAreaGroupDataHead;
    while (current != 0) {  // 0x4011FBE0 beq v1,zero
        LoadAreaGroupData* const cur = ::kernel::ps2mem::ps2ptr<LoadAreaGroupData>(current);
        if (cur->next == node) {       // 0x4011FBFC bnel v0,a3
            cur->next = target->next;  // 0x4011FC10 sw (jal delay)
            ::kernel::iosFree(target);
            return;
        }
        current = cur->next;
    }
}

// Exact port of deleteStageLayout (PREVIEW GAMECORE 0x40129658):
// UPGRADED: mods -- deleteStageLayout is hookable
//   return;
// Empty destructor/cleanup function (no-op).
inline void deleteStageLayout(void) {
    AOM_MOD_HOOK(deleteStageLayout);
    return;
}

// Exact port of deleteSlowObject (PREVIEW GAMECORE 0x40121D28):
// UPGRADED: lod_crossfade -- a far stand-in it deletes while drawn dithers out
// UPGRADED: mods -- deleteSlowObject is hookable
// The _SlowObjDef class delete word: for each 12-byte entry, delete the member of the slow group
// 0x40214408 (0x40121E14, .bss +0x4A08, the group initSlowObject fills) whose model is the entry's.
// The page-0 reads of an unresolved first link (0x40121DC8 / 0x40121E20) go through ps2ptr.
inline void deleteSlowObject(int sheetAddr) {
    AOM_MOD_HOOK(deleteSlowObject, sheetAddr);
    int remaining = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))->count);  // Count
    int slowDef =
        static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))
                             ->dataAdrs);  // Array pointer

    if (remaining <= 0) {
        return;
    }

    do {
        // Resolve first reference (object descriptor)
        uint32_t objRefWord = ::kernel::ps2mem::ps2ptr<SlowObjDef>(static_cast<uint32_t>(slowDef))->objRef.word;
        uint32_t objRelOffset = objRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
        int objSheet = 0;

        if (objRelOffset != 0) {
            objSheet = *::kernel::ps2mem::ps2ptr<int>((slowDef + static_cast<int>(offsetof(SlowObjDef, objRef))) -
                                                      objRelOffset);
        }

        int layoutDef;
        if (objSheet != 0 && objSheet != DldSysUndefSymbol) {
            layoutDef = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(objSheet))->dataAdrs +
                (objRefWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(objSheet))
                        ->type->recordSize);
        } else {
            layoutDef = 0;
        }

        // Resolve second reference (nested object)
        uint32_t modelRefWord =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjDef>(static_cast<uint32_t>(layoutDef))->modelRef;
        uint32_t modelRelOffset = modelRefWord & ::kernel::ps2mem::kBackRefOffsetMask;

        int modelSheet;
        if (modelRelOffset != 0) {
            modelSheet = *::kernel::ps2mem::ps2ptr<int>(
                (layoutDef + static_cast<int>(offsetof(::manager::LayoutObjDef, modelRef))) - modelRelOffset);
        } else {
            modelSheet = 0;
        }

        int modelRecord;
        if (modelSheet != 0 && modelSheet != DldSysUndefSymbol) {
            modelRecord = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(modelSheet))->dataAdrs +
                (modelRefWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(modelSheet))
                        ->type->recordSize);
        } else {
            modelRecord = 0;
        }

        // Get object data pointer at +0x08
        int modelResource = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(modelRecord))->resource);

        // Iterate through object group to find matching object
        int32_t groupObj = ::kernel::isysGroupForFirst(cell::gamecore::slowObjectGroup);
        int lastObj = 0;

        while (groupObj != 0) {
            lastObj = groupObj;
            // 0x40121e48 R_MIPS_26 sym.sect=0 name='GetLayoutClass' -> MANAGER 0x4026F1A0.
            ::manager::LayoutClass* layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastObj)));

            // Check if object data matches
            if (modelResource == static_cast<int>(layout->dispBlock->model.addr)) {
                if (::kernel::platform::lodCrossfadeOn())
                    ::kernel::platform::lodXfadeLeave(layout->dispBlock.addr);
                ::kernel::isysRequestDeleteObj(lastObj);
                break;
            }

            groupObj = ::kernel::isysGroupForNext(groupObj);
        }

        // Exit group iteration
        if (lastObj != 0) {
            ::kernel::isysGroupForExit(lastObj);
        }

        remaining--;
        slowDef += 0xc;
    } while (remaining != 0);
}

// Exact port of deleteGameObject (PREVIEW GAMECORE 0x40129740):
// UPGRADED: mods -- deleteGameObject is hookable
// Iterates through game object list and unloads objects.
// Each game object entry is 0x14 bytes. Resolves object references,
// unloads objects, and clears game object address mappings.
inline void deleteGameObject(int sheetAddr) {
    AOM_MOD_HOOK(deleteGameObject, sheetAddr);
    int remaining = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))->count);  // Count
    int gameObjAddr =
        static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))
                             ->dataAdrs);  // Array pointer

    if (remaining <= 0) {
        return;
    }

    do {
        // Resolve object reference from packed uint32 at +0x10
        uint32_t statRefWord =
            ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<uint32_t>(gameObjAddr))->gobjStatRef.word;
        uint32_t relOffset = statRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
        int statSheet = 0;

        if (relOffset != 0) {
            statSheet = *::kernel::ps2mem::ps2ptr<int>(
                (gameObjAddr + static_cast<int>(offsetof(GameObject, gobjStatRef))) - relOffset);
        }

        int statRecord;
        if (statSheet != 0 && statSheet != DldSysUndefSymbol) {
            statRecord = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheet))->dataAdrs +
                (statRefWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(statSheet))
                        ->type->recordSize);
        } else {
            statRecord = 0;
        }

        // Unload object if loaded flag is set at +0x08
        GameObject* const gobj = ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<uint32_t>(gameObjAddr));
        if (static_cast<int>(gobj->loadedObj) != 0) {
            ::gamecore::unloadObj(static_cast<int>(gobj->loadedObj));
            gobj->loadedObj = 0;
        }

        // Clear game object address mapping
        if (statRecord != 0) {
            gStatSetGObjAdrs(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(statRecord)), nullptr);
        }

        remaining--;
        gameObjAddr += 0x14;
    } while (remaining != 0);
}

// Exact port of stagemanager_unloadstageByStrptr (PREVIEW GAMECORE 0x40129450):
// UPGRADED: mods -- stagemanager_unloadstageByStrptr is hookable
inline void stagemanager_unloadstageByStrptr(const uint32_t* stageStrPtr) {
    AOM_MOD_HOOK(stagemanager_unloadstageByStrptr, stageStrPtr);
    uint32_t stageDataU = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageStrPtr));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            stageDataU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    void* const stageData = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(stageDataU));

    int32_t stageIndex = -1;
    if (stageDataU != 0) {
        // 0x401294B8..D8: base = &SH_StageDataDEFAULT unless it equals DldSysUndefSymbol (movz),
        // then *(base+0x10) is the 20-byte record array.  No null test on either.
        const uint32_t sh = ::kernel::xff_import::resolveImport("SH_StageDataDEFAULT");
        const uint32_t base = (static_cast<uint32_t>(DldSysUndefSymbol) ^ sh) == 0 ? 0u : sh;
        const uint32_t arrayBase = base != 0 ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs : 0u;
        // `mult a1,v1,v0` at 0x401294F0 keeps LO: 0xCCCCCCCD is the inverse of 5 mod 2^32.
        int32_t offset =
            static_cast<int32_t>(static_cast<uint32_t>(static_cast<std::uintptr_t>(stageDataU)) - arrayBase);
        int32_t wordOffset = offset >> 2;
        stageIndex = static_cast<int32_t>(static_cast<uint32_t>(wordOffset) * 0xcccccccdu);
    }

    createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::releaseStageSlotRefFinal),
                    stageIndex, gcGlobal()->rootPtn, 0x1000, 0, 1, 0, 0);
}

// Exact port of stagemanager_unloadstageByStrptr_nowait_norefcount (RETAIL GAMECORE 0x4012D180)
// (GAMECORE **RETAIL** 0x4012D180) — all 49 instructions (0x4012D180..0x4012D240, plus the
// UPGRADED: mods -- stagemanager_unloadstageByStrptr_nowait_norefcount is hookable
inline void stagemanager_unloadstageByStrptr_nowait_norefcount(const uint32_t* stageStrPtr) {
    AOM_MOD_HOOK(stagemanager_unloadstageByStrptr_nowait_norefcount, stageStrPtr);
    // 4012d190..4012d1a8: resolve the packed stage reference.
    const uint32_t packed = *stageStrPtr;                                // 4012d190
    const uint32_t off = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 4012d194

    int32_t base = 0;                                                                        // 4012d1a8
    if (off != 0) {                                                                          // 4012d198
        base = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(stageStrPtr) - off);  // 4012d19c/a4
    }

    // 4012d1ac..4012d1e0: base == 0 or base == the unresolved-import sentinel -> no stage data.
    int32_t stageData = 0;                         // 4012d1e0
    if (base != 0 && base != DldSysUndefSymbol) {  // 4012d1ac/b8
        const uintptr_t b = static_cast<uintptr_t>(static_cast<uint32_t>(base));
        const uint32_t idx =
            (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 4012d1bc/c4
        const int32_t recs = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(b)->type.addr);  // 4012d1c0
        const int32_t stride = static_cast<int32_t>(                                                        // 4012d1cc
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(recs))->recordSize);
        stageData = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(b)->dataAdrs)  // 4012d1c8
                    + static_cast<int32_t>(idx * static_cast<uint32_t>(stride));                 // 4012d1d0/d8
    }

    extern uint32_t* g_stageDataBase;
    const int32_t sheetDesc = static_cast<int32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));

    int32_t segIndex = -1;  // 4012d228
    if (stageData != 0) {   // 4012d1e4
        // 4012d1f8/fc: unresolved-import null-decode on the LOCAL copy only.
        const int32_t decoded = (sheetDesc == DldSysUndefSymbol) ? 0 : sheetDesc;
        int32_t arrayBase = 0;  // 4012d208
        if (decoded != 0) {     // 4012d204
            arrayBase = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(decoded))->dataAdrs);  // 4012d20c
        }
        const int32_t delta = stageData - arrayBase;  // 4012d210
        segIndex = static_cast<int32_t>(              // 4012d218/24
            static_cast<uint32_t>(delta >> 2) * 0xcccccccdu);
    }

    extern void sheetMgrUnloadSegmentIndex(int, int, int*);                      // 0x402D7BE0 (gamecore_forwarders.h)
    sheetMgrUnloadSegmentIndex(sheetDesc, static_cast<int>(segIndex), nullptr);  // 4012d238 (a2 = 0)
}

// Forward declarations for stagemanager_* functions defined in stage_manager.h
// (included at the bottom of this file via transitional wrapper).
// Declared as extern to allow use before definition (definitions come via #include below).
extern int stagemanager_getStageNumberWithStageDataStrptr(const uint32_t* stageStrPtr);
extern void stagemanager_loadstagecore(uint64_t param1, uint64_t param2, uint64_t param3, uint64_t param4);
extern void stagemanager_unloadstagecore(uint64_t param);
extern void stagemanager_unloadstage(uint64_t param);

// Exact port of loadStageAndUnloadPrevious (PREVIEW GAMECORE 0x40111A10)
// Name invented: not in the binary
// UPGRADED: mods -- loadStageAndUnloadPrevious is hookable
//   Resolves a stage string pointer from the packed ref in SeamlessCommonLayout_player,
//   loads stage core for stageIndex, unloads the previous stage, and records it.
inline void loadStageAndUnloadPrevious(int32_t stageIndex) {
    AOM_MOD_HOOK(loadStageAndUnloadPrevious, stageIndex);
    const uint32_t stageWorkAddr =
        player_start_re::rd32(player_start_re::resolveImport("SeamlessCommonLayout_player"));  // 40111a28
    uint32_t* stageWork = ::kernel::ps2mem::ps2ptr<uint32_t>(stageWorkAddr);
    uint32_t packed = *stageWork;  // 40111a40
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;

    int32_t resolved = 0;
    if (offset != 0) {
        resolved = *reinterpret_cast<int32_t*>(reinterpret_cast<intptr_t>(stageWork) - offset);
    }

    int32_t stageEntry = 0;
    if (resolved != 0 && resolved != DldSysUndefSymbol) {
        int32_t table =
            static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(static_cast<intptr_t>(resolved))->dataAdrs);
        int32_t strideInfo =
            static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(static_cast<intptr_t>(resolved))->type.addr);
        int32_t stride =
            static_cast<int32_t>(reinterpret_cast<::kernel::SheetType*>(static_cast<intptr_t>(strideInfo))->recordSize);
        stageEntry = table + static_cast<int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask) *
                                 stride;
    }

    uint64_t stageNumber = static_cast<uint64_t>(stagemanager_getStageNumberWithStageDataStrptr(
        reinterpret_cast<const uint32_t*>(static_cast<intptr_t>(stageEntry) + stageIndex * 4)));
    stagemanager_loadstagecore(::kernel::rootPtn, stageNumber, 0x2d, 1);
    stagemanager_unloadstagecore(static_cast<uint64_t>(stageWork[1]));
    stageWork[1] = static_cast<uint32_t>(stageNumber);
    _gameWorkSet(7, stageIndex);  // 40111ad4
}

// Seamless Common Layout entry structure (0xc bytes per entry)
struct SeamlessLayoutEntry {
    int32_t field_0;           // +0x00 - value written by callback
    int32_t field_4;           // +0x04 - value set from callback result
    void* (*callback)(void*);  // +0x08 - function pointer
};

// Exact port of deleteSeamlessCommonLayout (PREVIEW GAMECORE 0x40111908)
// UPGRADED: mods -- deleteSeamlessCommonLayout is hookable
inline void deleteSeamlessCommonLayout(int sheetAddr) {
    AOM_MOD_HOOK(deleteSeamlessCommonLayout, sheetAddr);
    int count =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetAddr))->count);
    int entryPtr = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheetAddr))->dataAdrs);

    while (--count != -1) {
        int stageId = ::kernel::ps2mem::ps2ptr<SeamlessCommonLayout>(static_cast<std::uint32_t>(entryPtr))->stageNumber;
        if (stageId >= 0) {
            stagemanager_unloadstage(static_cast<uint64_t>(stageId));
            ::kernel::ps2mem::ps2ptr<SeamlessCommonLayout>(static_cast<std::uint32_t>(entryPtr))->stageNumber = -1;
        }
        entryPtr += 0x0c;
    }
}
}  // namespace gamecore
