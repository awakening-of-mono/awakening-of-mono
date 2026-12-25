#pragma once

#include "../kernel_decls.h"
#include "isys_module_obj_struct.h"
#include "elf_info_header_struct.h"

namespace kernel {
// Exact port of GetExecModuleSize (PREVIEW KERNEL 0x4000A188)
// UPGRADED: mods -- GetExecModuleSize is hookable
inline int32_t GetExecModuleSize() {
    AOM_MOD_HOOK(GetExecModuleSize);
    return execModuleSize();
}

// Exact port of GetSymbolByIndex (PREVIEW KERNEL 0x40009F68)
// UPGRADED: mods -- GetSymbolByIndex is hookable
inline int32_t GetSymbolByIndex(int32_t mod, int32_t idx) {
    AOM_MOD_HOOK(GetSymbolByIndex, mod, idx);
    const int32_t desc = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<std::uint32_t>(mod))->elfInfo);  // 40009f68
    const int32_t first =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(desc))[0x40 / 4];  // 40009f6c
    const int32_t syms =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(desc))[0x28 / 4];  // 40009f70
    const int32_t strs =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(desc))[0x2C / 4];      // 40009f78
    const int32_t entry = syms + ((idx + first) << 4);                                            // 40009f74/7c/80
    return strs + ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(entry))[0];  // 40009f84 / 8c
}

// Exact port of getModuleSize (PREVIEW KERNEL 0x4000A198)
// UPGRADED: mods -- getModuleSize is hookable
inline int32_t getModuleSize(int32_t obj) {
    AOM_MOD_HOOK(getModuleSize, obj);
    const int32_t desc = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<std::uint32_t>(obj))->elfInfo);  // 4000a198
    return static_cast<int32_t>(
        ps2mem::ps2ptr<const ElfInfoHeader>(static_cast<uint32_t>(desc))->moduleSize);  // 4000a1a0
}

// Exact port of isysFlushModuleObj (PREVIEW KERNEL 0x40009E80)
// UPGRADED: mods -- isysFlushModuleObj is hookable
// The four `jal 0x40003b38` (0x40009EB4/EDC/F28/F3C) are reloc-named iosFree; 0x40008280 is
// isysReleaseModuleSymbols (xff2_import_resolve.h). The loop runs *(sec+0x40) - 1 times.
inline int32_t isysFlushModuleObj(int32_t obj) {
    AOM_MOD_HOOK(isysFlushModuleObj, obj);
    auto w = [](std::uint32_t a) -> std::uint32_t& {
        return *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(a));
    };
    auto freeBlk = [](std::uint32_t a) { iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(a))); };
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
    if ((mo->flags & kIsysModPrelinked) != 0) {  // 40009ea0..a8
        freeBlk(w(mo->elfInfo + 4));        // 40009eb0..b8
        isysReleaseModuleSymbols(obj);      // 40009ebc
        return 0;
    }
    if (mo->undefRelocs != 0) {    // 40009eac (beql delay) / 40009ed0..d4
        freeBlk(mo->undefRelocs);  // 40009edc
        mo->undefRelocCount = 0;   // 40009ee4
    }
    isysReleaseModuleSymbols(obj);         // 40009ee8
    const std::uint32_t sec = mo->elfInfo;  // 40009ef0
    if (sec == 0)
        return 0;                                                   // 40009ef4
    std::int32_t i = static_cast<std::int32_t>(w(sec + 0x40)) - 2;  // 40009efc / 40009f08
    std::uint32_t e = w(sec + 0x30) + 32;                           // 40009f04 / 40009f10
    while (i != -1) {                                               // 40009f0c / 40009f34
        if (w(e + 0x18) != 0) {                                     // 40009f18..1c
            w(e + 0x18) = 0;                                        // 40009f24
            freeBlk(w(e));                                          // 40009f28 (a0 in delay)
        }
        --i;      // 40009f20 / 40009f30
        e += 32;  // 40009f38
    }
    freeBlk(sec);  // 40009f3c
    return 0;      // 40009f48
}

