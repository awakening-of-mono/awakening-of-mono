#pragma once
#include "../manager_cells_scalar.h"

#include "sheet_request_struct.h"
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of sheetMgrCreateStageIndexSkipInfo (RETAIL MANAGER 0x402E5BF0)
// UPGRADED: mods -- sheetMgrCreateStageIndexSkipInfo is hookable
// The skip-info record is .bss +0x161B0 (base 0x4032AAC0): +4 the per-stage load count bytes,
// +8 the loaded bit field; sheetMgrChkStageIndexResolve and the request servicer read it.
inline void sheetMgrCreateStageIndexSkipInfo(int stageCount) {
    AOM_MOD_HOOK(sheetMgrCreateStageIndexSkipInfo, stageCount);
    const int adjusted = (stageCount - 1 < 0) ? (stageCount + 6) : (stageCount - 1);               // 402e5c04..20
    const int bitfieldSize = (adjusted >> 3) + 1;                                                  // 402e5c3c/40
    uint32_t* const info = ::kernel::ps2mem::ps2ptr<uint32_t>(cell::manager::stageIndexSkipInfo);  // 402e5c34/38

    const ::kernel::Partition rootPartition = static_cast<::kernel::Partition>(::kernel::rootPtn);
    info[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(rootPartition, static_cast<size_t>(stageCount), 4)));  // 402e5c30, 44
    info[2] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(rootPartition, static_cast<size_t>(bitfieldSize), 4)));  // 402e5c50, 5c

    std::memset(::kernel::ps2mem::ps2ptr<uint8_t>(info[1]), 0, static_cast<size_t>(stageCount));    // 402e5c64
    std::memset(::kernel::ps2mem::ps2ptr<uint8_t>(info[2]), 0, static_cast<size_t>(bitfieldSize));  // 402e5c8c j
}

// Exact port of sheetMgrChkStageIndexResolve (RETAIL MANAGER 0x402E5C98)
// UPGRADED: mods -- sheetMgrChkStageIndexResolve is hookable
inline int sheetMgrChkStageIndexResolve(int stageIndex) {
    AOM_MOD_HOOK(sheetMgrChkStageIndexResolve, stageIndex);
    const int biased = (stageIndex < 0) ? (stageIndex + 7) : stageIndex;  // 402e5c98..ac movn
    const uint32_t bitfield = stageIndexResolvedBits();                   // 402e5cb0
    const uint8_t byte = *::kernel::ps2mem::ps2ptr<uint8_t>(bitfield + static_cast<uint32_t>(biased >> 3));  // 402e5cbc
    return (byte >> (stageIndex & 7)) & 1;  // 402e5cc0/c8
}

// ============================================================================
// Sheet Manager Hardware Connector Stubs
// ============================================================================

// Exact port of sheetMgrLoadSegmentIndex (RETAIL MANAGER 0x402E5CD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D7A10 -- no coalesce scan; the servicer cancels a load against a queued unload
inline void sheetMgrLoadSegmentIndex(int32_t desc, int32_t index, int32_t status) {
    kernel::iosWaitSema(sheetMgrSema());  // 402e5ce4 / 402e5cfc

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 402e5d04/08
    const int32_t req = freeList[0];                                            // 402e5d0c
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {                         // 402e5d10
        const int32_t next = reqObj->next;  // 402e5d18
        freeList[0] = next;                 // 402e5d20
        if (next == 0)
            freeList[1] = 0;  // 402e5d24
    }
    if (req == 0) {  // 402e5d28 bnel
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402e5d34
        // PS2 longjmps here and never signals the semaphore.
        return;
    }
    const int32_t flags = reqObj->flags;  // 402e5d2c

    reqObj->segDesc = desc;                            // 402e5d48
    reqObj->flags = flags & ~1;                        // 402e5d50
    reqObj->segIndex = index;                          // 402e5d58
    reqObj->opcode = ::manager::kSheetReqSegmentLoad;  // 402e5d5c
    reqObj->status = status;                           // 402e5d64 (delay)
    if (status != 0) {                                 // 402e5d60
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);  // 402e5d6c
    }
    reqObj->next = 0;  // 402e5d74

    int32_t* const queue = reinterpret_cast<int32_t*>(&sheetReqQueue1());  // 402e5d40..54
    const int32_t tail = queue[1];                                         // 402e5d78
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {     // 402e5d7c beql
        queue[0] = req;  // 402e5d80
    } else {
        tailObj->next = req;  // 402e5d84
    }
    queue[1] = req;  // 402e5d88

    kernel::iosSignalSema(sheetMgrSema());  // 402e5d8c / 402e5da8 j
}

