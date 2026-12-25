#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "leg_move_data_struct.h"

namespace gamecore {
void _resetBaseMoveWork(void* unusedA0, void* baseMoveWork);
}

// Exact port of resetBaseMoveWorkAndDispatch (PREVIEW GAMECORE 0x401ECB60)
// Name invented: not in the binary
// UPGRADED: mods -- resetBaseMoveWorkAndDispatch is hookable
inline void resetBaseMoveWorkAndDispatch(void* charaObj, ::gamecore::HumanCtrlWork* baseMoveWork) {
    AOM_MOD_HOOK(resetBaseMoveWorkAndDispatch, charaObj, baseMoveWork);
    ::gamecore::_resetBaseMoveWork(charaObj, baseMoveWork);  // 401ecb6c
    baseMoveWork->dash = 0;                                  // 401ecb7c
}

namespace gamecore {
void setAttainRadPathWork(uint32_t radiusBits, int pathWork);
void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value);
}

// Exact port of createHumanCtrlWork (PREVIEW GAMECORE 0x401ECA38)
// UPGRADED: mods -- createHumanCtrlWork is hookable
inline void createHumanCtrlWork(std::uintptr_t obj, std::uintptr_t ctrl, uint32_t packedRefAddr, std::uintptr_t path) {
    AOM_MOD_HOOK(createHumanCtrlWork, obj, ctrl, packedRefAddr, path);
    const std::uint32_t packed =
        *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(packedRefAddr));  // 401eca5c
    const std::uint32_t off = packed & ::kernel::ps2mem::kBackRefOffsetMask;                  // 401eca60
    const std::uint32_t hdr =
        off ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(packedRefAddr - off))
            : 0u;                                                  // 401eca6c/74
    const std::uint32_t undefSym = ::gamecore::DldSysUndefSymbol;  // DldSysUndefSymbol sentinel VALUE, 401eca80/84
    const std::uint32_t moveData = (hdr != 0u && hdr != undefSym)
                                       ? ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(hdr)->dataAdrs
                                       : 0u;  // 401eca94
    ::gamecore::HumanCtrlWork* const ctrlWork = reinterpret_cast<::gamecore::HumanCtrlWork*>(ctrl);

    ::gamecore::setAttainRadPathWork(0x40490FDAu, static_cast<int>(path));  // 401ecaa8
    resetBaseMoveWorkAndDispatch(reinterpret_cast<void*>(obj), ctrlWork);   // 401ecab4

    const std::uint32_t packed2 = *::kernel::ps2mem::ps2ptr<std::uint32_t>(moveData);  // 401ecabc
    const std::uint32_t off2 = packed2 & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t hdr2 =
        off2 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(moveData - off2))
             : 0u;                                                                              // 401ecad0/d8
    const std::uint32_t undefSym2 = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);  // 401ecae8/ec
    std::uint32_t moveWork = 0u;
    if (hdr2 != 0u && hdr2 != undefSym2) {
        const ::kernel::SheetHeader* const hdr2P = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(hdr2);
        const ::kernel::SheetType* const tbl = hdr2P->type.get();                // 401ecaf8
        const std::int32_t stride = static_cast<std::int32_t>(tbl->recordSize);  // 401ecb00
        const std::uint32_t idx =
            (packed2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 401ecb04/0c
        moveWork = hdr2P->dataAdrs                                               // 401ecb08
                   + idx * static_cast<std::uint32_t>(stride);                   // 401ecb10/18
    }
    ::gamecore::_setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(ctrlWork),
                                             static_cast<std::int32_t>(moveWork));                           // 401ecb24
    const float src = ::kernel::ps2mem::ps2ptr<const ::gamecore::HumanMoveData>(moveData)->pathReachRadius;  // 401ecb2c
    ctrlWork->pathReachRadius = src;                                                                         // 401ecb34
}
