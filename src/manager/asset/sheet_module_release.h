#pragma once

#include <cstdint>
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// Class +8 (segment delete) word seam, defined in link/link_bridges.h.
extern "C" void aomcc_sheet_execSegDeleteCallback(std::uint32_t ps2CodeWord, std::int32_t a0);

namespace manager {

inline void sheetFileUnloadCallBack(uint32_t sheetObj);

// Exact port of sheetModuleReleaseCallback (PREVIEW MANAGER 0x402D8D38), unnamed FUN_402d8d38
// Name invented: not in the binary
inline void sheetModuleReleaseCallback(void* modPtr) {
    const uint32_t mod = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(modPtr));

    SheetModule* const modObj = ::kernel::ps2mem::ps2ptr<SheetModule>(mod);
    int32_t w = modObj->flags;  // 40128D50
    if ((static_cast<uint32_t>(w) & static_cast<uint32_t>(kSheetModuleRefCountMask << kSheetModuleRefCountShift)) != 0)
        return;  // 40128D54/58
    const int32_t word = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
            static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<SheetTypeDescriptor>(static_cast<uint32_t>(modObj->owner))->desc))
            ->deleteFunc);                                                             // 40128D60..68
    if (word != 0) {                                                                   // 40128D6C beql
        aomcc_sheet_execSegDeleteCallback(static_cast<uint32_t>(word), modObj->desc);  // 40128D74/78
        w = modObj->flags;                                                             // 40128D7C
    }
    if ((static_cast<uint32_t>(w) & static_cast<uint32_t>(kSheetModuleRefCountMask << kSheetModuleRefCountShift)) != 0)
        return;                    // 40128D80/84
    sheetFileUnloadCallBack(mod);  // 40128D9C j
}

}  // namespace manager

#include <cstdint>

namespace manager {

// Exact port of sheetReleaseAllModules (PREVIEW MANAGER 0x402D8940), unnamed FUN_402d8940
// Name invented: not in the binary
// UPGRADED: mods -- sheetReleaseAllModules is hookable
// a1 is a CALLBACK ADDRESS, not a scalar: the HI16/LO16 pair at 0x402d8944/0x402d894c
// relocates sect=1 local to truetarget 0x402d8d38, and the tail `j` relocates to
// 0x402d6708, whose second parameter is `void (*)(void*)`.
inline void sheetReleaseAllModules(uint32_t arg0) {
    AOM_MOD_HOOK(sheetReleaseAllModules, arg0);
    processSheetEntriesWithCallback(reinterpret_cast<void*>(static_cast<uintptr_t>(arg0)), &sheetModuleReleaseCallback);
}

}  // namespace manager