// Exact port of sheetMgrUnloadSegmentIndex (RETAIL MANAGER 0x402E5DB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D7BE0 -- no coalesce scan; the servicer cancels an unload against a queued load
inline void sheetMgrUnloadSegmentIndex(int32_t desc, int32_t index, int32_t status) {
    kernel::iosWaitSema(sheetMgrSema());  // 402e5dc4 / 402e5ddc

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 402e5de4/e8
    const int32_t req = freeList[0];                                            // 402e5dec
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {                         // 402e5df0
        const int32_t next = reqObj->next;  // 402e5df8
        freeList[0] = next;                 // 402e5e00
        if (next == 0)
            freeList[1] = 0;  // 402e5e04
    }
    if (req == 0) {  // 402e5e08 bnel
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402e5e14
        return;
    }
    const int32_t flags = reqObj->flags;  // 402e5e0c

    reqObj->flags = flags & ~1;                          // 402e5e34
    reqObj->opcode = ::manager::kSheetReqSegmentUnload;  // 402e5e3c
    reqObj->segDesc = desc;                              // 402e5e40
    reqObj->segIndex = index;                            // 402e5e44
    reqObj->status = status;                             // 402e5e4c (delay)
    if (status != 0) {                                   // 402e5e48
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);  // 402e5e54
    }
    reqObj->next = 0;  // 402e5e58

    int32_t* const queue = reinterpret_cast<int32_t*>(&sheetReqQueue1());  // 402e5e24..38
    const int32_t tail = queue[1];                                         // 402e5e5c
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {     // 402e5e60 beql
        queue[0] = req;  // 402e5e64
    } else {
        tailObj->next = req;  // 402e5e68
    }
    queue[1] = req;  // 402e5e6c

    kernel::iosSignalSema(sheetMgrSema());  // 402e5e70 / 402e5e8c j
}

// Exact port of sheetMgrNopSegmentIndex (PREVIEW MANAGER 0x402D7F78)
// UPGRADED: mods -- sheetMgrNopSegmentIndex is hookable
// Image 40127F78..4012803C, `j SignalSema` tail.  Type 9 (the servicer's no-work case) in slot 1,
// with a0 as the status word; stagemanager_loadstagecore enqueues it behind its load.
inline void sheetMgrNopSegmentIndex(int32_t status) {
    AOM_MOD_HOOK(sheetMgrNopSegmentIndex, status);
    kernel::iosWaitSema(sheetMgrSema());  // 40127F8C / 40127F98

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 40127FA0/A4
    const int32_t req = freeList[0];                                            // 40127FA8
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {                         // 40127FAC beq
        const int32_t next = reqObj->next;  // 40127FB4
        freeList[0] = next;                 // 40127FBC (plain delay)
        if (next == 0)
            freeList[1] = 0;  // 40127FB8 bne / 40127FC0
    }
    if (req == 0) {  // 40127FC4 bnel s0,zero
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 40127FD0
        return;
    }
    const int32_t flags = reqObj->flags;  // 40127FC8 (bnel delay)

    reqObj->flags = flags & ~1;                // 40127FDC/E8/F0
    reqObj->opcode = ::manager::kSheetReqNop;  // 40127FE4/F8
    reqObj->status = status;                   // 40128000 (plain delay)
    if (status != 0) {                         // 40127FFC beq
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) =
            static_cast<int32_t>(0xDEADu);  // 40128004/08
    }
    reqObj->next = 0;  // 4012800C

    int32_t* const queue = reinterpret_cast<int32_t*>(&sheetReqQueue1());  // 40127FE0/EC/F4
    const int32_t tail = queue[1];                                         // 40128010
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {     // 40128014 beql
        queue[0] = req;  // 40128018 (taken only)
    } else {
        tailObj->next = req;  // 4012801C
    }
    queue[1] = req;  // 40128020

    kernel::iosSignalSema(sheetMgrSema());  // 40128024 / 40128038 j
}

// Exact port of sheetMgrAllReqWait (RETAIL MANAGER 0x402E65D0)
// UPGRADED: mods -- sheetMgrAllReqWait is hookable
// Type 10 in slot 4, the last queue the servicer drains: the status turns 0xDEAF only once every
// request queued ahead of it has been serviced.
inline void sheetMgrAllReqWait(int32_t status) {
    AOM_MOD_HOOK(sheetMgrAllReqWait, status);
    kernel::iosWaitSema(sheetMgrSema());

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());
    const int32_t req = freeList[0];
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {
        const int32_t next = reqObj->next;
        freeList[0] = next;
        if (next == 0)
            freeList[1] = 0;
    }
    if (req == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));
        return;
    }
    const int32_t flags = reqObj->flags;

    reqObj->flags = flags & ~1;
    reqObj->opcode = ::manager::kSheetReqAllWait;
    reqObj->status = status;
    if (status != 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);
    reqObj->next = 0;

    int32_t* const queue = ::kernel::ps2mem::ps2ptr<int32_t>(cell::manager::sheetReqQueue4Head);
    const int32_t tail = queue[1];
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {
        queue[0] = req;
    } else {
        tailObj->next = req;
    }
    queue[1] = req;

    kernel::iosSignalSema(sheetMgrSema());
}

inline intptr_t sheetFsSrhSpecialFs(const char* name);

// Exact port of sheetMgrSpecialFsStart (RETAIL MANAGER 0x402E6770)
// UPGRADED: mods -- sheetMgrSpecialFsStart is hookable
inline void sheetMgrSpecialFsStart(uint32_t name, int32_t mode, int32_t status) {
    AOM_MOD_HOOK(sheetMgrSpecialFsStart, name, mode, status);
    kernel::iosWaitSema(sheetMgrSema());

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());
    const int32_t req = freeList[0];
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {
        const int32_t next = reqObj->next;
        freeList[0] = next;
        if (next == 0)
            freeList[1] = 0;
    }
    if (req == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));
        return;
    }
    const int32_t flags = reqObj->flags;

    reqObj->opcode = ::manager::kSheetReqSpecialFsStart;
    reqObj->flags = flags & ~1;
    const intptr_t entry = sheetFsSrhSpecialFs(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(name)));
    reqObj->arg1 = mode;
    reqObj->arg2 = static_cast<int32_t>(static_cast<uint32_t>(entry));
    reqObj->status = status;
    if (status != 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);
    reqObj->next = 0;

    int32_t* const queue = ::kernel::ps2mem::ps2ptr<int32_t>(cell::manager::sheetReqQueue4Head);
    const int32_t tail = queue[1];
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {
        queue[0] = req;
    } else {
        tailObj->next = req;
    }
    queue[1] = req;

    kernel::iosSignalSema(sheetMgrSema());
}