// Exact port of isysModuleObjDestroyCallback (PREVIEW KERNEL 0x4000A480)
// Name invented: not in the binary
// UPGRADED: mods -- isysModuleObjDestroyCallback is hookable
// The module-object destroy word isysCreateModuleObjExisted stores at obj+0x14 (0x4000861C);
// isysDeleteObjManager runs it before freeing the object.  isysFlushModuleObj's body, void.
inline void isysModuleObjDestroyCallback(int32_t obj) {
    AOM_MOD_HOOK(isysModuleObjDestroyCallback, obj);
    auto w = [](std::uint32_t a) -> std::uint32_t& {
        return *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(a));
    };
    auto freeBlk = [](std::uint32_t a) { iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(a))); };
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
    if ((mo->flags & kIsysModPrelinked) != 0) {  // 4000a4a0..a8
        freeBlk(w(mo->elfInfo + 4));        // 4000a4b0..b8
        isysReleaseModuleSymbols(obj);      // 4000a4d4 j
        return;
    }
    if (mo->undefRelocs != 0) {    // 4000a4ac (beql delay) / 4000a4e0..e4
        freeBlk(mo->undefRelocs);  // 4000a4ec
        mo->undefRelocCount = 0;   // 4000a4f4
    }
    isysReleaseModuleSymbols(obj);         // 4000a4f8
    const std::uint32_t sec = mo->elfInfo;  // 4000a500
    if (sec == 0)
        return;                                                     // 4000a504
    std::int32_t i = static_cast<std::int32_t>(w(sec + 0x40)) - 2;  // 4000a50c / 4000a518
    std::uint32_t e = w(sec + 0x30) + 32;                           // 4000a514 / 4000a520
    while (i != -1) {                                               // 4000a51c / 4000a544
        if (w(e + 0x18) != 0) {                                     // 4000a528..2c
            w(e + 0x18) = 0;                                        // 4000a534
            freeBlk(w(e));                                          // 4000a538 (a0 in delay)
        }
        --i;      // 4000a530 / 4000a540
        e += 32;  // 4000a548
    }
    freeBlk(sec);  // 4000a54c
}

// Exact port of isysGetModuleObjMallocSize (PREVIEW KERNEL 0x4000A050):
// UPGRADED: mods -- isysGetModuleObjMallocSize is hookable
inline int32_t isysGetModuleObjMallocSize(int32_t obj) {
    AOM_MOD_HOOK(isysGetModuleObjMallocSize, obj);
    const IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<std::uint32_t>(obj));
    uint32_t flags = mo->flags;
    int32_t headerPtr = static_cast<int32_t>(mo->elfInfo);

    int32_t sizePtr;
    if (flags & kIsysModPrelinked) {
        sizePtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(static_cast<std::uint32_t>(headerPtr))->mallocAnchor);
        sizePtr -= 4;
    } else {
        sizePtr = headerPtr - 4;
    }
    int32_t sizeWord = *::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(sizePtr))));
    return (sizeWord & 0x00FFFFFF) << 2;
}

// Exact port of isysGetSymdefModuleObjNum (PREVIEW KERNEL 0x4000A268)
// UPGRADED: mods -- isysGetSymdefModuleObjNum is hookable
inline int32_t isysGetSymdefModuleObjNum() {
    AOM_MOD_HOOK(isysGetSymdefModuleObjNum);
    int32_t last = 0;                                                                                // 4000a27c
    int32_t n = 0;                                                                                   // 4000a28c
    int32_t cur = isysGroupForFirst(static_cast<std::int32_t>(cell::kernel::symbolDefModuleGroup));  // 4000a268/274/288
    while (cur != 0) {                // 4000a290 / 4000a2a8
        last = cur;                   // 4000a2a4 delay slot: node->obj, folded
        cur = isysGroupForNext(cur);  // 4000a298/2a0
        ++n;                          // 4000a2ac delay slot
    }
    if (last != 0) {             // 4000a2b0
        isysGroupForExit(last);  // 4000a2b4/2b8/2bc
    }
    return n;  // 4000a2c0
}

