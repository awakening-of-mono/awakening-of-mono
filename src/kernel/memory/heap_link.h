#pragma once

#include <cstdint>

#include "malloc_alloc_struct.h"
#include "ps2_memory.h"

// Host layout, not in the binary. Every 24-bit heap header field --
// a block's size and requested size, its physical next/prev, its free-list prev or garbage-callback param, its owner
// partition, and a partition's free table and first block -- keeps bits 0..23 in its PS2 word exactly as the binary
// packs them; bits 24..31 live in ps2mem::heapShadow, one byte per PS2 word of EE RAM. The owner's
// fourth byte sits in the slot of word 7 (freeNext, a raw 32-bit link). These accessors are the only readers and
// writers of those fields; below 64 MB every shadow byte stays 0 and they reduce to the binary's masks. With the heap
// window rebased (ps2mem::HOST_REBASE) every link needs its shadow byte.
#define AOM_HEAPLINK_HAS_SHADOW 1

namespace kernel {
namespace heaplink {

// The shadow byte of the word at w, or null outside the shadow (it then reads 0 and a write is dropped).
inline std::uint8_t* shadowOf(const std::uint32_t& w) {
    const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(&w);
    if constexpr (ps2mem::kMovable) {
        // Low RAM and the window do not overlap in their low 28 bits.
        const bool eeRam = a < ps2mem::LOW_RAM_END || (a >= ps2mem::INFO_AREA_BASE && a < ps2mem::MAIN_RAM_LIMIT);
        return eeRam && ps2mem::heapShadow != nullptr ? ps2mem::heapShadow + ((a & 0x0FFFFFFFu) >> 2) : nullptr;
    }
    return a < ps2mem::MAIN_RAM_LIMIT && ps2mem::heapShadow != nullptr ? ps2mem::heapShadow + (a >> 2) : nullptr;
}

inline std::uint32_t shadowByte(const std::uint32_t& w) {
    const std::uint8_t* const s = shadowOf(w);
    return s != nullptr ? static_cast<std::uint32_t>(*s) << 24 : 0u;
}

// Written only when it changes, so the shadow of a heap that stays below 64 MB is never touched.
inline void setShadowByte(std::uint32_t& w, std::uint32_t v) {
    if (std::uint8_t* const s = shadowOf(w)) {
        const std::uint8_t hi = static_cast<std::uint8_t>(v >> 24);
        if (*s != hi)
            *s = hi;
    }
}

// A 24-bit field as a whole word count or word address.
inline std::uint32_t lnk(const std::uint32_t& w) {
    return (w & kMallocWordMask) | shadowByte(w);
}

// Writes a field, keeping the word's top byte.
inline void setLnk(std::uint32_t& w, std::uint32_t v) {
    w = (w & kMallocTopByteMask) | (v & kMallocWordMask);
    setShadowByte(w, v);
}

inline std::uint32_t lnkAddr(const std::uint32_t& w) {
    return lnk(w) << 2;
}

inline void setLnkAddr(std::uint32_t& w, std::uint32_t addr) {
    setLnk(w, addr >> 2);
}

// The owner partition's address: bytes 03/07/0B hold bits 0..23 of ptn >> 2.
inline std::uint32_t owner(const MallocAlloc& d) {
    return (shadowByte(d.freeNext) | (static_cast<std::uint32_t>(d.ownerPartitionHi) << 16) |
            (static_cast<std::uint32_t>(d.ownerPartitionMid) << 8) | d.ownerPartitionLo)
           << 2;
}

inline void setOwner(MallocAlloc& d, std::uint32_t ptn) {
    const std::uint32_t pk = ptn >> 2;
    d.ownerPartitionLo = static_cast<std::uint8_t>(pk);
    d.ownerPartitionMid = static_cast<std::uint8_t>(pk >> 8);
    d.ownerPartitionHi = static_cast<std::uint8_t>(pk >> 16);
    setShadowByte(d.freeNext, pk);
}

}  // namespace heaplink
}  // namespace kernel