// Exact port of sheetMgrSpecialFsEnd (RETAIL MANAGER 0x402E6860)
// UPGRADED: mods -- sheetMgrSpecialFsEnd is hookable
// a0 is never read: the request carries no name, the servicer turns the special file system off.
inline void sheetMgrSpecialFsEnd(uint32_t name, int32_t status) {
    AOM_MOD_HOOK(sheetMgrSpecialFsEnd, name, status);
    kernel::iosWaitSema(sheetMgrSema());

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());
    const int32_t req = freeList[0];
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {
        const int32_t next = reqObj->next;
        freeList[0] = next;
        if (next == 0)
            freeList[1] = 0;
    }
    if (req == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));
        return;
    }
    const int32_t flags = reqObj->flags;

    reqObj->flags = flags & ~1;
    reqObj->opcode = ::manager::kSheetReqSpecialFsEnd;
    reqObj->status = status;
    if (status != 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);
    reqObj->next = 0;

    int32_t* const queue = ::kernel::ps2mem::ps2ptr<int32_t>(cell::manager::sheetReqQueue4Head);
    const int32_t tail = queue[1];
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {
        queue[0] = req;
    } else {
        tailObj->next = req;
    }
    queue[1] = req;

    kernel::iosSignalSema(sheetMgrSema());
}

void sheetFsLoadDirectFile(int32_t fileIndex, int32_t byteOffset, void* dest, int32_t size);

// Exact port of sheetMgrDirectFileLoad (RETAIL MANAGER 0x402E64D0)
// UPGRADED: mods -- sheetMgrDirectFileLoad is hookable
// Type 8 in slot 0; the servicer runs sheetFsLoadDirectFile(+0x10, +0x14, +0x18, +0x1C).
inline void sheetMgrDirectFileLoad(int32_t fileIndex, int32_t byteOffset, void* destBuffer, int32_t size,
                                   int32_t status) {
    AOM_MOD_HOOK(sheetMgrDirectFileLoad, fileIndex, byteOffset, destBuffer, size, status);
    kernel::iosWaitSema(sheetMgrSema());

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());
    const int32_t req = freeList[0];
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {
        const int32_t next = reqObj->next;
        freeList[0] = next;
        if (next == 0)
            freeList[1] = 0;
    }
    if (req == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));
        return;
    }
    const int32_t flags = reqObj->flags;

    reqObj->opcode = ::manager::kSheetReqDirectFileLoad;
    reqObj->flags = flags & ~1;
    reqObj->arg0 = fileIndex;
    reqObj->arg1 = byteOffset;
    reqObj->arg2 = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(destBuffer)));
    reqObj->arg3 = size;
    reqObj->status = status;
    if (status != 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(status)) = static_cast<int32_t>(0xDEADu);
    reqObj->next = 0;

    int32_t* const queue = sheetReqQueues();
    const int32_t tail = queue[1];
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {
        queue[0] = req;
    } else {
        tailObj->next = req;
    }
    queue[1] = req;

    kernel::iosSignalSema(sheetMgrSema());
}

