#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One record of the table behind the SH_FsEffectDEFAULT import: 0x60 apart, walked by
// applyFogColTextureCommand and indexed by ExecFogColMan.
struct FsEffect {
    std::uint32_t nameHash;     // guess
    std::uint32_t enableFlags;  // initFsEffect copies the record only when the top nibble is set  // guess
    std::uint8_t pad08[0x10];
    std::uint32_t flags;  // guess
    std::uint8_t pad1C[0x44];
};
static_assert(offsetof(FsEffect, nameHash) == 0x00);
static_assert(offsetof(FsEffect, enableFlags) == 0x04);
static_assert(offsetof(FsEffect, pad08) == 0x08);
static_assert(offsetof(FsEffect, flags) == 0x18);
static_assert(offsetof(FsEffect, pad1C) == 0x1C);
static_assert(sizeof(FsEffect) == 0x60);
// FsEffect::enableFlags: initFsEffect copies a record only with a bit of the top nibble set; the default-effect list
// sorts by the 28 bits below it (enableFlags << 4).
inline constexpr std::uint32_t kFsEffectEnableMask = 0xF0000000u;  // guess

}  // namespace manager
