#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include "seamless_stage_decls.h"
#include "stage_layout_struct.h"
#include <cstdint>

namespace gamecore {
// Exact port of SCRFuncStartStageLayoutLWS (PREVIEW GAMECORE 0x401F6670):
// UPGRADED: mods -- SCRFuncStartStageLayoutLWS is hookable
inline void SCRFuncStartStageLayoutLWS(uint64_t obj, int playMode, std::int32_t setGameFlag, uint32_t* layoutRef) {
    AOM_MOD_HOOK(SCRFuncStartStageLayoutLWS, obj, playMode, setGameFlag, layoutRef);
    uint32_t relOffset = *layoutRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int layoutSheet;
    if (relOffset == 0) {
        layoutSheet = 0;
    } else {
        layoutSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(layoutRef) - relOffset);
    }
    int layoutRecord;
    if ((layoutSheet == 0) || (layoutSheet == static_cast<int>(DldSysUndefSymbol))) {
        layoutRecord = 0;
    } else {
        layoutRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(layoutSheet))
                    ->dataAdrs) +
            ((*layoutRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(layoutSheet))
                        ->type->recordSize);
    }
    _SCRStartLWS(
        static_cast<int>(::kernel::ps2mem::ps2ptr<const StageLayout>(static_cast<uint32_t>(layoutRecord))->loadedObj),
        -1, playMode, 0);
    if (setGameFlag != 0) {
        setGameFlagForGameObj(
            ::kernel::ps2mem::ps2ptr<const StageLayout>(static_cast<std::uint32_t>(layoutRecord))->loadedObj);
    }
}

}  // namespace gamecore
