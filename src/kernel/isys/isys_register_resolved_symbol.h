#pragma once
#include <cstdint>
#include <cstring>
#include "../memory/ios_malloc.h"  // canonical iosMallocAlign(Partition, size_t, size_t)
#include "strhash_resolve.h"       // AddStrHashKey
#include "isys_module_obj_struct.h"
#include "../memory/ps2_memory.h"

namespace kernel {

// Exact port of registerModuleExportSymbols (PREVIEW KERNEL 0x40007AE0):
// Name invented: not in the binary
// UPGRADED: mods -- registerModuleExportSymbols is hookable
inline void registerModuleExportSymbols(std::int32_t obj, std::int32_t partition) {
    AOM_MOD_HOOK(registerModuleExportSymbols, obj, partition);
    // Register variables declared once at function scope
    std::uint32_t v0, v1, a0, a1, a2, a3, a4, keyArrayBytes, a6;
    std::int32_t s0, s1, s2, s3, s4, s5, symbolNamesBase, s7;
    std::uint32_t s8;

    // Prologue: save a0 to s5, a1 to this frame's 0(sp)
    s5 = static_cast<std::uint32_t>(obj);
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s5));
    const std::uint32_t stackPartition = static_cast<std::uint32_t>(partition);  // 40007aec

    // Load descriptor from object
    s4 = mo->elfInfo;

    // Load fields from descriptor
    v0 = *::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<uint32_t>(s4 + 12));
    symbolNamesBase =
        static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 44)));

    // Calculate count value: if field+12 is 0, use 2, else use (field+12)+1
    if (v0 == 0) {
        a1 = 2;
    } else {
        a1 = v0 + 1;
    }

    // Calculate size needed: (field+36 - field+28 - count)
    v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 36));
    v1 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 28));
    v0 = v0 - v1;
    v0 = v0 - a1;

    // If size is 0, skip first array allocation
    if (v0 == 0) {
        mo->symbolKeys = 0;
        s3 = 0;
        s1 = 0;
        s2 = 0;
    } else {
        // Allocate first array: size * 16 bytes, 4-byte aligned
        a0 = stackPartition;
        keyArrayBytes = v0 << 4;
        a2 = 4;  // alignment

        v0 = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(iosMallocAlign(static_cast<Partition>(a0), keyArrayBytes, a2)));

        s3 = static_cast<std::int32_t>(v0);
        mo->symbolKeys = v0;
        s1 = s3;

        // Recalculate count for loop
        v0 = *::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<uint32_t>(s4 + 12));
        if (v0 == 0) {
            a2 = 2;
        } else {
            a2 = v0 + 1;
        }

        // Calculate loop bounds
        v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 36));
        a1 = a2 << 4;
        v1 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 40));
        a0 = static_cast<std::uint32_t>(-1);
        s2 = static_cast<std::int32_t>(v0 - a2 - 1);
        s0 = static_cast<std::int32_t>(v1 + a1);

        // Loop through entries if s2 >= 0
        if (s2 != static_cast<std::int32_t>(a0)) {
            s7 = -1;

            do {
                // Read entry at s0+14
                v0 = ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(s0))->sectionIndex;

                if (v0 == 0) {
                    s2 = s2 - 1;
                    s0 = s0 + 16;
                    continue;
                } else {
                    // Entry has data
                    v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(s0 + 0));
                    v0 = symbolNamesBase + v0;
                    v1 = *::kernel::ps2mem::ps2ptr<std::int8_t>(static_cast<std::uint32_t>(v0 + 0));

                    if (v1 == 0) {
                        // String is empty
                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(s1))->symbol = 0;
                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(s1))->firstImport = 0;
                    } else {
                        // Hash the string
                        a0 = v0;
                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(s1))->symbol =
                            static_cast<std::uint32_t>(s0);

                        v0 = MakeStrHashValue(reinterpret_cast<const char*>(
                            static_cast<std::uintptr_t>(a0)));  // 40007bb8 R_MIPS_26 'MakeStrHashValue'
                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(s1))->strHashValue = v0;

                        a0 = cell::kernel::
                            symbolHash;  // gSymbolHash: lui 0x0001 / -8616 against sect 11 (.bss 0x40036C40)
                        a1 = s1;
                        AddStrHashKey(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1));

                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(s1))->firstImport = 0;
                    }
                }

                s1 = s1 + 16;
                s2 = s2 - 1;
                s0 = s0 + 16;
            } while (s2 != s7);
        }

        // Update object flags
        a0 = mo->flags;
        v1 = (s1 - s3) >> 4;
        v0 = kIsysModSymbolCountMask;
        v1 = v1 & v0;
        a1 = kIsysModFlagMask;
        a0 = a0 & a1;
        a0 = a0 | v1;
        mo->flags = a0;
    }

    // Second array allocation
    s2 = static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 28)));

    if (s2 == 0) {
        mo->importRecords = 0;
    } else {
        // Allocate second array
        a0 = stackPartition;
        a1 = s2 << 4;
        a2 = 4;
        s2 = s2 - 1;

        v0 = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            iosMallocAlign(static_cast<Partition>(a0), static_cast<std::uint32_t>(a1), a2)));

        v1 = static_cast<std::uint32_t>(-1);
        mo->importRecords = v0;
        s1 = static_cast<std::int32_t>(v0);
        s3 = static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 32)));

        if (s2 != static_cast<std::int32_t>(v1)) {
            s4 = static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s4 + 40)));
            s8 = 1;
            s7 = -1;

            do {
                s0 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<uint32_t>(s3));
                s3 = s3 + 4;
                s2 = s2 - 1;
                s0 = s0 << 4;
                s0 = s4 + s0;

                a0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(s0 + 0));
                a0 = symbolNamesBase + a0;
                v0 = MakeStrHashValue(reinterpret_cast<const char*>(
                    static_cast<std::uintptr_t>(a0)));  // 40007c78 R_MIPS_26 'MakeStrHashValue'

                *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 12)) = 0;
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 0)) = v0;
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 8)) = 0;
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<uint32_t>(s1 + 4)) =
                    static_cast<std::uint32_t>(s0);
                s1 = s1 + 16;
                ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(s0))->other =
                    static_cast<std::uint8_t>(s8);
            } while (s2 != s7);
        }
    }

    // Set final flag bit
    v0 = mo->flags;
    v1 = kIsysModSymbolsRegistered;
    v0 = v0 | v1;
    mo->flags = v0;
}

}  // namespace kernel