// Exact port of sheetMgrResolve (RETAIL MANAGER 0x402E3F08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D6298 -- walks the loaded-object list (0x40323150) and the type-descriptor list (0x4032314C) instead of one isys group
// UPGRADED: mods -- sheetMgrResolve is hookable
inline void sheetMgrResolve(int resolveProgramModules) {
    AOM_MOD_HOOK(sheetMgrResolve, resolveProgramModules);
    auto w = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    uint32_t& objHead = w(cell::manager::sheetLoadedObjHead);  // 402e3f14, 402e40b4
    uint32_t& descHead = w(cell::manager::sheetTypeDescHead);  // 402e4118, 402e4144

    for (uint32_t mod = objHead; mod != 0;) {  // 402e3f3c / 410c
        ::manager::SheetModule* const modObj = ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(mod);
        const uint32_t next = static_cast<uint32_t>(modObj->next);  // 402e3f44, kept at sp+4
        const ::kernel::SheetHeader* const modDesc =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(modObj->desc));
        int32_t misses = 0;                                                                     // s7
        const int64_t startTicks = ::kernel::iosGetTCount();                                    // 402e3f58
        uint32_t entry = static_cast<uint32_t>(modDesc->entries);                               // 402e3f5c
        for (int32_t i = 0; i < static_cast<int32_t>(modDesc->entryCount); ++i, entry += 12) {  // 402e3f60..98
            ::manager::SheetModuleEntry* const entryObj = ::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(entry);
            const uint32_t hash = static_cast<uint32_t>(entryObj->nameHash);
            if (hash == 0)
                continue;  // 402e3f74
            const int32_t lang =
                static_cast<int32_t>((static_cast<uint32_t>(entryObj->flags) >> ::manager::kSheetEntryLanguageShift) &
                                     ::manager::kSheetEntryLanguageMask);
            if (lang != 0 && lang != ::sheetFsLanguageCode)
                continue;  // 402e3f88..94

            if (::kernel::isysSearchSymbol(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(entry)), hash) == 0) {
                entryObj->sheet = ::manager::DldSysUndefSymbol;  // 402e3fb4
                ++misses;                                        // 402e3fc8
                // 402e3fe0 `break` when neither module bit19 nor entry bit10 is set: a required
                // import is missing. The host keeps the undef marker and continues (a choice;
                // the trap would end the boot).
                continue;
            }
            if (((static_cast<uint32_t>(modObj->flags) >> 19) & 1) == 0 &&
                ((static_cast<uint32_t>(entryObj->flags) >> 10) & 1) == 0)
                continue;  // 402e3ff0..400c

            const int32_t exporterGroup =
                static_cast<int32_t>(w(static_cast<uint32_t>(entryObj->sheet) + 0x14) + 0x48);  // 402e4014..28
            bool member = false;                                                                // s5
            int32_t last = 0;                                                                   // s0
            for (int32_t m = ::kernel::isysGroupForFirst(exporterGroup); m != 0;
                 m = ::kernel::isysGroupForNext(m)) {  // 402e402c / 4040
                last = m;                              // 402e4050 lw s0,0(v0) -- host identity
                if (static_cast<uint32_t>(last) == mod) {
                    member = true;
                    break;
                }  // 402e4054 / 5c
            }
            if (last != 0)
                ::kernel::isysGroupForExit(last);  // 402e4068
            if (!member)
                ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(mod), exporterGroup, 0, 0);  // 402e4084
        }

        if (misses == 0 && modObj->prev != 0) {                 // 402e40a0 / a8
            if (objHead == mod) {                               // 402e40bc
                objHead = static_cast<uint32_t>(modObj->next);  // 402e40e4
                if (objHead != 0)
                    ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(objHead)->prev = -1;  // 402e40ec
            } else {
                const int32_t after = modObj->next;
                ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(modObj->prev))->next =
                    after;  // 402e40cc
                if (after != 0)
                    ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(after))->prev =
                        modObj->prev;  // 402e40d0..ec
            }
            modObj->prev = 0;  // 402e40f0
            modObj->next = 0;  // 402e40f4
        }
        ::kernel::iosGetSecondFromTCount(::kernel::iosGetTCount() - startTicks);  // 402e40f8 / 4104
        mod = next;
    }

    for (uint32_t desc = descHead; desc != 0;) {  // 402e411c / 4188
        ::manager::SheetTypeDescriptor* const descObj = ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(desc);
        const uint32_t next = static_cast<uint32_t>(descObj->next);                                      // 402e412c
        if (::kernel::isysResolveOneModuleObj(static_cast<int32_t>(desc)) == 0 && descObj->prev != 0) {  // 402e4128..3c
            if (descHead == desc) {                                                                      // 402e414c
                descHead = static_cast<uint32_t>(descObj->next);                                         // 402e4174
                if (descHead != 0)
                    ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(descHead)->prev = -1;  // 402e4178
            } else {
                const int32_t after = descObj->next;
                ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(static_cast<uint32_t>(descObj->prev))->next =
                    after;  // 402e4158
                if (after != 0)
                    ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(static_cast<uint32_t>(after))->prev =
                        descObj->prev;  // 402e415c..68
            }
            descObj->prev = 0;  // 402e417c
            descObj->next = 0;  // 402e4180
        }
        desc = next;
    }

    if (resolveProgramModules != 0)
        ::kernel::isysResolveAllProgramModule();  // 402e41c0 j (tail)
}

// Exact port of sheetMgrAdpcmIntLoad (PREVIEW MANAGER 0x402D8490)
// UPGRADED: mods -- sheetMgrAdpcmIntLoad is hookable
inline void sheetMgrAdpcmIntLoad(int32_t channel, int32_t entryIndex, int32_t sector, int32_t sectorCount, int32_t dest,
                                 int32_t bufferSize, int32_t statusOut) {
    AOM_MOD_HOOK(sheetMgrAdpcmIntLoad, channel, entryIndex, sector, sectorCount, dest, bufferSize, statusOut);
    const int32_t sema = sheetMgrSema();  // 401284E0 lw a0,-23532(s8)
    kernel::iosWaitSema(sema);            // 401284DC WaitSema

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 401284E8
    int32_t req = freeList[0];                                                  // 401284EC lw s0,0(v1)
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {                         // 401284F0
        const int32_t next = reqObj->next;  // 401284F8
        freeList[0] = next;                 // 40128500 (delay slot, always)
        if (next == 0) {                    // 401284FC bne v0,zero
            freeList[1] = 0;                // 40128504
        }
    }

    if (req == 0) {  // 40128508 bnel s0,zero
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402D8514
        return;
    }

    const int32_t flags = reqObj->flags;                                                // 4012850C
    reqObj->opcode = ::manager::kSheetReqAdpcmIntLoad;                                  // 40128530
    reqObj->flags = flags & ~1;                                                         // 4012852C/34
    reqObj->arg0 = channel;                                                             // 4012853C
    reqObj->arg1 = entryIndex;                                                          // 40128540
    reqObj->arg2 = sector;                                                              // 40128544
    reqObj->arg3 = sectorCount;                                                         // 40128548
    reqObj->arg4 = dest;                                                                // 4012854C
    reqObj->unused_adpcmBufferSize = bufferSize;                                        // 40128550
    reqObj->status = statusOut;                                                         // 40128558 (delay slot)
    if (statusOut != 0) {                                                               // 40128554
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAD;  // 4012855C/60
    }
    reqObj->next = 0;  // 40128564

    int32_t* const pending = sheetReqQueues();  // 40128538
    const int32_t tail = pending[1];            // 40128568 lw v0,4(a1)
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {       // 4012856C beql
        pending[0] = req;  // 40128570
    } else {
        tailObj->next = req;  // 40128574
    }
    pending[1] = req;  // 40128578

    kernel::iosSignalSema(sheetMgrSema());  // 401285A8 SignalSema (tail call)
}

