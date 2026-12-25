#pragma once

#include "script_conditions_path_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionOldModeStatusByMySelf (RETAIL GAMECORE 0x402206A8)
// UPGRADED: mods -- SCRConditionOldModeStatusByMySelf is hookable
inline int32_t SCRConditionOldModeStatusByMySelf(void* ctx, int32_t* objPtr) {
    AOM_MOD_HOOK(SCRConditionOldModeStatusByMySelf, ctx, objPtr);
    using gamecore::getSCRDataCtrlWork;

    ::gamecore::SCRDataCtrlWork* ctrlWork = getSCRDataCtrlWork(ctx);

    const ::kernel::ps2mem::BackRef<void> tag = *reinterpret_cast<const ::kernel::ps2mem::BackRef<void>*>(objPtr);
    uint32_t sheetWord = 0;
    if (tag.back() != 0)
        sheetWord = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(objPtr) - tag.back());

    uint32_t computedAddr = 0;
    if (sheetWord != 0 && static_cast<int32_t>(sheetWord) != ::gamecore::DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(sheetWord);
        computedAddr = sheet->dataAdrs + tag.index() * sheet->type->recordSize;
    }

    return (computedAddr == ctrlWork->oldMode.addr) ? 1 : 0;
}
}  // namespace gamecore
