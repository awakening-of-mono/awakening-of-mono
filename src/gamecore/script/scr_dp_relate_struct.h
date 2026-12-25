#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the scr_dprelate sheet (_SCRDpRelate, 0x20 bytes, refs at +0x18 and +0x1C). getDPGroupID returns the
// groupId of the first row whose collision status, parent object and condition all pass.
struct SCRDpRelate {
    std::int32_t groupId;  // guess
    std::uint8_t pad04[0x4];
    std::int64_t colStatus0;                    // -1: no collision status test  // guess
    std::int64_t colStatus1;                    // ColCont2_IsColStatus's second status word  // guess
    ::kernel::ps2mem::BackRef<void> parentObj;  // ColCont2_IsParentObj's object  // guess
    ::kernel::ps2mem::BackRef<void> condition;  // execCondition gets its address  // guess
};
static_assert(offsetof(SCRDpRelate, groupId) == 0x00);
static_assert(offsetof(SCRDpRelate, colStatus0) == 0x08);
static_assert(offsetof(SCRDpRelate, colStatus1) == 0x10);
static_assert(offsetof(SCRDpRelate, parentObj) == 0x18);
static_assert(offsetof(SCRDpRelate, condition) == 0x1C);
static_assert(sizeof(SCRDpRelate) == 0x20);

}  // namespace gamecore
