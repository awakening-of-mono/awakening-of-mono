#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// The record cell::kernel::gsRegListState points at. Every word is a 32-bit PS2 address or count.
struct GsReglist {
    std::uint32_t dmaTagAddr;  // guess
    std::uint32_t listStart;   // guess
    std::uint32_t gifTagAddr;  // guess
    std::uint32_t packetPtr;
    std::uint32_t dmaQwc;      // guess
    std::uint32_t directQwc;   // guess
    std::uint32_t nloop;       // guess
    std::uint32_t dropWrites;  // guess
};
static_assert(offsetof(GsReglist, dmaTagAddr) == 0x0);
static_assert(offsetof(GsReglist, listStart) == 0x4);
static_assert(offsetof(GsReglist, gifTagAddr) == 0x8);
static_assert(offsetof(GsReglist, packetPtr) == 0xC);
static_assert(offsetof(GsReglist, dmaQwc) == 0x10);
static_assert(offsetof(GsReglist, directQwc) == 0x14);
static_assert(offsetof(GsReglist, nloop) == 0x18);
static_assert(offsetof(GsReglist, dropWrites) == 0x1C);
static_assert(sizeof(GsReglist) == 0x20);

}  // namespace kernel
