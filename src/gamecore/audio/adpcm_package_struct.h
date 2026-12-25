#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A record of the adpcm-package-def sheet (_AdpcmPackage, 0x10). initAdpcmPackage files it by kind;
// envBgmAttributeDispatch takes the kind-2 packages of the player's area and walks their orient records.
struct AdpcmPackage {
    std::int32_t kind;                        // guess
    ::kernel::ps2mem::BackRef<void> orients;  // guess
    std::uint8_t pad08[0x4];
    std::int32_t area;  // guess
};
static_assert(offsetof(AdpcmPackage, kind) == 0x0);
static_assert(offsetof(AdpcmPackage, orients) == 0x4);
static_assert(offsetof(AdpcmPackage, area) == 0xC);
static_assert(sizeof(AdpcmPackage) == 0x10);

}  // namespace gamecore
