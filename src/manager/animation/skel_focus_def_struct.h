#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A row of the skelfocus_def sheet (_SkelFocusDef): a skeleton node to focus on, read by GetSkeletonFocusNodeDirect.
// The two words at 0 have no reader.
struct SkelFocusDef {
    std::uint32_t boneName;  // the name MatchLayoutChildrenAgainstNameTables matches  // guess
    std::uint8_t pad04[0x4];
    union {
        std::int32_t focusNode;            // guess
        std::uint16_t focusNodeHalves[2];  // [0]: the node index alone, as copyLayoutNodeIDs reads it  // guess
    };
};
static_assert(offsetof(SkelFocusDef, boneName) == 0x0);
static_assert(offsetof(SkelFocusDef, focusNode) == 0x8);
static_assert(offsetof(SkelFocusDef, focusNodeHalves) == 0x8);
static_assert(sizeof(SkelFocusDef) == 0xC);

}  // namespace manager
