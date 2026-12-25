#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// One 24-byte node of the isys object-link pool (cell isysObjNodePool). group points at the group
// whose head (+0) and tail (+2) halfwords index nodes; groupSrhNext / groupSrhPrev are the neighbour indices.
struct IsysLink {
    std::uint32_t owner;  // the IsysObj whose firstLink / lastLink chain holds this node  // guess
    std::uint32_t group;  // guess
    std::uint8_t pad08[0x4];
    std::uint8_t inUse;  // isysObjNodeUnlink clears it  // guess
    std::uint8_t pad0D[0x1];
    std::uint16_t groupSrhNext;
    std::uint16_t groupSrhPrev;  // guess
    std::uint16_t ownerNext;     // guess
    std::uint16_t ownerPrev;     // guess
    std::uint8_t pad16[0x2];
};
static_assert(offsetof(IsysLink, owner) == 0x0);
static_assert(offsetof(IsysLink, group) == 0x4);
static_assert(offsetof(IsysLink, pad08) == 0x8);
static_assert(offsetof(IsysLink, inUse) == 0xC);
static_assert(offsetof(IsysLink, pad0D) == 0xD);
static_assert(offsetof(IsysLink, groupSrhNext) == 0xE);
static_assert(offsetof(IsysLink, groupSrhPrev) == 0x10);
static_assert(offsetof(IsysLink, ownerNext) == 0x12);
static_assert(offsetof(IsysLink, ownerPrev) == 0x14);
static_assert(offsetof(IsysLink, pad16) == 0x16);
static_assert(sizeof(IsysLink) == 0x18);

// The two halfwords at IsysLink::group: the indices of the group's first and last node.
struct IsysGroupHead {   // guess
    std::uint16_t head;  // guess
    std::uint16_t tail;  // guess
};
static_assert(offsetof(IsysGroupHead, head) == 0x0);
static_assert(offsetof(IsysGroupHead, tail) == 0x2);
static_assert(sizeof(IsysGroupHead) == 0x4);

}  // namespace kernel
