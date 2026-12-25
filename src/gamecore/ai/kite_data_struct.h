#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// NICO type _KiteData (kite_data, 0x18, refs +0x0/+0x4): the record resolveSetupRecordScale reaches through the
// kite's setup chain.
struct KiteData {
    std::uint32_t landMotionRef;  // packed sheet reference to the MotionKind the land time is measured on  // guess
    std::uint32_t stateMotionRef;  // MotionKind checkNestedLinkRecordMatch compares with the current one  // guess
    float surprisedArea;     // AI_SetSurprisedArea's argument  // guess
    float layoutRadius;      // guess
    float layoutHalfHeight;  // guess
    float sightRadius;       // guess
};
static_assert(offsetof(KiteData, landMotionRef) == 0x0);
static_assert(offsetof(KiteData, stateMotionRef) == 0x4);
static_assert(offsetof(KiteData, surprisedArea) == 0x8);
static_assert(offsetof(KiteData, layoutRadius) == 0xC);
static_assert(offsetof(KiteData, layoutHalfHeight) == 0x10);
static_assert(offsetof(KiteData, sightRadius) == 0x14);
static_assert(sizeof(KiteData) == 0x18);

}  // namespace gamecore
