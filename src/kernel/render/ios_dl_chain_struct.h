#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// One layer's chain in a display-list bank: layerNum + 1 of them, 48 bytes apart. +0x00 and +0x10
// are DMA tags; iosDlChainHead links a packet in at head, iosDlChainTail at tail.
struct IosDlChain {
    std::uint64_t dmaTagA;      // guess
    std::uint32_t dmaTagAVif0;  // guess
    std::uint32_t dmaTagAVif1;  // guess
    std::uint64_t dmaTagB;      // guess
    std::uint32_t dmaTagBVif0;  // guess
    std::uint32_t dmaTagBVif1;  // guess
    std::uint32_t head;
    std::uint32_t tail;
    std::uint8_t pad28[0x8];
};
static_assert(offsetof(IosDlChain, dmaTagA) == 0x0);
static_assert(offsetof(IosDlChain, dmaTagAVif0) == 0x8);
static_assert(offsetof(IosDlChain, dmaTagAVif1) == 0xC);
static_assert(offsetof(IosDlChain, dmaTagB) == 0x10);
static_assert(offsetof(IosDlChain, dmaTagBVif0) == 0x18);
static_assert(offsetof(IosDlChain, dmaTagBVif1) == 0x1C);
static_assert(offsetof(IosDlChain, head) == 0x20);
static_assert(offsetof(IosDlChain, tail) == 0x24);
static_assert(offsetof(IosDlChain, pad28) == 0x28);
static_assert(sizeof(IosDlChain) == 0x30);

}  // namespace kernel