// Exact port of isysGetUndefModuleObjNum (PREVIEW KERNEL 0x4000A1F8).
// UPGRADED: mods -- isysGetUndefModuleObjNum is hookable
inline int32_t isysGetUndefModuleObjNum() {
    AOM_MOD_HOOK(isysGetUndefModuleObjNum);
    int32_t last = 0;  // 4000a20c
    int32_t n = 0;     // 4000a21c
    int32_t cur =
        isysGroupForFirst(static_cast<std::int32_t>(cell::kernel::needResolveModuleGroup));  // 4000a1f8/204/218
    while (cur != 0) {                                                                       // 4000a220 / 4000a238
        last = cur;                   // 4000a234 delay slot: node->obj, folded
        cur = isysGroupForNext(cur);  // 4000a228/230
        ++n;                          // 4000a23c delay slot
    }
    if (last != 0) {             // 4000a240
        isysGroupForExit(last);  // 4000a244/248/24c
    }
    return n;  // 4000a250
}

// Exact port of isysGetXffEntryPointPreRelocation (PREVIEW KERNEL 0x400094A0)
// UPGRADED: mods -- isysGetXffEntryPointPreRelocation is hookable
inline intptr_t isysGetXffEntryPointPreRelocation(int32_t obj) {
    AOM_MOD_HOOK(isysGetXffEntryPointPreRelocation, obj);
    const std::uint32_t xff = static_cast<std::uint32_t>(obj);  // 400094ac s1 = a0
    auto* hdr = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(xff));

    const std::int32_t sectOff = hdr[0x5C / 4];                                 // 400094d4
    std::int32_t sectCount = hdr[0x40 / 4];                                     // 400094d8
    const std::uint32_t sectTable = xff + static_cast<std::uint32_t>(sectOff);  // 400094dc
    hdr[0x30 / 4] = static_cast<std::int32_t>(sectTable);                       // 400094e4

    std::uint32_t sec = sectTable + 0x20;    // 400094ec &sect[1]
    for (std::int32_t i = 1; i < sectCount;  // 400094e0/e8, 95b4/b8
         sectCount = hdr[0x40 / 4],          // 9544/954c/9568/9590/95ac
         ++i,                                // 400095b0
         sec += 0x20) {                      // 400095bc
        auto* s = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(sec));

        const std::int32_t offsRel = s[0x1C / 4];                                            // 40009510
        const std::int32_t size = s[0x08 / 4];                                               // 40009514
        s[0x04 / 4] = static_cast<std::int32_t>(xff + static_cast<std::uint32_t>(offsRel));  // 40009518 / 40009520
        if (size == 0)
            continue;  // 4000951c

        const std::uint32_t type = static_cast<std::uint32_t>(s[0x10 / 4]);  // 40009524
        if (type == 8u) {                                                    // 40009528
            iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strDldEntryInBss)),
                s[0x0C / 4]);  // 400095a0/a4/a8
            continue;
        }
        if (type >= 9u) {  // 4000952c / 40009530
            if (type != 0x7FFFF420u)
                continue;         // 40009548 bnel
        } else if (type != 1u) {  // 40009538 beql
            continue;             // 40009540
        }

        const std::int32_t flags = s[0x14 / 4];  // 4000953c / 40009550
        if (flags != 0) {                        // 40009554 beql
            iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::kernel::strDldEntryInForcedAlloc)));                    // 4000955c/60
            continue;                                                                                    // 40009564
        }

        const std::int32_t align = s[0x0C / 4];    // 40009558 delay slot
        const std::int32_t secAddr = s[0x04 / 4];  // 40009570 RE-READ
        if ((secAddr & (align - 1)) != 0) {        // 40009574/78/7c
            iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strDldEntryMisaligned)),
                align);                  // 40009584/88
            continue;                    // 4000958c
        }

        const std::int32_t entryOff = hdr[0x4C / 4];       // 40009580 delay slot
        return static_cast<intptr_t>(secAddr + entryOff);  // 4000959c / 400095c4
    }
    return 0;  // 400095c0
}

