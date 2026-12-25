#pragma once
#include "../scr_mode_status_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

#include "scr_func_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"

namespace gamecore {
// Exact port of SCRFuncConditionSendKey (RETAIL GAMECORE 0x40217590)
// UPGRADED: mods -- SCRFuncConditionSendKey is hookable
inline void SCRFuncConditionSendKey(void* selfObj, uint64_t condRef, uint32_t stackRef) {
    AOM_MOD_HOOK(SCRFuncConditionSendKey, selfObj, condRef, stackRef);
    if (execCondition(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)), condRef) == 0) {
        return;  // 401f5ed8
    }
    const uint32_t word = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(stackRef));
    const uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t container = 0;
    if (back != 0) {
        container = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(stackRef - back));
    }
    int32_t record = 0;
    if (container != 0 && container != DldSysUndefSymbol) {  // 401f5f04 / 401f5f10
        const uintptr_t c = static_cast<uintptr_t>(static_cast<uint32_t>(container));
        const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(c);
        const uint32_t desc = sheet->type.addr;
        const int32_t base = static_cast<int32_t>(sheet->dataAdrs);
        const int32_t stride =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(desc)->recordSize);
        record = base + static_cast<int32_t>((word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                             ::kernel::ps2mem::kBackRefIndexMask) *
                            stride;
    }
    if (record == 0) {
        return;  // 401f5f3c
    }
    const uint32_t key =
        ::kernel::ps2mem::ps2ptr<const ScriptCtrlDef>(static_cast<uint32_t>(record))->statusBit;  // 401f5f48
    // 0x401F5F54 `j` CharaCtrlSetScriptCtrlStatus (reloc name, MANAGER 0x4024CD00), a0 forwarded.
    ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(selfObj)), key);
}

// Exact port of SCRFuncConditionExecFunc (RETAIL GAMECORE 0x40217900)
// UPGRADED: mods -- SCRFuncConditionExecFunc is hookable
inline void SCRFuncConditionExecFunc(void* selfObj, uint64_t condRef, uint64_t funcRef) {
    AOM_MOD_HOOK(SCRFuncConditionExecFunc, selfObj, condRef, funcRef);
    // execCondition and execSCRBaseFunc declared at namespace scope above

    std::int32_t conditionMet = execCondition(reinterpret_cast<uint64_t>(selfObj), condRef);
    if (conditionMet != 0) {
        execSCRBaseFunc(selfObj, reinterpret_cast<void*>(static_cast<std::uintptr_t>(funcRef)));
    }
}

}  // namespace gamecore
