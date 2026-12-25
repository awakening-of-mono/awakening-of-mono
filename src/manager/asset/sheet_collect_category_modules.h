#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#include "../../kernel/isys/sheet_header_struct.h"
#include "../debug/dsys_file_struct.h"

namespace manager {

inline void sheetCollectImportsRecursive(int32_t obj, int32_t depth, uint32_t* table);

// Exact port of sheetCollectCategoryModules (PREVIEW MANAGER 0x402D6F30), unnamed FUN_402d6f30
// Name invented: not in the binary
// UPGRADED: mods -- sheetCollectCategoryModules is hookable
inline void sheetCollectCategoryModules(int32_t desc, int32_t index) {
    AOM_MOD_HOOK(sheetCollectCategoryModules, desc, index);
    extern int32_t DldSysUndefSymbol;

    const uint32_t sheetType = static_cast<uint32_t>(static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(desc))->type.addr));  // 40126F88
    const int32_t records = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(desc))->dataAdrs);  // 40126F8C
    const int32_t count =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetType)->nRef);  // 40126F90
    const int32_t stride =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetType)->recordSize);  // 40126F94
    segLoadListTail() = 0;                                                                           // 40126F9C
    reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;                                             // 40126FAC
    reinterpret_cast<int32_t&>(::segInitListHead()) = 0;                                             // 40126FB4
    ::segInitListTail() = 0;                                                                         // 40126FBC
    const uint32_t record = static_cast<uint32_t>(records + stride * index);                         // 40126FA0/C4

    uint32_t table[1025];                                                      // s8 .. s8+0x1000 (+1 word)
    std::memset(table, 0, 4096);                                               // 40126FC8 memset
    std::vector<int32_t> result(count > 0 ? static_cast<size_t>(count) : 0u);  // s6, 40126FC0

    for (int32_t i = count - 1; i >= 0; --i) {  // 40126FD4 / 40127170
        const uint32_t refSlot =
            record + static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(
                         static_cast<uint32_t>(static_cast<int32_t>(
                             ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetType)->refOffsetTable)) +
                         static_cast<uint32_t>(i) * 4u));                                         // 40127010..20
        const uint32_t tag = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(refSlot));  // 40127024
        const int32_t refTarget =
            (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                ? *::kernel::ps2mem::ps2ptr<int32_t>(refSlot - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                : 0;                                                                                  // 40127028..40
        const int32_t refSheet = (refTarget != 0 && refTarget != DldSysUndefSymbol) ? refTarget : 0;  // 40127044..58
        const uint32_t entry = refSlot - (tag & ::kernel::ps2mem::kBackRefOffsetMask);                // 4012705C/64
        if (refSheet == 0) {
            result[static_cast<size_t>(i)] = 0;
            continue;
        }  // 40127060 -> 40127168

        const uint32_t flags =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModuleEntry>(entry)->flags);  // 40127068
        const uint32_t lang = (flags >> ::manager::kSheetEntryLanguageShift) & ::manager::kSheetEntryLanguageMask;
        int32_t st;
        if (((flags >> 10) & 1u) != 0 ||                                           // 40127074
            (lang != 0 && static_cast<int32_t>(lang) != ::sheetFsLanguageCode)) {  // 40127084/90
            st = -3;                                                               // 401270A4
        } else {
            const uint32_t module = static_cast<uint32_t>(static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(refSheet))->owner));  // 401270A8
            if (((static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SheetModule>(module)->flags) >> 19) & 1u) !=
                0) {      // 401270AC..B8
                st = -2;  // 401270C4
            } else {
                uint32_t h = (static_cast<uint32_t>(static_cast<int32_t>(module) >> 4)) & 0x3FFu;  // 401270C8/CC
                bool found = false;
                while (table[h] != 0) {  // 40127100/04
                    if (table[h] == module) {
                        found = true;
                        break;
                    }  // 401270E8
                    h = (h + 1) & 0x3FFu;  // 401270F0/F4
                }
                if (!found) {
                    table[h] = module;  // 40127114
                    ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(module)->nextLoad =
                        reinterpret_cast<int32_t&>(::segLoadListHead());  // 4012710C / 4012711C
                    reinterpret_cast<int32_t&>(::segLoadListHead()) = static_cast<int32_t>(module);  // 40127120
                    table[1024] = module;  // 4012712C sw t1,0(t4)
                    st = 1;                // 40127130
                } else {
                    st = -1;  // 40127128
                }
            }
        }
        if (st == 1) {                                                                   // 40127134 bnel t0,t6
            const uint32_t lastModule = table[1024];                                     // 4012713C
            ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(lastModule)->nextInit = 0;  // 40127144
            if (reinterpret_cast<int32_t&>(::segInitListHead()) == 0) {                  // 4012714C beql
                reinterpret_cast<int32_t&>(::segInitListHead()) = static_cast<int32_t>(lastModule);  // 40127150
            } else {
                ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(static_cast<uint32_t>(::segInitListTail()))->nextInit =
                    static_cast<int32_t>(lastModule);  // 40127154/58
            }
            ::segInitListTail() = static_cast<int32_t>(lastModule);  // 4012715C
        }
        result[static_cast<size_t>(i)] = st;  // 40127138 / 40127164
    }

    for (int32_t i = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetType)->nRef) - 1; i >= 0;
         --i) {  // 40127178/7C, 401271FC
        const uint32_t ref =
            record + static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(
                         static_cast<uint32_t>(static_cast<int32_t>(
                             ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(sheetType)->refOffsetTable)) +
                         static_cast<uint32_t>(i) * 4u));  // 40127194..AC
        const uint32_t tag = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(ref));
        const int32_t refTarget =
            (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                ? *::kernel::ps2mem::ps2ptr<int32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                : 0;                                                                                  // 401271B0..C4
        const int32_t refSheet = (refTarget != 0 && refTarget != DldSysUndefSymbol) ? refTarget : 0;  // 401271CC..DC
        if (refSheet != 0 && result[static_cast<size_t>(i)] == 1) {  // 401271E0 / 401271EC
            sheetCollectImportsRecursive(refSheet, 0, table);        // 401271F4 (a1 = 0, a2 = s8)
        }
    }
}

}  // namespace manager
