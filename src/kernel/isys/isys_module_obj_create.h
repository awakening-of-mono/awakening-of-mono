#pragma once
#include <cstdint>
#include <cstring>
#include "isys_register_resolved_symbol.h"
#include "isys_module_obj_place.h"
#include "isys_module_obj_struct.h"
#include "../memory/ios_malloc.h"  // for iosMallocAlign canonical signature
#include "../memory/ps2_memory.h"

namespace kernel {

void isysCollectUndefSymbols(std::int32_t, std::int32_t, std::int32_t);

// Exact port of isysInitModuleObj (PREVIEW KERNEL 0x40008AF0)
// Name invented: not in the binary
// UPGRADED: mods -- isysInitModuleObj is hookable
inline std::int32_t isysInitModuleObj(std::int32_t outObj, std::int32_t nameStr, std::int32_t inObj) {
    AOM_MOD_HOOK(isysInitModuleObj, outObj, nameStr, inObj);
    // Register variables declared once at function scope
    std::uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7, t0, undefSymbol, t2, t3, t4;
    std::int32_t s0, placedElfInfo, elfInfoAddr, s3, s4, registeredBit;

    // Prologue: 64-byte stack frame (0x40008AF0-0x40008B28)
    s0 = outObj;
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s0));
    s4 = nameStr;
    s3 = inObj;
    registeredBit = 0;

    v1 = mo->flags;

    a2 = mo->header.partition;

    v1 = v1 & ~kIsysModSymbolsRegistered;

    mo->flags = v1;

    a2 = mo->header.partition;
    undefSymbol = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::kernel::DldSysUndefSymbol));
    v0 = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(isysPlaceModuleObj(
        s3,                             // a0
        s0,                             // a1
        static_cast<std::int32_t>(a2),  // a2
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::kernel::allocVarSize)),  // a3: HI16 0x10000 + LO16 sext(0xA338)
        static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::alloc64Bytes)),  // t0
        static_cast<std::int32_t>(undefSymbol),                                                     // t1
        static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::printfNoop)),  // t2
        0                                                                                         // t3
        )));

    placedElfInfo = static_cast<std::int32_t>(v0);

    if (placedElfInfo != 0) {
        a0 = mo->flags;

        registeredBit = static_cast<std::int32_t>(a0) >> 31;
    }

    elfInfoAddr = s3;

    if (placedElfInfo != 0) {
        elfInfoAddr = placedElfInfo;

        a2 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(placedElfInfo + 0));
    } else {
        a2 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s3 + 16));
    }

    // 0x40008BA4-0x40008BC4: Build and apply flags
    a0 = mo->flags;
    a1 = (placedElfInfo != 0) ? 1u : 0u;
    v0 = a0 & ~kIsysModSymbolsRegistered;  // Clear bit 31
    v0 = v0 & ~kIsysModPrelinked;          // Clear bit 30
    a0 = a1 << 30;                         // Shift flag to bit 30
    v0 = v0 | a0;                          // Set bit 30 if placedElfInfo != 0
    v0 = v0 & ~kIsysModRelocated;          // Clear bit 29

    mo->entry = a2;

    mo->elfInfo = static_cast<std::uint32_t>(elfInfoAddr);

    mo->flags = v0;

    if (a1 == 0) {
        // placedElfInfo was zero, so elfInfoAddr is a2_inObj

        v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(elfInfoAddr + 36));

        if (v0 != 0) {
            // 0x40008BE0-0x40008BEC: jal isysAddGroupWithLinkParam(s0, 0x40032F80, 0, 0)
            a0 = static_cast<std::uint32_t>(s0);
            a1 = cell::kernel::symbolDefModuleGroup;  // truetarget from reloc
            a2 = 0;
            a3 = 0;
            isysAddGroupWithLinkParam(a0, a1, a2, a3);
        }

        v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(elfInfoAddr + 28));

        if (v0 != 0) {
            // 0x40008C00-0x40008C0C: jal isysAddGroupWithLinkParam(s0, 0x40032F78, 0, 0)
            a0 = static_cast<std::uint32_t>(s0);
            a1 = cell::kernel::needResolveModuleGroup;  // truetarget from reloc
            a2 = 0;
            a3 = 0;
            isysAddGroupWithLinkParam(a0, a1, a2, a3);
        }

        a1 = mo->header.partition;

        registerModuleExportSymbols(s0, static_cast<std::int32_t>(a1));

        // 0x40008C20-0x40008C30: jal isysCollectUndefSymbols(s0+48, 0x40032D38, s2)
        a0 = static_cast<std::uint32_t>(s0 + 48);
        a1 = ::kernel::rootPtn;  // rootPtn
        a2 = static_cast<std::uint32_t>(elfInfoAddr);
        isysCollectUndefSymbols(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                                static_cast<std::int32_t>(a2));
    }

    if (placedElfInfo != 0) {
        v0 = mo->flags;

        a0 = static_cast<std::uint32_t>(registeredBit) << 31;

        v0 = v0 & ~kIsysModSymbolsRegistered;

        v0 = v0 | a0;

        mo->flags = v0;
    }

    if (s4 != 0) {
        a0 = static_cast<std::uint32_t>(s4);
        v0 = static_cast<std::uint32_t>(strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(s4))));

        a0 = mo->header.partition;

        a1 = v0 + 1;

        a2 = 1;
        v0 = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(iosMallocAlign(static_cast<Partition>(a0), a1, a2)));

        mo->name = v0;

        a0 = v0;
        a1 = static_cast<std::uint32_t>(s4);
        strcpy(::kernel::ps2mem::ps2ptr<char>(a0), ::kernel::ps2mem::ps2ptr<const char>(a1));
    } else {
        v1 = isysDefaultModuleName();

        mo->name = v1;
    }

    // 0x40008C98-0x40008CAC: jal isysAddGroupWithLinkParam(s0, 0x40032F70, 0, 0)
    a0 = static_cast<std::uint32_t>(s0);
    a1 = cell::kernel::executableModuleGroup;  // truetarget from reloc
    a2 = 0;
    a3 = 0;
    isysAddGroupWithLinkParam(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                              static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3));

    mo->allocSize = 0;

    v0 = 1;

    return static_cast<std::int32_t>(v0);
}