// Exact port of isysGetXffWorkSize (PREVIEW KERNEL 0x40009FF8):
// UPGRADED: mods -- isysGetXffWorkSize is hookable
inline int32_t isysGetXffWorkSize(int32_t obj) {
    AOM_MOD_HOOK(isysGetXffWorkSize, obj);
    if (obj == 0)
        return 0;
    auto* p = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj));
    int sectionCount = p[0x0C];
    int numSections = (sectionCount != 0) ? sectionCount + 1 : 2;
    auto* pw = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(obj));
    int headerEntries = pw[0x1C / 4];
    int totalEntries = pw[0x24 / 4];
    int dataEntries = totalEntries - headerEntries - numSections;
    if (dataEntries <= 0)
        return 0;
    return dataEntries * 16 + 51;
}

// Exact port of isysInitModuleObjExisted (PREVIEW KERNEL 0x40009CC0)
// UPGRADED: mods -- isysInitModuleObjExisted is hookable
// The section placement and relocation happen inside isysPlaceModuleObj's boot-ELF callees, not here.
inline int32_t isysInitModuleObjExisted(int32_t obj, int32_t xffData, int32_t addSymbolDefGroup,
                                        int32_t addNeedResolveGroup, int32_t setupSymbols, int32_t partition) {
    AOM_MOD_HOOK(isysInitModuleObjExisted, obj, xffData, addSymbolDefGroup, addNeedResolveGroup, setupSymbols,
                 partition);
    auto W = [](int32_t base, uint32_t off) -> int32_t& {
        return *ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(base) + off);
    };

    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
    mo->flags &= ~kIsysModSymbolsRegistered;  // 40009d18..2c
    const int32_t info = static_cast<int32_t>(reinterpret_cast<uintptr_t>(isysPlaceModuleObj(
        xffData, obj, static_cast<int32_t>(mo->header.partition),
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::allocVarSize)),
        static_cast<int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::destroyAndReturnZero)),
        ::gamecore::DldSysUndefSymbol,  // *(DldSysUndefSymbol)
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::printfNoop)),
        partition)));  // 40009d40

    const uint32_t f = mo->flags;                                                        // 40009d50
    const int32_t savedTop = (info != 0) ? (static_cast<int32_t>(f) >> 31) : 0;          // 40009d54
    const int32_t desc = (info != 0) ? info : xffData;                                   // 40009d58/60
    mo->entry = static_cast<uint32_t>((info != 0) ? W(info, 0x00) : W(xffData, 0x10));   // 40009d68/70
    mo->elfInfo = static_cast<uint32_t>(desc);                                           // 40009da8
    mo->flags = ((f & ~kIsysModSymbolsRegistered & ~kIsysModPrelinked) | (static_cast<uint32_t>(info != 0) << 30)) &
                ~kIsysModRelocated;  // 40009db0

    if (info == 0) {  // 40009dac
        if (W(desc, 0x24) != 0 && addSymbolDefGroup != 0)
            isysAddGroupWithLinkParam(obj, static_cast<int32_t>(cell::kernel::symbolDefModuleGroup), 0, 0);  // 40009dd4
        if (W(desc, 0x1C) != 0 && addNeedResolveGroup != 0)
            isysAddGroupWithLinkParam(obj, static_cast<int32_t>(cell::kernel::needResolveModuleGroup), 0,
                                      0);  // 40009dfc
        if (setupSymbols != 0)
            registerModuleExportSymbols(obj, static_cast<int32_t>(mo->header.partition));    // 40009e10
        isysCollectUndefSymbols(obj + 0x30, static_cast<int32_t>(::kernel::rootPtn), desc);  // 40009e24
    } else {
        mo->flags = (mo->flags & ~kIsysModSymbolsRegistered) | (static_cast<uint32_t>(savedTop) << 31);  // 40009e34..48
    }
    return obj;
}

