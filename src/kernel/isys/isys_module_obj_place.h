#pragma once
#include <cstdint>
#include <cstring>
#include "../memory/ios_malloc.h"  // for iosMallocAlign canonical signature
#include "xff2_reloc.h"            // the boot-ELF linker callees; global scope, it opens namespace kernel
#include "isys_module_obj_struct.h"
#include "../memory/ps2_memory.h"

namespace kernel {

inline void registerModuleExportSymbols(std::int32_t obj, std::int32_t partition);
inline void iosFree(void* ptr);

// Exact port of isysFreeModuleObj (PREVIEW KERNEL 0x4000A3F0)
// Name invented: not in the binary
// UPGRADED: mods -- isysFreeModuleObj is hookable
// Cleanup function for isys objects. Iterates through object entries,
// frees any allocated resources, then frees the object itself.
// Returns the original object pointer.
inline std::uint32_t isysFreeModuleObj(std::int32_t obj) {
    AOM_MOD_HOOK(isysFreeModuleObj, obj);
    std::int32_t s2 = obj;

    if (s2 != 0) {
        const ElfInfoHeader* const hdr = ps2mem::ps2ptr<ElfInfoHeader>(static_cast<std::uint32_t>(s2));
        std::uint32_t v0 = hdr->sectionCount;
        std::uint32_t sectionsAddr = hdr->sections;
        std::int32_t sectionsLeft = static_cast<std::int32_t>(v0) - 2;
        std::uint32_t a0 = static_cast<std::uint32_t>(-1);

        if (sectionsLeft != static_cast<std::int32_t>(a0)) {
            ElfInfoSection* section = ps2mem::ps2ptr<ElfInfoSection>(sectionsAddr) + 1;
            std::int32_t s3 = -1;

            do {
                v0 = section->placement;

                if (v0 != 0) {
                    section->placement = 0;
                    std::uint32_t resource = section->addr;
                    iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(resource)));
                    sectionsLeft = sectionsLeft - 1;
                } else {
                    sectionsLeft = sectionsLeft - 1;
                }

                ++section;
            } while (sectionsLeft != s3);
        }

        // Free the object itself
        iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(s2)));
    }

    // Return original pointer
    return static_cast<std::uint32_t>(s2);
}

// Exact port of printfNoop (PREVIEW KERNEL 0x40007938), unnamed FUN_40007938
// Name invented: not in the binary
// The linker's print callback, compiled out: the body only spills a1-t3 / f12-f19 to its varargs
// save area and returns 0 (0x4000793C daddu v0,zero,zero).
inline std::int32_t printfNoop(const char* /*fmt*/, ...) {
    return 0;
}

// Exact port of allocVarSize (PREVIEW KERNEL 0x4000A338), unnamed FUN_4000a338
// Name invented: not in the binary
// The linker's alloc callback for the root partition; 0x40032F60 counts the bytes it hands out.
inline void* allocVarSize(std::uint32_t size, std::uint32_t align) {
    void* const p = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), size, align);  // rootPtn
    reinterpret_cast<std::uint32_t&>(execModuleSize()) += size;
    return p;
}

// Exact port of alloc64Bytes (PREVIEW KERNEL 0x4000A380), unnamed FUN_4000a380
// Name invented: not in the binary
inline void* alloc64Bytes(std::uint32_t size) {
    void* const p = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), size, 64);  // rootPtn
    reinterpret_cast<std::uint32_t&>(execModuleSize()) += size;
    return p;
}

// Exact port of destroyAndReturnZero (PREVIEW KERNEL 0x4000A3C8), unnamed FUN_4000a3c8
// Name invented: not in the binary
// The linker's flag-alloc callback on the online path: it reads no argument and aborts through
// the recover point; the 0 after it is what DecodeSection stores if that returns.
inline void* destroyAndReturnZero() {
    iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
        static_cast<std::uint32_t>(cell::kernel::strDldNoAllocNeeded)));  // sect 8 + 0xA78
    return nullptr;
}