// Exact port of isysCreateModuleObj (PREVIEW KERNEL 0x40008E10)
// Name invented: not in the binary
// UPGRADED: mods -- isysCreateModuleObj is hookable
inline std::int32_t isysCreateModuleObj(std::int32_t nameStr, std::int32_t descObj, std::int32_t partition) {
    AOM_MOD_HOOK(isysCreateModuleObj, nameStr, descObj, partition);
    // Register variables declared once at function scope
    std::uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7, t0, t1, t2, t3, t4;
    std::int32_t s0, s1, s2, s3;

    // Prologue: 48-byte stack frame (0x40008E10-0x40008E30)
    s1 = descObj;
    s2 = nameStr;
    s3 = partition;

    v0 = *::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<uint32_t>(s1 + 12));

    v1 = (v0 != 0) ? (v0 + 1) : 2;

    v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 36));

    a0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 28));

    v0 = v0 - a0;

    v0 = v0 - v1;

    a3 = 0;
    if (v0 != 0) {
        v0 = v0 << 4;

        a3 = v0 + 0x33u;
    }

    if (a0 != 0) {
        v0 = a0 << 4;

        v0 = a3 + v0;

        s0 = static_cast<std::int32_t>(v0 + 0x33u);
    } else {
        s0 = static_cast<std::int32_t>(a3);
    }

    a0 = static_cast<std::uint32_t>(s2);
    v0 = static_cast<std::uint32_t>(strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(s2))));

    v0 = v0 + static_cast<std::uint32_t>(s0);

    // 0x40008E94-0x40008EA8: Set up args for _isysCreateObj
    a0 = static_cast<std::uint32_t>(s3);  // partition
    a1 = 2;                               // type
    a2 = 64;                              // baseSize (0x40)
    a3 = v0 + 1;                          // dataSize = strlen + s0 + 1
    t0 = 0;                               // flags (arg 5)
    t1 = 4;                               // alignment (arg 6)

    v0 = static_cast<std::uint32_t>(_isysCreateObj(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                                                   static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3),
                                                   static_cast<std::int32_t>(t0), static_cast<std::int32_t>(t1)));

    a1 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 16));

    s0 = static_cast<std::int32_t>(v0);
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(v0);

    // 0x40008EB8-0x40008EE4: Initialize object flags
    // Build 0x7FFFFFFF mask
    v0 = ~kIsysModSymbolsRegistered;

    v1 = mo->flags;

    mo->entry = a1;

    v1 = v1 & v0;

    // Build 0xBFFFFFFF mask
    a0 = ~kIsysModPrelinked;

    // Build 0xDFFFFFFF mask
    v0 = ~kIsysModRelocated;

    v1 = v1 & a0;

    mo->elfInfo = static_cast<std::uint32_t>(s1);

    v1 = v1 & v0;

    mo->flags = v1;

    v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 36));

    if (v0 != 0) {
        // 0x40008EF0-0x40008F04: jal isysAddGroupWithLinkParam(s0, 0x40032F80, 0, 0)
        a0 = static_cast<std::uint32_t>(s0);
        a1 = cell::kernel::symbolDefModuleGroup;  // truetarget from reloc
        a2 = 0;
        a3 = 0;
        isysAddGroupWithLinkParam(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                                  static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3));
    }

    v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 28));

    if (v0 != 0) {
        // 0x40008F14-0x40008F24: jal isysAddGroupWithLinkParam(s0, 0x40032F78, 0, 0)
        a0 = static_cast<std::uint32_t>(s0);
        a1 = cell::kernel::needResolveModuleGroup;  // truetarget from reloc
        a2 = 0;
        a3 = 0;
        isysAddGroupWithLinkParam(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                                  static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3));
    }

    a1 = mo->header.partition;

    registerModuleExportSymbols(s0, static_cast<std::int32_t>(a1));

    // 0x40008F34-0x40008F44: jal isysCollectUndefSymbols(s0+48, 0x40032D38, s1)
    a0 = static_cast<std::uint32_t>(s0 + 48);
    a1 = ::kernel::rootPtn;  // rootPtn
    a2 = static_cast<std::uint32_t>(s1);
    isysCollectUndefSymbols(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                            static_cast<std::int32_t>(a2));

    if (s2 != 0) {
        a0 = static_cast<std::uint32_t>(s2);
        v0 = static_cast<std::uint32_t>(strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(s2))));

        a0 = mo->header.partition;

        a1 = v0 + 1;

        a2 = 1;
        v0 = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(iosMallocAlign(static_cast<Partition>(a0), a1, a2)));

        mo->name = v0;

        a0 = v0;
        a1 = static_cast<std::uint32_t>(s2);
        strcpy(::kernel::ps2mem::ps2ptr<char>(a0), ::kernel::ps2mem::ps2ptr<const char>(a1));
    } else {
        v1 = isysDefaultModuleName();

        mo->name = v1;
    }

    // 0x40008F88-0x40008F9C: jal isysAddGroupWithLinkParam(s0, 0x40032F70, 0, 0)
    a0 = static_cast<std::uint32_t>(s0);
    a1 = cell::kernel::executableModuleGroup;  // truetarget from reloc
    a2 = 0;
    a3 = 0;
    isysAddGroupWithLinkParam(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                              static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3));

    mo->allocSize = 0;

    // Epilogue and return (0x40008FA4-0x40008FC0)
    v0 = static_cast<std::uint32_t>(s0);

    return static_cast<std::int32_t>(v0);
}

}  // namespace kernel
