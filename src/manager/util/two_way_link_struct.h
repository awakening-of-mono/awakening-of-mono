#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 12-byte PS2 node the *TwoWayLink functions walk: InitTwoWayLink zeroes prev/next and stores the owner,
// GetTwoWayLinkNext / GetTwoWayLinkData read +0x4 / +0x8. A list head is a node whose next is the first entry.
struct TwoWayLinkNode {  // guess
    std::int32_t prev;   // guess
    std::int32_t next;
    std::int32_t data;
};
static_assert(offsetof(TwoWayLinkNode, prev) == 0x0);
static_assert(offsetof(TwoWayLinkNode, next) == 0x4);
static_assert(offsetof(TwoWayLinkNode, data) == 0x8);
static_assert(sizeof(TwoWayLinkNode) == 0xC);

}  // namespace manager
