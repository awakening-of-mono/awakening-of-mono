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

extern int32_t DldSysUndefSymbol;

// Exact port of sheetCollectImportsRecursive (PREVIEW MANAGER 0x402D6CA8), unnamed FUN_402d6ca8
// Name invented: not in the binary
// UPGRADED: mods -- sheetCollectImportsRecursive is hookable
inline void sheetCollectImportsRecursive(int32_t obj, int32_t depth, uint32_t* table) {
    AOM_MOD_HOOK(sheetCollectImportsRecursive, obj, depth, table);
    const uint32_t o = static_cast<uint32_t>(obj);

    const int32_t count =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(o)->entryCount);  // 40126CE8
    std::vector<int32_t> state(count > 0 ? static_cast<size_t>(count) : 0u);                   // 40126CF8..D04
    int32_t pending = 0;                                                                       // 0(s8), 40126E34

    // Folds the two identical inlined resolves at 40126D48 and 40126EA8.
    auto target = [&](int32_t i) -> int32_t {
        const int32_t entrySheet = ::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(
                                       ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(o)->entries)[i]
                                       .sheet;
        return (entrySheet != 0 && entrySheet != DldSysUndefSymbol) ? entrySheet : 0;  // 40126D48..68
    };

    for (int32_t i = count - 1; i >= 0; --i) {  // 40126D08 / 40126E74
        const int32_t refSheet = target(i);
        if (refSheet == 0)
            continue;  // 40126D6C beql (state unset)
        const uint32_t flags = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(
                                                         ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(o)->entries)[i]
                                                         .flags);  // 40126D74
        const uint32_t lang = (flags >> ::manager::kSheetEntryLanguageShift) & ::manager::kSheetEntryLanguageMask;
        int32_t st;
        if (((flags >> 10) & 1u) != 0 ||                                           // 40126D80
            (lang != 0 && static_cast<int32_t>(lang) != ::sheetFsLanguageCode)) {  // 40126D90/9C
            st = -3;                                                               // 40126DAC
        } else {
            const uint32_t module =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(refSheet))->owner;  // 40126DB0
            if (((static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(module)->flags) >> 19) & 1u) !=
                0) {      // 40126DB4..C0
                st = -2;  // 40126DCC
            } else {
                uint32_t h = (static_cast<uint32_t>(static_cast<int32_t>(module) >> 4)) & 0x3FFu;  // 40126DDC/FC
                bool found = false;
                while (table[h] != 0) {  // 40126E08/0C
                    if (table[h] == module) {
                        found = true;
                        break;
                    }  // 40126DF4
                    h = (h + 1) & 0x3FFu;  // 40126DF8/FC
                }
                if (!found) {
                    table[h] = module;  // 40126E1C
                    ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(module)->nextLoad =
                        reinterpret_cast<int32_t&>(::segLoadListHead());                             // 40126E20/24
                    reinterpret_cast<int32_t&>(::segLoadListHead()) = static_cast<int32_t>(module);  // 40126E28
                    pending = static_cast<int32_t>(module);                                          // 40126E34
                    st = 1;                                                                          // 40126E38
                } else {
                    st = -1;  // 40126E30
                }
            }
        }
        if (st == 1) {                                                                   // 40126E3C bnel t1,s1
            const uint32_t lastModule = static_cast<uint32_t>(pending);                  // 40126E44
            ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(lastModule)->nextInit = 0;  // 40126E4C
            if (reinterpret_cast<int32_t&>(::segInitListHead()) == 0) {                  // 40126E54 beql
                reinterpret_cast<int32_t&>(::segInitListHead()) = static_cast<int32_t>(lastModule);  // 40126E58
            } else {
                ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(::segInitListTail()))->nextInit =
                    static_cast<int32_t>(lastModule);  // 40126E5C/60
            }
            ::segInitListTail() = static_cast<int32_t>(lastModule);  // 40126E64
        }
        state[static_cast<size_t>(i)] = st;  // 40126E40 / 40126E68
    }

    for (int32_t i = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(o)->entryCount) - 1; i >= 0;
         --i) {                                                        // 40126E7C/80, 40126EF0
        const int32_t refSheet = target(i);                            // 40126EA8..C8
        if (refSheet != 0 && state[static_cast<size_t>(i)] == 1) {     // 40126ECC / 40126ED8
            sheetCollectImportsRecursive(refSheet, depth + 1, table);  // 40126EE4
        }
    }
}

}  // namespace manager
