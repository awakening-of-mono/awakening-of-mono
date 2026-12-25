#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A _SlowObjDef record (slowobj_def, 12 bytes, one ref at +4).
struct SlowObjDef {
    std::uint32_t unused_00;  // sheet data, never read
    ::kernel::ps2mem::BackRef<void> objRef;  // guess
    std::uint32_t unused_08;  // sheet data, never read
};
static_assert(offsetof(SlowObjDef, unused_00) == 0x0);
static_assert(offsetof(SlowObjDef, objRef) == 0x4);
static_assert(offsetof(SlowObjDef, unused_08) == 0x8);
static_assert(sizeof(SlowObjDef) == 0xC);

}  // namespace gamecore
