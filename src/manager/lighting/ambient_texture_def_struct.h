#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// A row of the ambient_texture sheet (_AmbientTextureDef, 0x10, ref 4). initAmbientLightObj hands the texture and
// the two tile words to CreateAmbientLightObj as AmbientLightClass's three words.
struct AmbientTextureDef {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void> texListRef;  // the _TexListDef sheet; its first row's texture is used  // guess
    std::int32_t tileX;                          // guess
    std::int32_t tileY;                          // guess
};
static_assert(offsetof(AmbientTextureDef, texListRef) == 0x4);
static_assert(offsetof(AmbientTextureDef, tileX) == 0x8);
static_assert(offsetof(AmbientTextureDef, tileY) == 0xC);
static_assert(sizeof(AmbientTextureDef) == 0x10);

}  // namespace manager