int32_t sheetFsGetStageTexSegIndex(int32_t p1, int32_t p2);  // MANAGER 0x402D4A18
int32_t sheetFsAddStageTexSegIndex(int32_t index);           // MANAGER 0x402D4A70
int32_t sheetFsDecStageTexSegIndex(int32_t index);           // MANAGER 0x402D4A90

// Exact port of sheetMgrStageTexLoad (PREVIEW MANAGER 0x402D8250)
// UPGRADED: mods -- sheetMgrStageTexLoad is hookable
inline void sheetMgrStageTexLoad(int32_t reqArg, int32_t p1, int32_t p2, int32_t statusOut) {
    AOM_MOD_HOOK(sheetMgrStageTexLoad, reqArg, p1, p2, statusOut);
    kernel::iosWaitSema(sheetMgrSema());  // 40128264 lw / 40128280

    const int32_t segIndex = sheetFsGetStageTexSegIndex(p1, p2);                            // 4012828C (v0 -> s1)
    if (sheetFsAddStageTexSegIndex(segIndex) != 0) {                                        // 40128298 / 401282A0 bne
        if (statusOut != 0) {                                                               // 40128340 beq s2,zero
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAF;  // 40128344/48
        }
    } else {
        int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 401282A8
        int32_t req = freeList[0];                                                  // 401282AC lw s0,0(v1)
        SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
        if (req != 0) {                         // 401282B0 beq
            const int32_t next = reqObj->next;  // 401282B8
            freeList[0] = next;                 // 401282C0 (plain delay, always)
            if (next == 0) {
                freeList[1] = 0;
            }  // 401282BC bne / 401282C4
        }
        if (req == 0) {  // 401282C8 bnel s0,zero
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402D82D4
            return;
        }
        const int32_t flags = reqObj->flags;  // 401282CC (bnel delay)

        reqObj->opcode = ::manager::kSheetReqStageTexLoad;                                  // 401282E8/FC
        reqObj->flags = flags & ~1;                                                         // 401282E0/EC/F4
        reqObj->segDesc = reqArg;                                                           // 40128300
        reqObj->segIndex = segIndex;                                                        // 40128304
        reqObj->status = statusOut;                                                         // 4012830C (plain delay)
        if (statusOut != 0) {                                                               // 40128308 beq
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAD;  // 40128310/14
        }
        reqObj->next = 0;  // 40128318

        int32_t* const queue = ::kernel::ps2mem::ps2ptr<int32_t>(cell::manager::sheetReqQueue2);  // 401282F0/F8
        const int32_t tail = queue[1];  // 4012831C lw v0,4(v1)
        SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
        if (tail == 0) {     // 40128320 beql
            queue[0] = req;  // 40128324 (taken-only delay)
        } else {
            tailObj->next = req;  // 40128328
        }
        queue[1] = req;  // 40128330 / 4012833C
    }

    kernel::iosSignalSema(sheetMgrSema());  // 4012834C / 40128368 (tail)
}

// Exact port of sheetMgrStageTexUnload (PREVIEW MANAGER 0x402D8370)
// UPGRADED: mods -- sheetMgrStageTexUnload is hookable
inline void sheetMgrStageTexUnload(int32_t reqArg, int32_t p1, int32_t p2, int32_t statusOut) {
    AOM_MOD_HOOK(sheetMgrStageTexUnload, reqArg, p1, p2, statusOut);
    kernel::iosWaitSema(sheetMgrSema());  // 40128384 lw / 401283A0

    const int32_t segIndex = sheetFsGetStageTexSegIndex(p1, p2);                            // 401283AC
    if (sheetFsDecStageTexSegIndex(segIndex) != 0) {                                        // 401283B8 / 401283C0 bne
        if (statusOut != 0) {                                                               // 40128460 beq s2,zero
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAF;  // 40128464/68
        }
    } else {
        int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 401283C8
        int32_t req = freeList[0];                                                  // 401283CC
        SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
        if (req != 0) {                         // 401283D0
            const int32_t next = reqObj->next;  // 401283D8
            freeList[0] = next;                 // 401283E0 (plain delay, always)
            if (next == 0) {
                freeList[1] = 0;
            }  // 401283DC / 401283E4
        }
        if (req == 0) {  // 401283E8 bnel
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402D83F4
            return;                                                               // see Load's note above
        }
        const int32_t flags = reqObj->flags;  // 401283EC (bnel delay)

        reqObj->opcode = ::manager::kSheetReqStageTexUnload;                                // 40128408/1C
        reqObj->flags = flags & ~1;                                                         // 40128400/0C/14
        reqObj->segDesc = reqArg;                                                           // 40128420
        reqObj->segIndex = segIndex;                                                        // 40128424
        reqObj->status = statusOut;                                                         // 4012842C (plain delay)
        if (statusOut != 0) {                                                               // 40128428
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAD;  // 40128430/34
        }
        reqObj->next = 0;  // 40128438

        int32_t* const queue = reinterpret_cast<int32_t*>(&sheetReqQueue1());  // 40128410/18 (+8, not +16)
        const int32_t tail = queue[1];                                         // 4012843C
        SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
        if (tail == 0) {     // 40128440 beql
            queue[0] = req;  // 40128444 (taken-only delay)
        } else {
            tailObj->next = req;  // 40128448
        }
        queue[1] = req;  // 40128450 / 4012845C
    }

    kernel::iosSignalSema(sheetMgrSema());  // 4012846C / 40128488 (tail)
}

