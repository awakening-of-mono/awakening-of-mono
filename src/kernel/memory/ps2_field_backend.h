#pragma once

#include <cstdint>
#include <type_traits>
#include "ps2_memory.h"

// Field types for PS2 structs read in place. A host T* is 8 bytes and would cover the next field, so a
// pointer field holds the 4-byte EE address. Layout convention: every field carries
// static_assert(offsetof(S, f) == 0xNN), plus one static_assert on sizeof(S).
namespace kernel {
namespace ps2mem {

// A 4-byte pointer field. get() maps the EE address like ps2ptr (page 0 through the low-RAM shadow).
template <class T> struct Ptr32 {
    std::uint32_t addr;

    T* get() const { return ps2ptr<T>(addr); }
    T* operator->() const { return get(); }
    explicit operator bool() const { return addr != 0; }
};

// A packed back-reference word: bits 0..17 = byte offset back from the word to the owner's pointer,
// bits 18..29 = element index into the owner's array of T. The resolution (owner, DldSysUndefSymbol
// test, descriptor stride) stays at each call site: the binary inlines it with per-site variations.
inline constexpr std::uint32_t kBackRefOffsetMask = 0x0003ffffu;
inline constexpr std::uint32_t kBackRefIndexShift = 18;
inline constexpr std::uint32_t kBackRefIndexMask = 0x0fffu;

template <class T> struct BackRef {
    std::uint32_t word;

    std::uint32_t back() const { return word & kBackRefOffsetMask; }
    std::uint32_t index() const { return (word >> kBackRefIndexShift) & kBackRefIndexMask; }
};

static_assert(sizeof(Ptr32<void>) == 4 && std::is_trivial_v<Ptr32<int>> && std::is_standard_layout_v<Ptr32<int>>);
static_assert(sizeof(BackRef<void>) == 4 && std::is_trivial_v<BackRef<int>> && std::is_standard_layout_v<BackRef<int>>);

}  // namespace ps2mem
}  // namespace kernel

#include "../isys/sheet_header_struct.h"
