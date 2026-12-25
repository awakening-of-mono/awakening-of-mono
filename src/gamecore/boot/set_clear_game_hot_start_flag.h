#pragma once

#include <cstdint>
#include "../save/omake_stat_struct.h"
#include "../save/save_data.h"

namespace gamecore {

// Exact port of setClearGameHotStartFlag (PREVIEW GAMECORE 0x40113A38)
// 64-bit `ld`/`sd` of kGcBss+0xB80 (sect-11 LO16 addend 0xB80 at 0x40113A40): bit 8 <- a0 & 1.
// UPGRADED: mods -- setClearGameHotStartFlag is hookable
// The read-modify-write spans bytes +0xB80..+0xB87, so it must hit the cell the place id and the
// _omakeGetFlag* bits live in.
inline void setClearGameHotStartFlag(int32_t flag) {
    AOM_MOD_HOOK(setClearGameHotStartFlag, flag);
    uint64_t* const word = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::omakeStat));
    *word = (*word & ~(1ull << kOmakeStatHotStartShift)) | (static_cast<uint64_t>(flag & 1) << kOmakeStatHotStartShift);
}

}  // namespace gamecore