// Exact port of isysPlaceModuleObj (PREVIEW KERNEL 0x40007CF0), unnamed FUN_40007cf0
// Name invented: not in the binary
// UPGRADED: mods -- isysPlaceModuleObj is hookable
inline void* isysPlaceModuleObj(std::int32_t obj, std::int32_t secondObj, std::int32_t partition,
                                std::int32_t a3_param1, std::int32_t t0_param2, std::int32_t t1_param3,
                                std::int32_t t2_param4, std::int32_t flag) {
    AOM_MOD_HOOK(isysPlaceModuleObj, obj, secondObj, partition, a3_param1, t0_param2, t1_param3, t2_param4, flag);
    // Register variables declared once at function scope
    std::uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7, t0, t1, t2;
    std::int32_t s0, s1, globalSymbolCount, s3, result, symbolBytes, s6, s7;

    // Prologue: assign arguments to registers
    v1 = 0;
    s0 = flag;
    s1 = obj;
    ElfInfoHeader* const hdr = ps2mem::ps2ptr<ElfInfoHeader>(static_cast<std::uint32_t>(s1));
    s3 = secondObj;
    s6 = t2_param4;
    s7 = t1_param3;
    std::uint32_t stackPartition = static_cast<std::uint32_t>(partition);
    a2 = static_cast<std::uint32_t>(t0_param2);
    a1 = static_cast<std::uint32_t>(a3_param1);

    // Check flag and update object if set
    if (s0 != 0) {
        v0 = hdr->relocsOffset;
        v1 = hdr->importCount;
        v0 = s1 + v0;
        hdr->relocs = v0;
        v1 = (v1 < 1) ? 1u : 0u;
    }

    // If v1 is not zero, take alternative path
    if (v1 != 0) {
        a3 = static_cast<std::uint32_t>(s7);
        symbolBytes = 0;

        RelocateElfInfoHeader(s1, static_cast<std::int32_t>(a1), static_cast<std::int32_t>(a2),
                              static_cast<std::int32_t>(a3));

        // Process object entries
        v0 = hdr->sections;
        v1 = hdr->sectionCount;
        a0 = static_cast<std::uint32_t>(-1);
        ElfInfoSection* sec = ps2mem::ps2ptr<ElfInfoSection>(v0) + 1;  // a2 = v0 + 32
        v1 = v1 - 2;

        if (v1 != a0) {
            a1 = 0;
            t0 = 0x7FFFF420u;
            a3 = 1;
            t2 = 8;
            t1 = static_cast<std::uint32_t>(-1);

            do {
                v0 = sec->type;
                sec->allocFlag = a3;

                if (v0 == t2) {
                    // Type 8
                    v0 = sec->size;
                    v0 = a1 + v0;
                    a1 = v0 + 51;
                } else if (v0 < 9) {
                    if (v0 == a3) {
                        // Type 1
                        v0 = sec->size;
                        v0 = a1 + v0;
                        a1 = v0 + 51;
                    }
                } else if (v0 == t0) {
                    // Type 0x7FFFF420
                    v0 = sec->size;
                    v0 = a1 + v0;
                    a1 = v0 + 51;
                }

                v1 = v1 - 1;
                ++sec;
            } while (v1 != t1);
        }

        // Calculate allocation sizes
        v0 = hdr->lastLocalSymbol;
        if (v0 == 0) {
            a0 = 2;
        } else {
            a0 = v0 + 1;
        }

        v1 = hdr->symbolCount;
        v0 = hdr->importCount;
        v0 = v1 - v0;
        globalSymbolCount = static_cast<std::int32_t>(v0 - a0);

        if (globalSymbolCount != 0) {
            symbolBytes = v1 << 4;
            a1 = a1 + symbolBytes;
        }

        a1 = a1 + 59;

        // First allocation
        a0 = s0;
        v0 = static_cast<std::uint32_t>(iosCreatePartition(static_cast<Partition>(a0), static_cast<std::size_t>(a1)));
        s0 = static_cast<std::int32_t>(
            cell::kernel::isysModulePartition);  // lui 0x0001 / -8608 against sect 11 (.bss 0x40036C40)

        a0 = v0;
        *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(s0)) = v0;

        // Allocate array of 8 entries, 16 bytes each
        a1 = 8;
        a2 = 4;
        v0 = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(iosMallocAlign(static_cast<Partition>(a0), a1, a2)));
        result = static_cast<std::int32_t>(v0);

        if (globalSymbolCount != 0) {
            // Allocate and copy data
            a0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(s0));
            a1 = symbolBytes;
            a2 = 4;
            v0 = static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(iosMallocAlign(static_cast<Partition>(a0), a1, a2)));

            a1 = hdr->symbols;
            s0 = static_cast<std::int32_t>(v0);
            a2 = symbolBytes;

            memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(s0)),
                   ::kernel::ps2mem::ps2ptr<const void>(a1), a2);
            hdr->symbols = static_cast<std::uint32_t>(s0);
        }

        // Call setup functions
        a1 = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::kernel::iosMallocAlignFromGlobalPtn);  // HI16 0x10000 + LO16 sext(0xA1A8)
        a2 = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::iosMallocAlign16FromGlobalPtn);
        a3 = static_cast<std::uint32_t>(s6);
        a0 = s1;
        DecodeSection(a0, static_cast<std::int32_t>(a1), static_cast<std::int32_t>(a2), static_cast<std::int32_t>(a3));

        a0 = s1;
        a1 = static_cast<std::uint32_t>(s7);
        RelocateSelfSymbol(a0, static_cast<std::int32_t>(a1));

        a0 = s1;
        RelocateCode(a0);

        if (globalSymbolCount != 0) {
            // Set up linked object
            v1 = ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s3))->flags;
            v0 = ~kIsysModRelocated;
            ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s3))->elfInfo = static_cast<std::uint32_t>(s1);
            v1 = v1 & v0;
            a1 = stackPartition;
            ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s3))->flags = v1;

            v0 = hdr->entry;
            a0 = s3;
            ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s3))->entry = v0;

            registerModuleExportSymbols(a0, static_cast<std::int32_t>(a1));

            a1 = cell::kernel::symbolDefModuleGroup;
            a0 = s3;
            a2 = 0;
            a3 = 0;
            isysAddGroupWithLinkParam(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1),
                                      static_cast<int>(a2), static_cast<std::int32_t>(a3));
        }

        // Clear object entries
        v0 = hdr->sectionCount;
        a0 = static_cast<std::uint32_t>(-1);
        v1 = hdr->sections;
        v0 = v0 - 2;

        if (v0 != a0) {
            ElfInfoSection* clr = ps2mem::ps2ptr<ElfInfoSection>(v1) + 1;  // v1 = v1 + 32

            do {
                v0 = v0 - 1;
                clr->placement = 0;
                ++clr;
            } while (v0 != a0);
        }

        // Store result values
        v1 = hdr->entry;
        a0 = s1;
        ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(result))[0] = v1;

        v0 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::kernel::isysModulePartition));
        ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(result))[1] = v0;

        isysFreeModuleObj(a0);

        v0 = static_cast<std::uint32_t>(result);
        return ps2mem::ps2ptr<void>(v0);
    } else {
        t0 = static_cast<std::uint32_t>(s6);
        LoaderSysRelocateOnlineElfInfo(s1, static_cast<std::int32_t>(a1), static_cast<std::int32_t>(a2), s7,
                                       static_cast<std::int32_t>(t0));

        v0 = 0;
        return nullptr;
    }
}

}  // namespace kernel