// Exact port of sheetMgrMapDataLoad (PREVIEW MANAGER 0x402D8040)
// UPGRADED: mods -- sheetMgrMapDataLoad is hookable
inline void sheetMgrMapDataLoad(int32_t segDesc, int32_t mapLayer, int32_t direction, int32_t resultIndex,
                                int32_t count, int32_t statusOut) {
    AOM_MOD_HOOK(sheetMgrMapDataLoad, segDesc, mapLayer, direction, resultIndex, count, statusOut);
    const int32_t sema = sheetMgrSema();  // 40128054
    kernel::iosWaitSema(sema);            // 40128084 WaitSema

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());
    int32_t req = freeList[0];
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {
        const int32_t next = reqObj->next;
        freeList[0] = next;
        if (next == 0) {
            freeList[1] = 0;
        }
    }

    if (req == 0) {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402D80BC
        return;                                                               // non-returning on PS2
    }

    const int32_t flags = reqObj->flags;                                                // 401280B4
    reqObj->flags = flags & ~1;                                                         // 401280D4/DC
    reqObj->opcode = ::manager::kSheetReqMapDataLoad;                                   // 401280E4
    reqObj->segDesc = segDesc;                                                          // 401280E8
    reqObj->arg0 = mapLayer;                                                            // 401280EC
    reqObj->arg2 = direction;                                                           // 401280F0  <- +0x18
    reqObj->arg1 = resultIndex;                                                         // 401280F4  <- +0x14
    reqObj->arg3 = count;                                                               // 401280F8
    reqObj->status = statusOut;                                                         // 40128100 (delay slot)
    if (statusOut != 0) {                                                               // 401280FC
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAD;  // 40128104/08
    }
    reqObj->next = 0;  // 4012810C

    int32_t* const pending =
        ::kernel::ps2mem::ps2ptr<int32_t>(cell::manager::sheetReqQueue3);  // 401280D8 + 401280E0 (+24)
    const int32_t tail = pending[1];                                       // 40128110
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {       // 40128114 beql
        pending[0] = req;  // 40128118
    } else {
        tailObj->next = req;  // 4012811C
    }
    pending[1] = req;  // 40128120

    kernel::iosSignalSema(sheetMgrSema());  // SignalSema (tail call)
}

// Exact port of sheetMgrMapDataUnloadOneBlock (PREVIEW MANAGER 0x402D8158)
// UPGRADED: mods -- sheetMgrMapDataUnloadOneBlock is hookable
inline void sheetMgrMapDataUnloadOneBlock(int32_t mapHandle, int32_t tileIndex, int32_t segDesc, int32_t statusOut) {
    AOM_MOD_HOOK(sheetMgrMapDataUnloadOneBlock, mapHandle, tileIndex, segDesc, statusOut);
    const int32_t sema = sheetMgrSema();  // 4012816C
    kernel::iosWaitSema(sema);            // 4012818C WaitSema

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 40128198
    int32_t req = freeList[0];                                                  // 4012819C
    SheetRequest* const reqObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(req));
    if (req != 0) {                         // 401281A0
        const int32_t next = reqObj->next;  // 401281A8
        freeList[0] = next;                 // 401281B0 (delay slot, always)
        if (next == 0) {                    // 401281AC
            freeList[1] = 0;                // 401281B4
        }
    }

    if (req == 0) {  // 401281B8 bnel
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetMgrReqOver)));  // 402D81C4
        // Non-returning on PS2: 0x401281CC would read *(0+4). See sheetMgrAdpcmIntLoad.
        return;
    }

    const int32_t flags = reqObj->flags;                                                // 401281BC
    reqObj->flags = flags & ~1;                                                         // 401281DC/E4
    reqObj->opcode = ::manager::kSheetReqMapDataUnload;                                 // 401281EC
    reqObj->segDesc = segDesc;                                                          // 401281F0
    reqObj->arg0 = mapHandle;                                                           // 401281F4
    reqObj->arg1 = tileIndex;                                                           // 401281F8
    reqObj->status = statusOut;                                                         // 40128200 (delay slot)
    if (statusOut != 0) {                                                               // 401281FC
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(statusOut)) = 0xDEAD;  // 40128204/08
    }
    reqObj->next = 0;  // 4012820C

    int32_t* const pending = reinterpret_cast<int32_t*>(&sheetReqQueue1());  // 401281E0 + 401281E8 (+8)
    const int32_t tail = pending[1];                                         // 40128210
    SheetRequest* const tailObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
    if (tail == 0) {       // 40128214 beql
        pending[0] = req;  // 40128218
    } else {
        tailObj->next = req;  // 4012821C
    }
    pending[1] = req;  // 40128220

    kernel::iosSignalSema(sheetMgrSema());  // 40128244 SignalSema (tail call)
}