// Exact port of isysCreateModuleObjExisted (PREVIEW KERNEL 0x40008570)
// isysInitModuleObjExisted above, after creating the 0x38-byte object itself.  setupSymbols (t1)
// also selects the symbol-table work area added to the object's size (400085B0..40008604).
// UPGRADED: mods -- isysCreateModuleObjExisted is hookable
inline int32_t isysCreateModuleObjExisted(int32_t xffData, int32_t workSize, int32_t partition,
                                          int32_t addSymbolDefGroup, int32_t addNeedResolveGroup, int32_t setupSymbols,
                                          int32_t linkPartition) {
    AOM_MOD_HOOK(isysCreateModuleObjExisted, xffData, workSize, partition, addSymbolDefGroup, addNeedResolveGroup,
                 setupSymbols, linkPartition);
    auto W = [](int32_t base, uint32_t off) -> int32_t& {
        return *ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(base) + off);
    };

    int32_t size = workSize;  // 400085a8
    if (setupSymbols != 0) {  // 400085b0
        const uint32_t b = ps2mem::ps2ptr<const ElfInfoHeader>(static_cast<uint32_t>(xffData))->lastLocalSymbol;
        const int32_t skip = (b != 0) ? static_cast<int32_t>(b) + 1 : 2;  // 400085b8..c4
        const int32_t undef = W(xffData, 0x1C);                           // 400085cc
        const int32_t rest = W(xffData, 0x24) - undef - skip;             // 400085c8..d4
        const int32_t a = (rest != 0) ? (rest << 4) + 51 : 0;             // 400085d8..e8
        size = ((undef != 0) ? a + (undef << 4) + 51 : a) + workSize;     // 400085ec..604
    }
    const int32_t obj = _isysCreateObj(partition, ::kernel::kIsysModuleObj, 0x38, size,
                                       static_cast<int32_t>(::kernel::name_registry::handleOf(
                                           ::kernel::name_registry::fn::kernel::isysModuleObjDestroyCallback)),
                                       4);  // 4000861c

    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
    mo->flags &= ~kIsysModSymbolsRegistered;  // 40008630..48
    const int32_t info = static_cast<int32_t>(reinterpret_cast<uintptr_t>(isysPlaceModuleObj(
        xffData, obj, static_cast<int32_t>(mo->header.partition),
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::allocVarSize)),
        static_cast<int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::destroyAndReturnZero)),
        ::gamecore::DldSysUndefSymbol,  // *(DldSysUndefSymbol)
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::printfNoop)),
        linkPartition)));  // 40008668

    const uint32_t f = mo->flags;                                                        // 40008678
    const int32_t savedTop = (info != 0) ? (static_cast<int32_t>(f) >> 31) : 0;          // 4000867c
    const int32_t desc = (info != 0) ? info : xffData;                                   // 40008680/88
    mo->entry = static_cast<uint32_t>((info != 0) ? W(info, 0x00) : W(xffData, 0x10));   // 40008690/98
    mo->elfInfo = static_cast<uint32_t>(desc);                                           // 400086d0
    mo->flags = ((f & ~kIsysModSymbolsRegistered & ~kIsysModPrelinked) | (static_cast<uint32_t>(info != 0) << 30)) &
                ~kIsysModRelocated;  // 400086d8

    if (info == 0) {  // 400086d4
        if (W(desc, 0x24) != 0 && addSymbolDefGroup != 0)
            isysAddGroupWithLinkParam(obj, static_cast<int32_t>(cell::kernel::symbolDefModuleGroup), 0, 0);  // 400086fc
        if (W(desc, 0x1C) != 0 && addNeedResolveGroup != 0)
            isysAddGroupWithLinkParam(obj, static_cast<int32_t>(cell::kernel::needResolveModuleGroup), 0,
                                      0);  // 40008724
        if (setupSymbols != 0)
            registerModuleExportSymbols(obj, static_cast<int32_t>(mo->header.partition));    // 40008738
        isysCollectUndefSymbols(obj + 0x30, static_cast<int32_t>(::kernel::rootPtn), desc);  // 4000874c
    } else {
        mo->flags = (mo->flags & ~kIsysModSymbolsRegistered) | (static_cast<uint32_t>(savedTop) << 31);  // 4000875c..70
    }
    return obj;
}

