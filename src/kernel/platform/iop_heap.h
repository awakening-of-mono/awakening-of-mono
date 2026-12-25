#pragma once

#include "../kernel_decls.h"
#include "../sound/sg2_iop_backend.h"  // sceSifAllocIopHeap / sceSifFreeIopHeap (the IOP heap)

namespace kernel {
// Boot ELF 0x00102830 / 0x00102970, bodies in link/link_globals.cpp: the loader's 256-word list of
// IOP blocks the EE holds. a0 is a 32-bit IOP address; v0 is the slot index or -1.
extern "C" int32_t LoaderSysEntryExternalIopMemoryList(uint32_t block);

extern "C" int32_t LoaderSysDeleteExternalIopMemoryList(uint32_t block);

// Exact port of iosAllocIopHeap (PREVIEW KERNEL 0x4001D888)
// UPGRADED: mods -- iosAllocIopHeap is hookable
// sceSifAllocIopHeap is the IOP boundary (sg2_iop_backend.h); the result is an IOP address.
inline intptr_t iosAllocIopHeap(int32_t size) {
    AOM_MOD_HOOK(iosAllocIopHeap, size);
    iosWaitIopSema();                                                                  // 4001d894
    const std::uint32_t block = sceSifAllocIopHeap(static_cast<std::uint32_t>(size));  // 4001d89c
    iosSignalIopSema();                                                                // 4001d8a4
    if (block != 0) {                                                                  // 4001d8ac
        iosWaitIopSema();                                                              // 4001d8b4
        LoaderSysEntryExternalIopMemoryList(block);                                    // 4001d8bc
        iosSignalIopSema();                                                            // 4001d8c4
    }
    return static_cast<intptr_t>(block);  // 4001d8cc
}

// Exact port of iosFreeIopHeap (PREVIEW KERNEL 0x4001D8E0)
// UPGRADED: mods -- iosFreeIopHeap is hookable
// sceSifFreeIopHeap's result is discarded: the status is the loader list's (4001d908 slti on the
// LoaderSysDeleteExternalIopMemoryList v0, 4001d910 movz).
inline std::int32_t iosFreeIopHeap(intptr_t addr) {
    AOM_MOD_HOOK(iosFreeIopHeap, addr);
    const std::uint32_t block = static_cast<std::uint32_t>(addr);
    iosWaitIopSema();                                               // 4001d8ec
    sceSifFreeIopHeap(block);                                       // 4001d8f4
    const int32_t r = LoaderSysDeleteExternalIopMemoryList(block);  // 4001d8fc
    iosSignalIopSema();                                             // 4001d90c
    return r < 0 ? -1 : 0;                                          // 4001d904..918
}

}  // namespace kernel
