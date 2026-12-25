#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// What GetAmbientLightClass returns: kind 0x14 object + 0x1C. CreateAmbientLightObj copies three words into it;
// GetAmbientColorC matches tiles on +4/+8 and reads the texture object at +0.
struct AmbientLightClass {
    std::uint32_t texObject;  // guess
    std::int32_t tileX;       // guess
    std::int32_t tileY;       // guess
};
static_assert(offsetof(AmbientLightClass, texObject) == 0x0);
static_assert(offsetof(AmbientLightClass, tileX) == 0x4);
static_assert(offsetof(AmbientLightClass, tileY) == 0x8);
static_assert(sizeof(AmbientLightClass) == 0xC);

// Kind 0x14: CreateAmbientLightObj makes 0x28-byte objects.
struct AmbientLightObj {
    ::kernel::IsysObj header;
    AmbientLightClass ambientLight1C;
};
static_assert(offsetof(AmbientLightObj, header) == 0x0);
static_assert(offsetof(AmbientLightObj, ambientLight1C) == 0x1C);
static_assert(sizeof(AmbientLightObj) == 0x28);

}  // namespace manager
