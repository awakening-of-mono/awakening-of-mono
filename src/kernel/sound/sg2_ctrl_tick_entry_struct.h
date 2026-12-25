#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// One of the 16 entries of sg2CtrlTickProcTable: the tick proc Sg2CtrlTickProc calls, and the count of ticks since the
// entry was set.
struct Sg2CtrlTickEntry {
    std::int32_t func;  // a PS2 code address; nopFileCallback when free
    std::int32_t ticks;
};
static_assert(offsetof(Sg2CtrlTickEntry, func) == 0x0);
static_assert(offsetof(Sg2CtrlTickEntry, ticks) == 0x4);
static_assert(sizeof(Sg2CtrlTickEntry) == 0x8);

}  // namespace kernel
