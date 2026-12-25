#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the scr_parentrelate sheet (_SCRParentRelate, 0x20 bytes, one ref at +0x18). SCRFuncParentRelateMain
// picks the first row whose two collision status words match (both -1 ends the search) and holds it relateTime.
struct SCRParentRelate {
    std::uint8_t pad00[0x8];
    std::uint64_t colStatus0;                     // ColCont2_IsColStatus's first status word  // guess
    std::uint64_t colStatus1;                     // ColCont2_IsColStatus's second status word  // guess
    ::kernel::ps2mem::BackRef<void> gazeStatus;   // setSCRGazeStatus gets its address  // guess
    float relateTime;                             // guess
};
static_assert(offsetof(SCRParentRelate, colStatus0) == 0x08);
static_assert(offsetof(SCRParentRelate, colStatus1) == 0x10);
static_assert(offsetof(SCRParentRelate, gazeStatus) == 0x18);
static_assert(offsetof(SCRParentRelate, relateTime) == 0x1C);
static_assert(sizeof(SCRParentRelate) == 0x20);

}  // namespace gamecore
