#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/geometry_pointer_struct.h"

namespace manager {

// The record InitSecureParentInfo, LinkSecureParentInfoByGP/ByDBPos and UnlinkSecureParentInfo work on.
struct SecureParentInfo {             // guess
    GeometryPointer geometryPointer;  // guess
    std::uint8_t link[0x8];           // guess
    std::uint32_t linkOwner;          // guess
    std::int32_t linked;              // guess
};
static_assert(offsetof(SecureParentInfo, geometryPointer) == 0x00);
static_assert(offsetof(SecureParentInfo, link) == 0x40);
static_assert(offsetof(SecureParentInfo, linkOwner) == 0x48);
static_assert(offsetof(SecureParentInfo, linked) == 0x4C);
static_assert(sizeof(SecureParentInfo) == 0x50);

}  // namespace manager
