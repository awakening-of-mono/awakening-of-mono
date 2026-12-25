#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// _ScrIntrDef (sheet type 112, 0x18 bytes, no refs). scriptIntrSegDelete walks the sheet 0x18 apart.
struct ScrIntrDef {
    union {
        std::uint64_t flagsWord;  // read with ld by scriptIntrSignal / scriptIntrEntryChildThread  // guess
        struct {
            std::int32_t priority;     // scriptIntrSignal keeps the record whose word 0 is larger  // guess
            std::uint32_t groupFlags;  // bit 0 jumpGroup initialised, bit 1 childGroup initialised  // guess
        };
    };
    std::uint32_t jumpGroup[2];   // isys group of the scriptIntrEntryJump listeners  // guess
    std::uint32_t childGroup[2];  // isys group of the scriptIntrEntryChildThread contexts  // guess
};
static_assert(offsetof(ScrIntrDef, flagsWord) == 0x0);
static_assert(offsetof(ScrIntrDef, priority) == 0x0);
static_assert(offsetof(ScrIntrDef, groupFlags) == 0x4);
static_assert(offsetof(ScrIntrDef, jumpGroup) == 0x8);
static_assert(offsetof(ScrIntrDef, childGroup) == 0x10);
static_assert(sizeof(ScrIntrDef) == 0x18);
// ScrIntrDef::groupFlags, also read as bits 32 and up of flagsWord.
inline constexpr std::uint32_t kScrIntrJumpGroupInit = 0x1u;
inline constexpr std::uint32_t kScrIntrChildGroupInit = 0x2u;
inline constexpr int kScrIntrGroupFlagsShift = 32;

}  // namespace manager
