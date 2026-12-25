#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// intcHandlerTable: 11 records of 12 bytes (retail iosAddIntcHandler: a2 += 12, sltiu a3,11).
struct IntcHandlerEntry {
    std::int32_t intc;     // guess
    std::int32_t cause;    // guess
    std::int32_t handler;  // guess
};

static_assert(sizeof(IntcHandlerEntry) == 0xC);
static_assert(offsetof(IntcHandlerEntry, intc) == 0x00);
static_assert(offsetof(IntcHandlerEntry, cause) == 0x04);
static_assert(offsetof(IntcHandlerEntry, handler) == 0x08);

}  // namespace kernel