// Exact port of isysRelocateModuleObj (PREVIEW KERNEL 0x40009F90) — DRIVER.
// UPGRADED: mods -- isysRelocateModuleObj is hookable
inline void isysRelocateModuleObj(int32_t obj) {
    AOM_MOD_HOOK(isysRelocateModuleObj, obj);
    if (obj == 0)
        return;
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
    uint32_t flags = mo->flags;
    if (flags & kIsysModRelocated) {
        // Already relocated once — PS2 tail-calls relocWorker(obj, a1=0)
        // = the DISPATCH pass (walk reloc sections, apply records).
        relocWorkerModuleObj(obj, false);
        return;
    }
    // First relocation — PS2 calls relocWorker(obj, a1=1) = the PREPARE pass
    // (relocPrepare + clear per-symbol flags), then SETS the flag.
    relocWorkerModuleObj(obj, true);
    flags = mo->flags;
    mo->flags = flags | kIsysModRelocated;
}

// Exact port of isysRemoveModuleObjGroup (PREVIEW KERNEL 0x40009A78)
// UPGRADED: mods -- isysRemoveModuleObjGroup is hookable
inline void isysRemoveModuleObjGroup(int32_t obj) {
    AOM_MOD_HOOK(isysRemoveModuleObjGroup, obj);
    const IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<std::uint32_t>(obj));
    int32_t desc = static_cast<int32_t>(mo->elfInfo);                                             // 40009a88
    if (::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(desc))[0x24 / 4] != 0) {     // 40009a8c / 40009a90
        _isysDeleteGroup(obj, static_cast<std::int32_t>(cell::kernel::symbolDefModuleGroup), 0);  // 40009a9c
        desc = static_cast<int32_t>(mo->elfInfo);                                                 // 40009aa4 (reload)
    }
    if (::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(desc))[0x1C / 4] != 0)  // 40009aa8 / 40009aac
        _isysDeleteGroup(obj, static_cast<std::int32_t>(cell::kernel::needResolveModuleGroup),
                         0);  // 40009ac8 (tail call)
}

// Exact port of isysResolveAllModuleObjHasUndefSymbol (PREVIEW KERNEL 0x400087A8)
// UPGRADED: mods -- isysResolveAllModuleObjHasUndefSymbol is hookable
// The host group walk returns the object where the binary returns the node (isysGroupForFirst).
inline int32_t isysResolveAllModuleObjHasUndefSymbol() {
    AOM_MOD_HOOK(isysResolveAllModuleObjHasUndefSymbol);
    iosGetTCount();                                                                                    // 400087c0
    int32_t obj = isysGroupForFirst(static_cast<std::int32_t>(cell::kernel::needResolveModuleGroup));  // 400087d0
    int32_t last = 0;   // 400087c4: s0 = 0
    while (obj != 0) {  // 400087dc / 40008864
        last = obj;
        iosResetCpuRapCounter(2);                             // 400087f0
        int32_t resolved = isysResolveImports(obj, 0, 0, 0);  // 400087f8
        iosGetCpuRapCountPar1Int();                           // 40008800
        IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
        uint32_t flags = mo->flags;       // 40008808
        if (flags & kIsysModRelocated) {  // 40008810 / 40008814
            if (resolved != 0)
                relocWorkerModuleObj(obj, false);  // 4000881c / 40008824
        } else {
            relocWorkerModuleObj(obj, true);            // 40008838 (a1 = 1, delay slot)
            mo->flags = mo->flags | kIsysModRelocated;  // 40008840-40008848
        }
        iosGetCpuRapCountPar1Int();   // 4000884c
        obj = isysGroupForNext(obj);  // 40008858
    }
    if (last != 0)
        isysGroupForExit(last);  // 4000886c / 40008874
    return 1;                    // 40008880
}

