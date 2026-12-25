#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The 16-byte record _SCRStartSpriteAnim and _SCRStartSpriteMenuAnim allocate from their p4, p5, p6 and p3: the
// sprite script copies it to its frame with ScrSpriteParamSetup and ends with ScrSpriteParamEnd. All four are PS2
// addresses.
struct ScrSpriteParam {
    std::uint32_t doneCell;     // ScrSpriteParamEnd stores 1 through it
    std::uint32_t runCell;      // the scripts loop while it holds non-zero
    std::uint32_t argCell;      // the script's own argument
    std::uint32_t endCallback;  // ScrSpriteParamEnd calls it with its second argument
};
static_assert(offsetof(ScrSpriteParam, runCell) == 0x4);
static_assert(offsetof(ScrSpriteParam, argCell) == 0x8);
static_assert(offsetof(ScrSpriteParam, endCallback) == 0xC);
static_assert(sizeof(ScrSpriteParam) == 0x10);

}  // namespace gamecore
