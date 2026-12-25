#pragma once

#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/memory/ps2_memory.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of SCRFuncSetPerceptionParam (RETAIL GAMECORE 0x40219B58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7EC0 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetPerceptionParam is hookable
inline void SCRFuncSetPerceptionParam(void* ctx, uint32_t* perceptionParamRef) {
    AOM_MOD_HOOK(SCRFuncSetPerceptionParam, ctx, perceptionParamRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    uint32_t relOffset = *perceptionParamRef & ::kernel::ps2mem::kBackRefOffsetMask;
    intptr_t sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(perceptionParamRef) - relOffset);
    }

    intptr_t paramRecord;
    if ((sheet == 0) || (static_cast<uint32_t>(sheet) == DldSysUndefSymbol)) {
        paramRecord = 0;
    } else {
        paramRecord =
            static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(sheet)->dataAdrs) +
            ((*perceptionParamRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                                     reinterpret_cast<const ::kernel::SheetHeader*>(sheet)->type.addr)
                                     ->recordSize);
    }
    setPerceptionParam(reinterpret_cast<uint32_t*>(ctrl->perceptionWork), static_cast<uint32_t>(paramRecord));
}

}  // namespace gamecore
