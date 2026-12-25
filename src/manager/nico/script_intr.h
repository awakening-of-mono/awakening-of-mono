#pragma once

#include <cstdint>
#include <cstring>
#include "scr_intr_def_struct.h"
#include "script_intr_context_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of scriptIntrAllDeleteJumpPredicate (PREVIEW MANAGER 0x402807C8)
// File-local predicate.
inline int32_t scriptIntrAllDeleteJumpPredicate(int32_t linkParam) {
    if (linkParam == 0)
        return 0;
    int32_t tag;
    std::memcpy(&tag, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(linkParam)), sizeof(tag));
    return (tag == static_cast<int32_t>(0xA5A5A5A5)) ? 1 : 0;
}

// Exact port of scriptIntrAllDeleteSubThreadPredicate (PREVIEW MANAGER 0x402807F0)
// File-local predicate.
// scriptIntrAllDeleteSubThread's hardcoded filter -- identical shape, tag 0xA5A5A5A4.
inline int32_t scriptIntrAllDeleteSubThreadPredicate(int32_t linkParam) {
    if (linkParam == 0)
        return 0;
    int32_t tag;
    std::memcpy(&tag, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(linkParam)), sizeof(tag));
    return (tag == static_cast<int32_t>(0xA5A5A5A4)) ? 1 : 0;
}

// Exact port of scriptIntrAllDeleteJump (PREVIEW MANAGER 0x40280600)
// UPGRADED: mods -- scriptIntrAllDeleteJump is hookable
extern "C" inline void scriptIntrAllDeleteJump(void* objPtr) {
    AOM_MOD_HOOK(scriptIntrAllDeleteJump, objPtr);
    ::kernel::isysDeleteAllGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objPtr)),
                                 scriptIntrAllDeleteJumpPredicate);
}

// Exact port of scriptIntrAllDeleteSubThread (PREVIEW MANAGER 0x40280700)
// UPGRADED: mods -- scriptIntrAllDeleteSubThread is hookable
extern "C" inline void scriptIntrAllDeleteSubThread(void* objPtr) {
    AOM_MOD_HOOK(scriptIntrAllDeleteSubThread, objPtr);
    ::kernel::isysDeleteAllGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objPtr)),
                                 scriptIntrAllDeleteSubThreadPredicate);
}

// Exact port of scriptIntrSegInit (PREVIEW MANAGER 0x40280720):
// UPGRADED: mods -- scriptIntrSegInit is hookable
inline void scriptIntrSegInit() {
    AOM_MOD_HOOK(scriptIntrSegInit);
    // jr ra; nop
}

// Exact port of scriptIntrSegDelete (PREVIEW MANAGER 0x40280728):
// UPGRADED: mods -- scriptIntrSegDelete is hookable
inline void scriptIntrSegDelete(uint8_t* scriptIntrSeg) {
    AOM_MOD_HOOK(scriptIntrSegDelete, scriptIntrSeg);
    int32_t count = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(scriptIntrSeg)->count);  // 400d0748
    if (count <= 0) {  // 400d074c blez
        return;
    }

    uint8_t* entry = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(       // 400d0750 lw a0,16(s2)
        reinterpret_cast<::kernel::SheetHeader*>(scriptIntrSeg)->dataAdrs));  // (delay slot)

    int32_t i = 0;
    do {
        // Load 64-bit flags (400d0758 ld v1,0(s0))
        uint64_t flags = *reinterpret_cast<uint64_t*>(entry);

        // Check bit 32 (400d0760-400d0768)
        if ((flags >> 32) & 1) {
            ::kernel::isysDeleteGroupAllObj(  // 400d0770
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(entry + offsetof(ScrIntrDef, jumpGroup))));
            flags = *reinterpret_cast<uint64_t*>(entry);  // 400d0778 reload
        }

        // Check bit 33 (400d077c-400d0784 beql)
        if ((flags >> 33) & 1) {
            ::kernel::isysDeleteGroupAllObj(  // 400d078c
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(entry + offsetof(ScrIntrDef, childGroup))));
        }

        // The bound is re-read on BOTH paths (400d0788 / 400d0794) before the compare.
        count = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(scriptIntrSeg)->count);
        ++i;          // 400d0798
        entry += 24;  // 400d07a4 (delay slot)
    } while (i < count);  // 400d079c/400d07a0
}

// Exact port of scriptIntrEntryChildThread (PREVIEW MANAGER 0x40280620):
// UPGRADED: mods -- scriptIntrEntryChildThread is hookable
inline void scriptIntrEntryChildThread(uint64_t* obj, int32_t scriptData, ScriptIntrContext* threadCtx,
                                       int32_t threadParam) {
    AOM_MOD_HOOK(scriptIntrEntryChildThread, obj, scriptData, threadCtx, threadParam);
    const int32_t group =  // 400d0638 addiu s2,s0,16
        static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(obj) + offsetof(ScrIntrDef, childGroup)));
    // UNRECOVERABLE: the console's behaviour at obj==0 is not a no-op, so a null guard is NOT
    // equivalent here -- `ld v1,0(0)` reads low RAM as 0, bit 33 is therefore CLEAR, and the body goes on to call
    // isysInitGroup(16) and OR into address 0. The choice is to reproduce that through the
    // page-0 shadow rather than to skip it; tie-breaker is that skipping would also skip the
    // isysInitGroup the console performs.
    uint64_t* const o =
        ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)));
    if (((o[0] >> ::manager::kScrIntrGroupFlagsShift) & ::manager::kScrIntrChildGroupInit) == 0) {
        kernel::isysInitGroup(group);
        o[0] |= static_cast<uint64_t>(::manager::kScrIntrChildGroupInit) << ::manager::kScrIntrGroupFlagsShift;
    }

    threadCtx->argument = threadParam;  // 400d0680 sw s4,8(s1)
    threadCtx->parentObj = scriptData;  // 400d0688 sw s3,16(s1)

    // PS2 passes threadCtx pointer as int32 linkParam; on PC truncate to lower 32 bits.
    kernel::isysAddGroupWithLinkParam(scriptData, group, 0,
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(threadCtx)));
}

// Exact port of scriptIntrDeleteChildThread (PREVIEW MANAGER 0x402806B8):
// UPGRADED: mods -- scriptIntrDeleteChildThread is hookable
inline void scriptIntrDeleteChildThread(uint64_t* obj, int32_t target) {
    AOM_MOD_HOOK(scriptIntrDeleteChildThread, obj, target);
    if (((obj[0] >> ::manager::kScrIntrGroupFlagsShift) & ::manager::kScrIntrChildGroupInit) != 0) {
        const int32_t group =  // 400d06d8 addiu a1,v1,16
            static_cast<int32_t>(
                reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(obj) + offsetof(ScrIntrDef, childGroup)));
        ::kernel::isysDeleteGroupWithLinkParam(target, group, 0, 0);
    }
}

}  // namespace manager
