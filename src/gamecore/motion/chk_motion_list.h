#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ps2lowp — sub-64KB low-RAM shadow
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of chkMotionList (PREVIEW GAMECORE 0x4011B218):
// UPGRADED: mods -- chkMotionList is hookable
inline uint32_t chkMotionList(int motionId, int motionList) {
    AOM_MOD_HOOK(chkMotionList, motionId, motionList);
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::SheetHeader* const list = ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(motionList));
    const int count = static_cast<int32_t>(list->count);
    if (count <= 0) {
        return 0;
    }

    uint32_t cell = list->dataAdrs;
    for (int i = 0; i < count; ++i, cell += 4) {
        const uint32_t refWord = *ps2ptr<uint32_t>(cell);
        const uint32_t offset = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
        int motionSheet = 0;

        if (offset != 0) {
            motionSheet = *ps2ptr<int32_t>(cell - offset);
        }

        int motionRecord;
        if (motionSheet != 0 && motionSheet != DldSysUndefSymbol) {
            const ::kernel::SheetHeader* const sheet =
                ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(motionSheet));
            const int objBase = static_cast<int32_t>(sheet->dataAdrs);
            const int objStride = static_cast<int32_t>(sheet->type->recordSize);
            const uint32_t index =
                (refWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            motionRecord = objBase + static_cast<int>(index) * objStride;
        } else {
            motionRecord = 0;
        }

        if (motionId == motionRecord) {
            return 1;
        }
    }
    return 0;
}

}  // namespace gamecore

#include "../player/player_common.h"
// === end transitional wrapper ===