// AddObjectManagerSheetWorkSize (0x4027EF30)
int32_t AddObjectManagerSheetWorkSize(int32_t v);

// Exact port of sheetCreateTypeDescriptor (RETAIL MANAGER 0x402E41F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D6540 -- the object is 0x4C bytes and joins the type-descriptor list (0x4032314C, +0x44 next / +0x48 prev) instead of an isys group
// UPGRADED: mods -- sheetCreateTypeDescriptor is hookable
inline int32_t sheetCreateTypeDescriptor(int32_t owner, int32_t xffData) {
    AOM_MOD_HOOK(sheetCreateTypeDescriptor, owner, xffData);
    const int32_t kRootPtn = static_cast<int32_t>(::kernel::rootPtn);  // reloc name 'rootPtn'

    const int32_t workSize = ::kernel::isysGetXffWorkSize(xffData);  // 402e4224
    const int32_t obj =
        ::kernel::_isysCreateObj(kRootPtn, ::kernel::kSheetHeaderObj, 0x4C, workSize, 0, 8);  // 402e4240
    ::manager::SheetTypeDescriptor* const objRec =
        ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(static_cast<uint32_t>(obj));
    objRec->owner = owner;                                                // 402e4254
    objRec->firstModule = 0;                                              // 402e425c
    ::kernel::isysInitModuleObjExisted(obj, xffData, 1, 1, 1, kRootPtn);  // 402e4268
    ::kernel::isysDisposeModuleObjRelocationElement(obj);                 // 402e4270

    int32_t* const descHead = reinterpret_cast<int32_t*>(&sheetTypeDescHead());  // 402e4288/90
    if (objRec->prev == 0) {                                                     // 402e4278/7c
        objRec->prev = -1;                                                       // 402e428c
        objRec->next = *descHead;                                                // 402e429c
        if (*descHead != 0)
            ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(static_cast<uint32_t>(*descHead))->prev =
                obj;      // 402e42a4
        *descHead = obj;  // 402e42a8
    }
    ::kernel::SheetType* const modDesc =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(objRec->entry));  // 402e42ac
    objRec->desc = objRec->entry;                                                             // 402e42b4

    ::kernel::isysSearchSymbol(reinterpret_cast<int32_t*>(&modDesc->initFunc), modDesc->initFunc);      // 402e42bc
    ::kernel::isysSearchSymbol(reinterpret_cast<int32_t*>(&modDesc->deleteFunc), modDesc->deleteFunc);  // 402e42c8

    if (static_cast<int32_t>(modDesc->entryCount) > 0) {  // 402e42d4 blezl
        int32_t i = 0;                                    // s4 (re-zeroed)
        do {
            ::manager::SheetModuleEntry* const entry =
                ::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(static_cast<uint32_t>(modDesc->entries)) +
                i;                                                                                 // 402e42e0/ec
            ++i;                                                                                   // 402e42e8
            ::kernel::isysSearchSymbol(&entry->nameHash, static_cast<uint32_t>(entry->nameHash));  // 402e42fc
            ::kernel::isysSearchSymbol(&entry->flags, static_cast<uint32_t>(entry->flags));        // 402e4308
        } while (i < static_cast<int32_t>(modDesc->entryCount));  // 402e4310/18
    }

    modDesc->typeDescriptor = static_cast<uint32_t>(obj);  // 402e432c
    const int32_t head = objRec->partition;                // 402e4330
    const int32_t sizeWord = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(head + -4)) + 0));  // 402e4334/38
    AddObjectManagerSheetWorkSize((sizeWord & 0x00FFFFFF) << 2);                     // 402e433c..44
    AddObjectManagerSheetWorkSize(::kernel::isysGetModuleObjMallocSize(obj));        // 402e4348/50
    return obj;                                                                      // 402e4358
}

