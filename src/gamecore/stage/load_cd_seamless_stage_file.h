#pragma once
#include "seamless_stage_decls.h"
#include "../../manager/model/nmo_model_header_struct.h"

void spawnGridObjectAtPixelCoords(int pixelX, int pixelY);

namespace manager {
inline void sheetWait();
}

namespace gamecore {

// Exact port of loadCdSeamlessStageFile (RETAIL GAMECORE 0x40123960)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40120720 -- the chip allocation retries through a forced collection instead of a NoCheck allocation with an in-place sweep, and the disable count goes through schedAddGabageDisableCnt.
// UPGRADED: mods -- loadCdSeamlessStageFile is hookable
// Data cells, task words and callees are the PREVIEW counterparts (0x402097E8 work, 0x4011C8F0,
// 0x40120600, 0x40209854, 0x402091CC, 0x4020987C/78); the PREVIEW addresses below name them.
//   Loads a CD seamless stage file. Has two main code paths depending on fileHandle parameter:
//   - If fileHandle == 0: directly creates a script object with the loaded stage core
//   - If fileHandle != 0: reads the file via sheet system, creates module object
//
//   100 instructions, extent [0x40120720, 0x40120aa8].
//
//   Args (EABI-derived from read-before-write):
//     a0 (s4): sheet handle cell -- sheetFileRead's a0, which it dereferences (0x40120878)
//     a1 (s8): file handle (nullptr → direct load, non-nullptr → sheet read)
//     a2: stored to sp[0], passed to createScriptObj at 0x40120924 (objHandle or flags)
//     a3 (s3): file size -- the garbage-partition alloc's a0 (0x40120850) and sheetFileRead's
//              byte count a2 (0x40120870)
//     t0 (s1): stage index
//     t1 (s2): file slot
//     t2 (s5): load mode/flags
//
//   Callees (reloc-verified, with ACTUAL namespace/linkage):
//     0x40003848 → iosMallocAlign (sym_idx=3727) — ::kernel::iosMallocAlign
//     0x4007fee8 → createScriptObj (sym_idx=1610) — ::gamecore::createScriptObj (link/bridges/gamecore_to_manager.h)
//     0x4011c840 → spawnGridObjectAtPixelCoords — ::gamecore::spawnGridObjectAtPixelCoords
//     iosMallocInGarbagePtn / vschedSetNextFrameForceGarbage / sheetWait / schedAddGabageDisableCnt
//       (RETAIL 0x40123AAC / 0x40123A98 / 0x40123AA0 / 0x40123B74)
//     0x400d5ee8 → sheetFileRead (sym_idx=30) — ::manager::sheetFileRead
//     0x400094a0 → isysGetXffEntryPointPreRelocation (sym_idx=2982) — ::kernel::
//     0x4001d080 → modelGetWorkSize (sym_idx=1307) — ::manager::modelGetWorkSize(subGeo, matrix)
//     0x40008570 → isysCreateModuleObjExisted (sym_idx=3317) — ::kernel::
//     0x40009ae0 → isysResolveOneModuleObj (sym_idx=4038) — ::kernel::
//     0x40018ad0 → isysAddGroupWithLinkParam (sym_idx=3063) — ::kernel::
//
//   Data (reloc-verified):
//     0x402097e8 → seamless stage work, sect 5 +0x9f8 (not gcGlobalVar, which ends at 0x40209468)
//     0x40032d48 → rootPtn (sym_idx=3468) — KERNEL import
//     0x4011c8f0 → path-A task word (HI16/LO16 at 0x401207f0/0x40120808: 0x40120000 - 0x3710)
//     0x40209304 → gcGlobalVar+0x304 (lw at 0x40120834)
//     0x40209854 → data sect=5 +0xa64 (truetarget 0x401208c4)
//     0x402091cc → gcGlobalVar+0x1cc (truetarget 0x401208dc)
//     0x4020987c → entry list head (sect=5 +0xa8c, truetarget 0x401209d8)
//     0x40209878 → entry count (sect=5 +0xa88, truetarget 0x40120a14)
//
//   CD/streaming logic: ported 1:1. PS2 CD/IOP hardware calls (if any) are bound to backends
//   via existing KERNEL imports, not reimplemented.
inline uint64_t loadCdSeamlessStageFile(uint32_t* sheetHandlePtr,   // a0 → s4
                                        void* fileHandle,           // a1 → s8
                                        uint32_t objHandleOrFlags,  // a2 (stored sp[0])
                                        uint32_t fileSize,          // a3 → s3
                                        int stageIndex,             // t0 → s1
                                        int fileSlot,               // t1 → s2
                                        uint32_t loadMode           // t2 → s5
) {
    AOM_MOD_HOOK(loadCdSeamlessStageFile, sheetHandlePtr, fileHandle, objHandleOrFlags, fileSize, stageIndex, fileSlot,
                 loadMode);
    // Stack vars: sp[0] = objHandleOrFlags, sp[4] = loaded file object
    uint32_t storedParam = objHandleOrFlags;  // afa60000
    void* loadedFile = nullptr;               // afa00004

    // 0x40120768: Branch on fileHandle
    if (fileHandle == nullptr) {
        // === PATH A: Direct load (fileHandle == 0) ===
        // 0x40120770-0x401207b4: Validate stageIndex and fileSlot
        int cellIndex = -1;
        if (stageIndex >= 0) {
            // 0x40120774-0x40120778: Load stage descriptor base
            // lui s3,0x4021; addiu a0,s3,-26648 → reloc truetarget=0x402097e8
            ::gamecore::SeamlessStageEnv* const stageDesc = seamlessStageEnv();
            int32_t maxStages = stageDesc->chipGridWidth;  // lw v1,72(a0)
            if (stageIndex < maxStages) {
                // 0x4012078c: Check fileSlot (branch-likely)
                if (fileSlot >= 0) {
                    int32_t maxSlots = stageDesc->chipGridHeight;  // lw v0,76(a0)
                    int32_t temp = fileSlot * maxStages;           // mult a0,s2,v1
                    if (fileSlot < maxSlots) {
                        cellIndex = temp + stageIndex;  // addu s0,a0,s1
                    }
                }
            }
        }

        // 0x401207b4-0x401207c4: Allocate script object descriptor (16 bytes, align 16)
        // lui a0,0x4003; addiu a0,a0,11592 → rootPtn
        uint32_t* scriptDesc = static_cast<uint32_t*>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 16, 16));

