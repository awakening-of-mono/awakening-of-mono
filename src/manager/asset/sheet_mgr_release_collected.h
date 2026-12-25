#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "sheet_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../debug/dsys_file_struct.h"
#include <cstdint>
#include <vector>

namespace manager {

void sheetReleaseAllModules(uint32_t arg0);
int32_t AddObjectManagerSheetWorkSize(int32_t v);  // 0x4027EF30
extern int32_t DldSysUndefSymbol;

// Exact port of sheetMgrReleaseLoadedObj (RETAIL MANAGER 0x402E4380)
// Name invented: not in the binary
// UPGRADED: mods -- sheetMgrReleaseLoadedObj is hookable
// Drops one idle loaded sheet object: off the resolve list (0x40323150, +0x58 next / +0x5C prev,
// -1 at the head), its importers back onto that list with their imports from it reset to
// DldSysUndefSymbol, off its owner's +0x40 chain (+0x54), and out of the sheet work size.
inline void sheetMgrReleaseLoadedObj(uint32_t obj) {
    AOM_MOD_HOOK(sheetMgrReleaseLoadedObj, obj);
    auto w = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    auto mod = [](uint32_t a) { return ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(a); };
    uint32_t& resolveHead = w(cell::manager::sheetLoadedObjHead);  // 402e43ac/b0, 402e441c/38

    const uint32_t prev = static_cast<uint32_t>(mod(obj)->prev);  // 402e43a4
    if (prev != 0) {
        if (resolveHead == obj) {  // 402e43b8
            const uint32_t next = static_cast<uint32_t>(mod(obj)->next);
            resolveHead = next;  // 402e43dc
            if (next != 0)
                mod(next)->prev = static_cast<int32_t>(0xFFFFFFFFu);  // 402e43e4
        } else {
            const uint32_t next = static_cast<uint32_t>(mod(obj)->next);
            mod(prev)->next = static_cast<int32_t>(next);  // 402e43c8
            if (next != 0)
                mod(next)->prev = mod(obj)->prev;  // 402e43cc..e4
        }
        mod(obj)->next = 0;  // 402e43e8
        mod(obj)->prev = 0;  // 402e43ec
    }
    mod(obj)->prev = static_cast<int32_t>(0xFFFFFFFFu);  // 402e43f8

    const int32_t group = static_cast<int32_t>(obj + offsetof(::manager::SheetModule, group));  // 402e43f4
    uint32_t member = 0;                                                                        // s0
    for (int32_t cur = ::kernel::isysGroupForFirst(group); cur != 0;
         cur = ::kernel::isysGroupForNext(cur)) {                   // 402e4404 / 449c
        member = static_cast<uint32_t>(cur);                        // 402e4424 lw s0,0(a0) -- host identity
        if (mod(member)->prev == 0) {                               // 402e4428/2c
            mod(member)->prev = static_cast<int32_t>(0xFFFFFFFFu);  // 402e4434
            mod(member)->next = static_cast<int32_t>(resolveHead);  // 402e4444
            if (resolveHead != 0)
                mod(resolveHead)->prev = static_cast<int32_t>(member);  // 402e444c
            resolveHead = member;                                       // 402e4450
        }
        const uint32_t imports = static_cast<uint32_t>(mod(member)->desc);  // 402e4454
        const uint32_t self = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(mod(obj)->desc))
                                  ->nameHash;                                                // 402e4458 / 60
        uint32_t entry = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(imports)->entries;  // 402e4468
        for (int32_t n = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(imports)->entryCount);
             n > 0; --n, entry += sizeof(::manager::SheetModuleEntry)) {  // 402e445c..98
            if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(entry)->nameHash) == self)
                ::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(entry)->sheet = DldSysUndefSymbol;  // 402e4484/88
        }
    }
    if (member != 0)
        ::kernel::isysGroupForExit(static_cast<int32_t>(member));  // 402e44b8
    ::kernel::isysDeleteGroupAllObj(group);                        // 402e44c4

    const uint32_t owner = static_cast<uint32_t>(mod(obj)->owner);  // 402e44cc
    uint32_t before = 0;                                            // s0
    uint32_t link = static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(owner)->firstModule);  // 402e44d0
    while (link != 0 && link != obj) {                                                  // 402e44d4..504
        before = link;
        link = static_cast<uint32_t>(mod(link)->nextInOwner);
    }
    if (link == 0)
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errFreeDecodeSdobjNotFound)));  // 402e4518
    if (before == 0)
        ::kernel::ps2mem::ps2ptr<::manager::SheetTypeDescriptor>(owner)->firstModule =
            mod(obj)->nextInOwner;  // 402e4530
    else
        mod(before)->nextInOwner = mod(obj)->nextInOwner;  // 402e452c

    AddObjectManagerSheetWorkSize(-static_cast<int32_t>((w(w(w(obj) - 4)) & 0x00FFFFFFu) << 2));      // 402e4534..50
    AddObjectManagerSheetWorkSize(-::kernel::isysGetModuleObjMallocSize(static_cast<int32_t>(obj)));  // 402e4558/60
    ::kernel::isysFlushModuleObj(static_cast<int32_t>(obj));                                          // 402e4588 j
}

// Exact port of sheetMgrReleaseCollected (RETAIL MANAGER 0x402E4700)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D6878 -- releases the idle objects in one pass, resolves, then requests their deletion 50 per sleep
// UPGRADED: mods -- sheetMgrReleaseCollected is hookable
inline void sheetMgrReleaseCollected() {
    AOM_MOD_HOOK(sheetMgrReleaseCollected);
    auto w = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    auto yieldServicer = [&w]() {
        if (w(cell::manager::sheetMgrNoWaitMode) == 0) {     // 402e478c / 47e4
            w(cell::manager::sheetServicerWakeRequest) = 1;  // 402e47a4 / 47f4
            ::kernel::iosSleepThread();                      // 402e47a0 / 47f0
        }
    };

    for (uint32_t o = static_cast<uint32_t>(sheetListState::segInitListHead); o != 0;
         o = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(o)->nextInit))  // 402e470c / 4738
        sheetReleaseAllModules(o);                                                                  // 402e4730

    for (uint32_t o = static_cast<uint32_t>(sheetListState::segLoadListHead); o != 0;) {  // 402e4748
        const uint32_t next =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(o)->nextLoad);  // 402e4768
        if ((static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(o)->flags) &
             static_cast<uint32_t>(::manager::kSheetModuleRefCountMask << ::manager::kSheetModuleRefCountShift)) ==
            0)                            // 402e4758..64
            sheetMgrReleaseLoadedObj(o);  // 402e476c
        o = next;
    }
    sheetMgrResolve(1);  // 402e4784
    yieldServicer();

    int32_t budget = 50;                                                                  // 402e47b0
    for (uint32_t o = static_cast<uint32_t>(sheetListState::segLoadListHead); o != 0;) {  // 402e47a8
        const uint32_t next =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(o)->nextLoad);  // 402e47d0
        if ((static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(o)->flags) &
             static_cast<uint32_t>(::manager::kSheetModuleRefCountMask << ::manager::kSheetModuleRefCountShift)) ==
            0) {                                                      // 402e47c0..cc
            ::kernel::isysRequestDeleteObj(static_cast<int32_t>(o));  // 402e47d4
            if (--budget <= 0) {                                      // 402e47d8 / dc
                yieldServicer();
                budget = 50;  // 402e47ec / f8
            }
        }
        o = next;
    }
}

}  // namespace manager
