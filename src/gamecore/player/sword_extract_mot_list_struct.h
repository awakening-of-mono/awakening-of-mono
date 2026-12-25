#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the swordextractmotlist sheet (_SwordExtractMotList, 0x8, ref at 0): the motion in which the sword is
// drawn and the frame at which nico_player1 fires the SWORDEXTRACT effect.
struct SwordExtractMotList {
    ::kernel::ps2mem::BackRef<void> motion;  // guess
    float frame;                             // guess
};
static_assert(offsetof(SwordExtractMotList, motion) == 0x0);
static_assert(offsetof(SwordExtractMotList, frame) == 0x4);
static_assert(sizeof(SwordExtractMotList) == 0x8);

}  // namespace gamecore
