#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// CreateScriptAnimationSequence's argument. No sizeof assert: +0x28 is the last member read.
struct ScriptAnimationSequenceRec {
    std::uint32_t animDefSegElement;  // guess
    std::uint32_t partition;          // guess
    std::uint32_t geometryPointer;    // guess
    std::uint32_t offsetPosPtr;       // guess
    std::uint32_t quatPtr;            // guess
    std::uint32_t scalePtr;           // guess
    std::uint32_t parentObj;          // guess
    std::uint32_t threadEntry;        // guess
    std::int32_t playWorkArg;         // SetScriptAnimationSinglePlay hands it to PlayScriptAnimationSequence  // guess
    std::uint32_t followCollisionSurface;  // guess
    std::int32_t stackSize;  // guess
};
static_assert(offsetof(ScriptAnimationSequenceRec, animDefSegElement) == 0x00);
static_assert(offsetof(ScriptAnimationSequenceRec, partition) == 0x04);
static_assert(offsetof(ScriptAnimationSequenceRec, geometryPointer) == 0x08);
static_assert(offsetof(ScriptAnimationSequenceRec, offsetPosPtr) == 0x0C);
static_assert(offsetof(ScriptAnimationSequenceRec, quatPtr) == 0x10);
static_assert(offsetof(ScriptAnimationSequenceRec, scalePtr) == 0x14);
static_assert(offsetof(ScriptAnimationSequenceRec, parentObj) == 0x18);
static_assert(offsetof(ScriptAnimationSequenceRec, threadEntry) == 0x1C);
static_assert(offsetof(ScriptAnimationSequenceRec, playWorkArg) == 0x20);
static_assert(offsetof(ScriptAnimationSequenceRec, followCollisionSurface) == 0x24);
static_assert(offsetof(ScriptAnimationSequenceRec, stackSize) == 0x28);

}  // namespace manager
