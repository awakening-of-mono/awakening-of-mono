#pragma once

#include <cstdint>
#include "../script/scr_data_ctrl_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of setAttackHeadDataFormNowMode (RETAIL GAMECORE 0x40215380)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F46B0 -- script control work offsets
// UPGRADED: mods -- setAttackHeadDataFormNowMode is hookable
inline void setAttackHeadDataFormNowMode(uint64_t selfObj) {
    AOM_MOD_HOOK(setAttackHeadDataFormNowMode, selfObj);
    ::gamecore::SCRDataCtrlWork* dst_work =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj)));
    ::gamecore::SCRDataCtrlWork* work =
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj)));

    uint32_t* ref = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(work->nowMode.addr));
    uint32_t packed = *ref;
    uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t header = 0;
    if (offset != 0) {
        header = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(ref) - offset);
    }

    std::uintptr_t payload = 0;
    if (header != 0 && header != DldSysUndefSymbol) {
        payload = static_cast<uint32_t>(
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                                           reinterpret_cast<const ::kernel::SheetHeader*>(header)->type.addr)
                                           ->recordSize);
    }

    ref = reinterpret_cast<uint32_t*>(payload + offsetof(::gamecore::SCRFixStatus, attackTable));
    packed = *ref;
    offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    header = 0;
    if (offset != 0) {
        header = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(ref) - offset);
    }

    payload = 0;
    if (header != 0 && header != DldSysUndefSymbol) {
        payload = static_cast<uint32_t>(
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(header))->dataAdrs) +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                                           reinterpret_cast<const ::kernel::SheetHeader*>(header)->type.addr)
                                           ->recordSize);
    }

    // The attack work base is folded into s0, so both stores carry displacements 0 and 0x10 (`sw`).
    dst_work->attackTable.addr = static_cast<uint32_t>(payload);
    reinterpret_cast<uint32_t&>(dst_work->attackPassageTime) = 0;
}

}  // namespace gamecore
