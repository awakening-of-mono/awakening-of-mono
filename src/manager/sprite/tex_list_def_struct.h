#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A row of the texlist_def sheet (_TexListDef, 0x14, no refs). +0xC holds the loaded texture that texScaleClutAlpha
// and the sprite draws take; the other words have no reader in the ported code.
struct TexListDef {
    std::uint8_t pad00[0xC];
    std::uint32_t texture;  // guess
    std::uint8_t pad10[0x4];
};
static_assert(offsetof(TexListDef, texture) == 0xC);
static_assert(sizeof(TexListDef) == 0x14);

}  // namespace manager