        // 0x401207c8-0x40120804: Fill descriptor
        scriptDesc[2] = 5;          // ac430008: type = 5
        scriptDesc[0] = loadMode;   // ac550000
        scriptDesc[1] = cellIndex;  // ac500004

        // 0x401207d8-0x40120808: Calculate stage data pointer
        // Load stage grid base
        ::gamecore::SeamlessStageEnv* const stageDesc2 = seamlessStageEnv();
        void* gridBase = ::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<int32_t>(stageDesc2->stageChipParam)));
        int32_t offset = ((cellIndex * 2) + cellIndex) * 8;
        int32_t slotOffset = loadMode * 4;
        char* dataPtr = static_cast<char*>(gridBase) + offset + slotOffset;

        // 0x4012080c-0x40120828: Read and modify state flags
        uint32_t* statePtr = reinterpret_cast<uint32_t*>(
            &reinterpret_cast<::gamecore::SeamlessStageChip*>(static_cast<char*>(gridBase) + offset)
                 ->objState[loadMode]);
        uint32_t state = *statePtr;
        state = (state & ~::gamecore::kStageChipStatMask) | 0x4;  // and v0,v0,t2; ori v0,v0,4
        *statePtr = state;

        unsigned int callback =
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::removeGridTileObject);
        unsigned int flags = gcGlobal()->rootPtn;
        __int64 handle = ::gamecore::createScriptObj(
            callback,                                                            // unsigned int base
            static_cast<unsigned int>(reinterpret_cast<uintptr_t>(scriptDesc)),  // unsigned int p1
            flags,                                                               // unsigned int type
            0x1000u,                                                             // unsigned int flags
            0,                                                                   // int priority
            1,                                                                   // int p5
            0ULL,                                                                // unsigned long long parent
            0                                                                    // int p7
        );

        // 0x4012083c: Spawn grid object (global scope, not ::gamecore::)
        ::spawnGridObjectAtPixelCoords(stageIndex, fileSlot);

        // 0x40120844: Return 0
        return 0;
    }

    // === PATH B: Sheet file read (fileHandle != 0) ===
    // RETAIL 0x40123A98..0x40123AB8: retry until the garbage partition has room. With the loop the
    // pending-entry path below is reached only when the module object cannot be created.
    void* mallocBuffer;
    for (;;) {
        mallocBuffer = ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(fileSize), 128);  // 40123aac
        if (mallocBuffer != nullptr)
            break;  // 40123ab8
