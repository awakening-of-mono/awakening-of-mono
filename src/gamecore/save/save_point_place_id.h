#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include <cstdint>
#include "save_point_struct.h"

namespace gamecore {

inline int getSavedPlaceId() {
    return static_cast<int>(*::kernel::ps2mem::ps2ptr<int8_t>(static_cast<std::uint32_t>(cell::gamecore::omakeStat)));
}

// Exact port of gStatPlaceIdToSavePoint (PREVIEW GAMECORE 0x40116AB8):
// UPGRADED: mods -- gStatPlaceIdToSavePoint is hookable
inline int gStatPlaceIdToSavePoint(int placeId) {
    AOM_MOD_HOOK(gStatPlaceIdToSavePoint, placeId);
    const std::uint32_t savePoint = ::kernel::xff_import::resolveImport("SH_SavePointDEFAULT");
    const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(savePoint);
    const int count = static_cast<int>(sheet->count);                                   // 40116ac4 lw a2,12(v0)
    int entry = static_cast<int>(sheet->dataAdrs);                                      // 40116acc lw a1,16(v0)
    for (int i = 0; i < count; ++i) {                                                   // 40116ac8 blez / 40116af4 bnel
        // 40116ad0 `lb v1,1(a1)` — SIGNED byte.  ps2ptr, not a raw cast: `entry` is a PS2
        // address in a variable that may be 0 (the import is zero-init until streamed).
        const int id = ::kernel::ps2mem::ps2ptr<const SavePoint>(static_cast<std::uint32_t>(entry))->placeId;
        if (id == placeId)
            return entry;  // 40116adc beq v1,a0
        entry += sizeof(SavePoint);  // 40116ae0 addiu a1,a1,68
    }
    return 0;  // 40116afc daddu v0,zero,zero
}

}  // namespace gamecore
