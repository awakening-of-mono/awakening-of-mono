#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A record of the default_editWork sheet (_EditWorkDefaultFile, 0xC). sound3DCalc hands +8 of the
// EditWorkDefaultFile_seParam record to getEditWorkInitData.
struct EditWorkDefaultFile {
    std::uint8_t pad00[0x8];
    std::uint32_t editWork;  // guess
};
static_assert(offsetof(EditWorkDefaultFile, pad00) == 0x0);
static_assert(offsetof(EditWorkDefaultFile, editWork) == 0x8);
static_assert(sizeof(EditWorkDefaultFile) == 0xC);

// One 12-byte entry of the seParam edit work, indexed by bits 18-27 of the voice node's +8 word. sound3DCalc keeps
// full volume inside min(inner, mid), falls off to mid, then to outer (outer 0 = no outer band); a negative inner
// inverts the volume.
struct Se3DParam {     // guess
    float innerRange;  // guess
    float midRange;    // guess
    float outerRange;  // guess
};
static_assert(offsetof(Se3DParam, innerRange) == 0x0);
static_assert(offsetof(Se3DParam, midRange) == 0x4);
static_assert(offsetof(Se3DParam, outerRange) == 0x8);
static_assert(sizeof(Se3DParam) == 0xC);

}  // namespace manager
