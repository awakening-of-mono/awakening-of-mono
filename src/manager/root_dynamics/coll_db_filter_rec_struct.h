#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The record charnodeparent builds for GetCollisionDBCallBack and hands to charnodeparent_collDBFilterSelf as userData:
// nine motion flag words, then the two object words the filter compares. A stack record, no size.
struct CollDbFilterUserData {        // guess
    std::int32_t motionFlagBits[9];  // guess
    std::uint8_t pad24[0x1C];
    std::int32_t selfObj;            // guess
    std::int32_t parentGeometryObj;  // guess
};
static_assert(offsetof(CollDbFilterUserData, motionFlagBits) == 0x00);
static_assert(offsetof(CollDbFilterUserData, selfObj) == 0x40);
static_assert(offsetof(CollDbFilterUserData, parentGeometryObj) == 0x44);

}  // namespace manager
