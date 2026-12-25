#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The judge volume class (GetJudgeVolumeClass, InitJudgeVolumeClass, FlushJudgeVolumeClassImmediate,
// GetJudgeVolumeClassObjectGroup). Embedded in CharacterClass at +0x2A0; ScriptAnimationClass holds a pointer
// to one at +0x33C.
struct JudgeVolumeClass {
    std::int32_t
        groupCount;  // InitJudgeVolumeClass stores the resource count; Flush and ByLabel loop over it  // guess
    std::uint32_t objectGroup;
    std::uint32_t label;
};
static_assert(offsetof(JudgeVolumeClass, groupCount) == 0x0);
static_assert(offsetof(JudgeVolumeClass, objectGroup) == 0x4);
static_assert(offsetof(JudgeVolumeClass, label) == 0x8);
static_assert(sizeof(JudgeVolumeClass) == 0xC);

}  // namespace manager
