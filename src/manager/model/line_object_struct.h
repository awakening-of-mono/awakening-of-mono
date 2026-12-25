#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The flag bits of LineObjectWork::typeAndFlags, which every writer and lineObjectFlip move as one doubleword.
enum : std::uint64_t {
    kLineObjectLive = 1ull << 32,       // set by every create; lineObjectFlip draws only these  // guess
    kLineObjectBillboard = 1ull << 33,  // lineObjectFlip's billboard arm  // guess
};

// A lineObjectTypeTable entry: the 2-buffer packet header lineObjectInit's allocators build. lineObjectFlip
// toggles flip each frame and the draws chain packets[flip].
struct LineObjectTypeDesc {  // guess
    std::uint32_t unused_count;  // the allocators' header count (0, 4, 10, 12, 14); written, never read; guess
    std::int32_t flip;         // guess
    std::uint32_t packets[2];  // guess
};
static_assert(offsetof(LineObjectTypeDesc, unused_count) == 0x0);
static_assert(offsetof(LineObjectTypeDesc, flip) == 0x4);
static_assert(offsetof(LineObjectTypeDesc, packets) == 0x8);

// lineObjectCreatef and lineObjectDispImmediate: _isysCreateObj kind 27, 416 bytes. packet20 is the DMA
// packets the two passes build.
struct LineObjectWork {
    std::uint8_t pad00[0x20];
    std::uint8_t packet20[0x120];
    float matrix140[16];
    float scale[3];  // guess
    std::uint8_t pad18C[0x4];
    union {
        std::uint64_t typeAndFlags;  // guess
        struct {
            std::uint32_t typeDesc;  // the lineObjectTypeTable entry; its +4 word is the flip parity  // guess
            std::uint8_t pad194[0x4];
        };
    };
    std::uint8_t pad198[0x8];
};
static_assert(offsetof(LineObjectWork, packet20) == 0x20);
static_assert(offsetof(LineObjectWork, matrix140) == 0x140);
static_assert(offsetof(LineObjectWork, scale) == 0x180);
static_assert(offsetof(LineObjectWork, typeAndFlags) == 0x190);
static_assert(offsetof(LineObjectWork, typeDesc) == 0x190);
static_assert(sizeof(LineObjectWork) == 0x1A0);

}  // namespace manager
