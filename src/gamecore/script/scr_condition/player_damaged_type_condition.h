#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
// Exact port of SCRConditionPlayerDamagedType (RETAIL GAMECORE 0x4021DD18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD990 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerDamagedType is hookable
inline uint32_t SCRConditionPlayerDamagedType(void* ctx, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionPlayerDamagedType, ctx, packedRef);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    uint32_t playerID = ctrl->playerObj.addr;
    int* damageWords = reinterpret_cast<int*>(
        ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerID))));

    if (*damageWords != 1) {
        return 0;  // Attack state not active
    }

    // Extract damage type parameter
    uint32_t relOffset = *packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int sheet;
    if (relOffset == 0) {
        sheet = 0;
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(packedRef) - relOffset);
    }

    int damageRecord;
    if (sheet == 0 || static_cast<uint32_t>(sheet) == DldSysUndefSymbol) {
        damageRecord = 0;
    } else {
        damageRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs) +
            (*packedRef >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                     ->type->recordSize);
    }

    return (damageRecord == damageWords[0x14]) ? 1 : 0;
}
}  // namespace gamecore