// Exact port of isysResolveAllModuleObjOfGroup (PREVIEW KERNEL 0x4000A670) -- 60 instructions.
// UPGRADED: mods -- isysResolveAllModuleObjOfGroup is hookable
// Same loop as isysResolveAllModuleObjHasUndefSymbol above, but takes the group as an argument
// and returns the count.
inline int32_t isysResolveAllModuleObjOfGroup(int32_t grp) {
    AOM_MOD_HOOK(isysResolveAllModuleObjOfGroup, grp);
    int32_t obj = isysGroupForFirst(grp);  // 4000a694 (a0 = caller's group)
    int32_t last = 0;                      // 4000a67c: s0 = 0
    int32_t count = 0;                     // 4000a698: s4 = 0
    while (obj != 0) {                     // 4000a6a0 / 4000a724
        last = obj;
        iosResetCpuRapCounter(2);                             // 4000a6b0
        int32_t resolved = isysResolveImports(obj, 0, 0, 0);  // 4000a6b8
        iosGetCpuRapCountPar1Int();                           // 4000a6c0
        IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj));
        uint32_t flags = mo->flags;       // 4000a6c8
        if (flags & kIsysModRelocated) {  // 4000a6d0 / 4000a6d4
            if (resolved != 0)
                relocWorkerModuleObj(obj, false);  // 4000a6dc / 4000a6e4
        } else {
            relocWorkerModuleObj(obj, true);            // 4000a6f8 (a1 = 1, delay slot)
            mo->flags = mo->flags | kIsysModRelocated;  // 4000a700-4000a708
        }
        iosGetCpuRapCountPar1Int();   // 4000a70c
        ++count;                      // 4000a710 (delay slot: s4++)
        obj = isysGroupForNext(obj);  // 4000a718
    }
    if (last != 0)
        isysGroupForExit(last);  // 4000a72c / 4000a734
    return count;                // 4000a73c
}

// Exact port of isysResolveOneModuleObj (PREVIEW KERNEL 0x40009AE0)
// UPGRADED: mods -- isysResolveOneModuleObj is hookable
// The loop body of isysResolveAllModuleObjHasUndefSymbol above, for one data module.
inline int32_t isysResolveOneModuleObj(int32_t obj) {
    AOM_MOD_HOOK(isysResolveOneModuleObj, obj);
    iosResetCpuRapCounter(2);                                   // 40009afc
    const int32_t resolved = isysResolveImports(obj, 0, 0, 0);  // 40009b04
    iosGetCpuRapCountPar1Int();                                 // 40009b0c
    uint32_t& flags = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(obj))->flags;
    if (flags & kIsysModRelocated) {  // 40009b20
        if (resolved != 0)
            relocWorkerModuleObj(obj, false);  // 40009b30
    } else {
        relocWorkerModuleObj(obj, true);  // 40009b40
        flags |= kIsysModRelocated;       // 40009b48..50
    }
    iosGetCpuRapCountPar1Int();  // 40009b54
    return resolved;             // 40009b5c
}

// Exact port of isysDumpExecutableModules (PREVIEW KERNEL 0x400098A0)
// UPGRADED: mods -- isysDumpExecutableModules is hookable
inline void isysDumpExecutableModules() {
    AOM_MOD_HOOK(isysDumpExecutableModules);
    int32_t last = 0;                                                                                 // 400098bc
    int32_t cur = isysGroupForFirst(static_cast<std::int32_t>(cell::kernel::executableModuleGroup));  // 400098a0/a8/b8
    while (cur != 0) {                // 400098c0 / 400098d4
        last = cur;                   // 400098d0 delay slot: node->obj, folded above
        cur = isysGroupForNext(cur);  // 400098c8/cc
    }
    if (last != 0) {             // 400098dc
        isysGroupForExit(last);  // 400098e0/ec/f0
    }
}

}  // namespace kernel