#if AOM_DEBUG_TOOLS
        if (AOM_DBG_ON(DiagHeap))
            AOM_DBG_LOG("[heap] chip file alloc retry size=%u", static_cast<unsigned>(fileSize));
#endif
        ::kernel::vschedSetNextFrameForceGarbage();  // 40123a98
        ::manager::sheetWait();                      // 40123aa0
    }
    void* sheetFile = mallocBuffer;

    if (sheetFile != nullptr) {
        // 0x4012086c-0x40120880: Read file via sheet system
        ::manager::sheetFileRead(sheetHandlePtr, reinterpret_cast<uint64_t>(sheetFile), static_cast<int32_t>(fileSize));

        // 0x4012087c-0x401208ac: Get XFF entry and create module object
        uint32_t xffEntry = static_cast<uint32_t>(
            ::kernel::isysGetXffEntryPointPreRelocation(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sheetFile))));

        const ::manager::NmoModelHeader* const nmoHdr =
            ::kernel::ps2mem::ps2ptr<const ::manager::NmoModelHeader>(xffEntry);
        int32_t workSize = ::modelGetWorkSize(static_cast<int32_t>(nmoHdr->subGeometryCount),
                                              static_cast<int32_t>(nmoHdr->surfaceCount));

        int32_t moduleObj =
            ::kernel::isysCreateModuleObjExisted(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sheetFile)), workSize,
                                                 static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1, 0);
        sheetFile = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(moduleObj)));

        // 0x401208b0: Check if create succeeded (beql nullifies delay slot)
        if (sheetFile != nullptr) {
            // 0x401208b8-0x401208f0: Resolve module and add to groups
            ::kernel::isysResolveOneModuleObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sheetFile)));

            // Add to group 0x40209854
            ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sheetFile)),
                                                static_cast<int32_t>(cell::gamecore::seamlessStageObjectGroup), 0, 0);

            // Add to group gcGlobalVar+0x1cc = 0x402091cc
            ::kernel::isysAddGroupWithLinkParam(
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(sheetFile)),
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->stageSheetGroup)), 0, 0);
        }

        loadedFile = sheetFile;  // afb00004
    }

    // === PATH C: Final common path (both branches converge) ===
    // 0x401208f4-0x40120a78
    if (loadedFile != nullptr) {
        // 0x40120900-0x40120970: Allocate and fill load entry (28 bytes, align 4)
        uint32_t* loadEntry = static_cast<uint32_t*>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 28, 4));

        // 0x4012090c-0x40120968: Fill entry and create script object
        loadEntry[1] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(fileHandle));  // ac5e0004
        loadEntry[3] = fileSize;                                                             // ac53000c
        loadEntry[2] = storedParam;                                                          // ac440008 (lw a0,0(sp))
        loadEntry[4] = stageIndex;                                                           // ac510010
        loadEntry[5] = fileSlot;                                                             // ac520014
        loadEntry[6] = loadMode;                                                             // ac550018
        loadEntry[0] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(loadedFile));  // ac460000

        ::kernel::schedAddGabageDisableCnt();  // 40123b74

        // Calls ::gamecore::createScriptObj backend (link/bridges/gamecore_to_manager.h). The task word is
        // spawnObjectWithCallback, PREVIEW 0x40120600 (RETAIL 0x40123848).
        unsigned int callback2 =
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::spawnObjectWithCallback);
        unsigned int flags2 = gcGlobal()->rootPtn;
        __int64 result = ::gamecore::createScriptObj(
            callback2,                                                          // unsigned int base
            static_cast<unsigned int>(reinterpret_cast<uintptr_t>(loadEntry)),  // unsigned int p1
            flags2,                                                             // unsigned int type
            0x1000u,                                                            // unsigned int flags
            0,                                                                  // int priority
            1,                                                                  // int p5
            0ULL,                                                               // unsigned long long parent
            0                                                                   // int p7
        );

        return reinterpret_cast<uint64_t>(loadedFile);
    }

    // 0x40120978-0x40120a78: No loaded file, register pending entry
    // 0x40120978-0x401209bc: Validate indices (duplicate of PATH A logic)
    int cellIndex2 = -1;
    if (stageIndex >= 0) {
        ::gamecore::SeamlessStageEnv* const stageDesc3 = seamlessStageEnv();
        int32_t maxStages2 = stageDesc3->chipGridWidth;
        if (stageIndex < maxStages2) {
            if (fileSlot >= 0) {
                int32_t maxSlots2 = stageDesc3->chipGridHeight;
                int32_t temp2 = fileSlot * maxStages2;
                if (fileSlot < maxSlots2) {
                    cellIndex2 = temp2 + stageIndex;
                }
            }
        }
    }

    // 0x401209c0-0x401209fc: Allocate pending entry (28 bytes, align 16)
    uint32_t* pendingEntry =
        static_cast<uint32_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 28, 16));

    // 0x401209d0-0x401209fc: Fill entry
    pendingEntry[0] = stageIndex;
    pendingEntry[1] = fileSlot;
    pendingEntry[2] = loadMode;
    pendingEntry[3] = 0;
    pendingEntry[4] = 0;
    pendingEntry[5] = 0;

    // 0x401209f0/0x401209f8 `lw v0,0(t2)` and 0x40120a3c `sw t1,0(t2)`: the head is a 4-byte
    // cell; 0x40209880 after it is the chip-model LOD block modelInitialize hands every chip NMO.
    uint32_t* const listHeadPtr = &stageAlignParamListHead();
    const uint32_t listHead = *listHeadPtr;
    const uint32_t pendingAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pendingEntry));
    pendingEntry[6] = listHead;  // ad220018
    if (listHead != 0) {         // 0x401209fc bnel
        ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(listHead)->next = pendingAddr;
    }

    // 0x40120a04-0x40120a74: Update grid state and list
    ::gamecore::SeamlessStageEnv* const stageDesc4 = seamlessStageEnv();
    void* gridBase2 =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(stageDesc4->stageChipParam)));
    int32_t offset2 = ((cellIndex2 * 2) + cellIndex2) * 8;
    int32_t slotOffset2 = loadMode * 4;
    char* dataPtr2 = static_cast<char*>(gridBase2) + offset2 + slotOffset2;

    // Increment entry count: 0x40209878
    int32_t* entryCount = &seamlessStageFileEntryCount();
    *entryCount = *entryCount + 1;

    *listHeadPtr = pendingAddr;                            // 0x40120a3c
    *reinterpret_cast<uint32_t*>(dataPtr2) = pendingAddr;  // 0x40120a40

    // Update state flags
    uint32_t* statePtr2 = reinterpret_cast<uint32_t*>(
        &reinterpret_cast<::gamecore::SeamlessStageChip*>(static_cast<char*>(gridBase2) + offset2)->objState[loadMode]);
    uint32_t state2 = *statePtr2 & ::gamecore::kStageChipStatMask;  // andi v0,v0,0x000f
    state2 = (state2 & ~::gamecore::kStageChipStatMask) | 0x6;      // and v0,v0,t0; ori v0,v0,6
    *statePtr2 = state2;

    return reinterpret_cast<uint64_t>(loadedFile);  // sp[4], which is still nullptr
}

}  // namespace gamecore