// Exact port of sheetLoadObjAndLinkLoadedList (RETAIL MANAGER 0x402E4830)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D6A38 -- the object joins the loaded-object list (0x40323150, +0x58 next / +0x5C prev) instead of an isys group
// UPGRADED: mods -- sheetLoadObjAndLinkLoadedList is hookable
inline void sheetLoadObjAndLinkLoadedList(int32_t xffData, int32_t flags, int32_t obj) {
    AOM_MOD_HOOK(sheetLoadObjAndLinkLoadedList, xffData, flags, obj);
    const int32_t kRootPtn = static_cast<int32_t>(::kernel::rootPtn);  // reloc name 'rootPtn'

    ::manager::SheetModule* const objRec = ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(obj));
    objRec->flags = (objRec->flags & ~::manager::kSheetModuleLoadFlagsMask) |
                    (flags & ::manager::kSheetModuleLoadFlagsMask);       // 402e4854..88
    ::kernel::isysInitModuleObjExisted(obj, xffData, 1, 1, 1, kRootPtn);  // 402e488c
    ::kernel::isysDisposeModuleObjRelocationElement(obj);                 // 402e4894

    int32_t* const objHead = reinterpret_cast<int32_t*>(&sheetLoadedObjHead());  // 402e48ac/b4
    if (objRec->prev == 0) {                                                     // 402e489c/a0
        objRec->prev = -1;                                                       // 402e48b0
        objRec->next = *objHead;                                                 // 402e48c0
        if (*objHead != 0)
            ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(*objHead))->prev = obj;  // 402e48c8
        *objHead = obj;                                                                                     // 402e48cc
    }
    objRec->elfInfoCopy = objRec->elfInfo;  // 402e48a4 / 48d0, 402e48dc (delay)
    ::kernel::isysRelocateModuleObj(obj);   // 402e48d8 (a1 lossy)

    ::kernel::SheetHeader* const modDesc =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objRec->entry));  // 402e48e0
    objRec->desc = objRec->entry;                                                               // 402e48e4
    modDesc->owner = static_cast<uint32_t>(obj);                                                // 402e48ec

    ::manager::SheetTypeDescriptor* const owner =
        ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(static_cast<uint32_t>(objRec->owner));  // 402e48f4
    objRec->nextInOwner = owner->firstModule;                                                            // 402e48f8/fc
    owner->firstModule = obj;                                                                            // 402e4900

    // 402e4904 — the module's type hash.
    if (::kernel::isysSearchSymbol(reinterpret_cast<int32_t*>(&modDesc->type), modDesc->type.addr) == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errSheetMgrUnresolvedHash)),  // 402e4918/20
            reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(owner->desc))->name))),
            reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(modDesc->name))),
            static_cast<int32_t>(modDesc->type.addr));
        __debugbreak();  // 402e4934 break
    }

    const ::kernel::SheetType* const ownerDesc =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(owner->desc));  // 402e493c/48  (s4)
    const int32_t importCount = static_cast<int32_t>(modDesc->linkCount);                   // 402e4938
    if (importCount - 1 > 0) {                                                              // 402e4950 blez
        int32_t slot = static_cast<int32_t>(modDesc->linkTable) + 4;                        // 402e4940/54
        int32_t left = importCount - 2;                                                     // 402e494c (s3)
        do {
            if (::kernel::isysSearchSymbol(
                    reinterpret_cast<int32_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(slot))),
                    static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slot)))) ==
                0) {  // 402e4960/64
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                                  cell::manager::errSheetMgrUnresolvedHash)),  // 402e4970
                                              reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                  static_cast<uint32_t>(ownerDesc->name))),
                                              reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                  static_cast<uint32_t>(modDesc->name))),
                                              *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slot)));
                __debugbreak();  // 402e4984 break
            }
            const int32_t more = left;  // 402e4988
            --left;                     // 402e498c
            slot += 4;                  // 402e4994 (delay)
            if (more <= 0)
                break;  // 402e4990 bgtz
        } while (true);
    }

    // 402e4998..402e4a10 — the per-section fixup pass.
    const int32_t sectionCount = static_cast<int32_t>(modDesc->count);           // 402e4998
    if (sectionCount > 0) {                                                      // 402e49a4 blez
        int32_t sectBase = static_cast<int32_t>(modDesc->dataAdrs);              // 402e49a0 (a3)
        const int32_t sectStride = static_cast<int32_t>(ownerDesc->recordSize);  // 402e49a8 (t1)
        int32_t s = 0;                                                           // t0
        do {
            int32_t n = static_cast<int32_t>(ownerDesc->linkCount);  // 402e49ac (a1)
            if (n > 0) {                                             // 402e49b0 blez
                int32_t i = 0;                                       // a2
                do {
                    const int32_t off = ::kernel::ps2mem::ps2ptr<int32_t>(
                        static_cast<uint32_t>(ownerDesc->linkTable))[i];  // 402e49b8..cc
                    ++i;                                                  // 402e49c4
                    const int32_t slotAddr = sectBase + off;              // 402e49d0
                    const int32_t idx =
                        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slotAddr));  // 402e49d4
                    if (idx != 0) {                                                           // 402e49d8
                        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(slotAddr)) =
                            ::kernel::ps2mem::ps2ptr<int32_t>(
                                static_cast<uint32_t>(modDesc->linkTable))[idx];  // 402e49e0..ec
                        n = static_cast<int32_t>(ownerDesc->linkCount);           // 402e49f0 (this path only)
                    }
                } while (i < n);  // 402e49f4/f8
            }
            ++s;                     // 402e4a04
            sectBase += sectStride;  // 402e4a10 (delay)
        } while (s < static_cast<int32_t>(modDesc->count));  // 402e4a00/08/0c
    }

    const int32_t head = objRec->partition;  // 402e4a14
    const int32_t sizeWord = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(head + -4)) + 0));  // 402e4a20/24
    AddObjectManagerSheetWorkSize((sizeWord & 0x00FFFFFF) << 2);                     // 402e4a28..30
    AddObjectManagerSheetWorkSize(::kernel::isysGetModuleObjMallocSize(obj));        // 402e4a34 / 4a5c tail
}

}  // namespace manager
