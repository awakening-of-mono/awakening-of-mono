#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The head of an edit-work block: getEditWorkSize checks the magic and returns +0x4; getEditWorkInitData and
// getEditWorkDebugHeader add the +0x8 / +0xC offsets to the block's own address.
struct EditWorkHeader {           // guess
    std::uint32_t magic;          // 0x53494442, "BDIS"  // guess
    std::int32_t size;            // guess
    std::int32_t initDataOffset;  // guess
    std::int32_t debugOffset;     // 0: no debug data  // guess
};
static_assert(offsetof(EditWorkHeader, magic) == 0x0);
static_assert(offsetof(EditWorkHeader, size) == 0x4);
static_assert(offsetof(EditWorkHeader, initDataOffset) == 0x8);
static_assert(offsetof(EditWorkHeader, debugOffset) == 0xC);

}  // namespace manager
