#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 0x50-byte filter record charrootdyn_getCollisionDB builds on its stack and GetCollisionDBCallBack hands to
// the object filters and collisionSlideExceptionCheck.
struct CollisionFilterContext {      // guess
    std::uint32_t surfaceEnable[9];  // one per surface kind collisionSlideExceptionCheck can reject  // guess
    float normalYCos;                // from CharacterClass::collFilterNormalYCos  // guess
    float facingCos;                 // from CharacterClass::collFilterFacingCos  // guess
    std::uint8_t pad2C[0x4];
    float moveDir[4];         // guess
    std::uint32_t exceptObj;  // guess
    std::uint8_t pad44[0xC];
};
static_assert(offsetof(CollisionFilterContext, surfaceEnable) == 0x0);
static_assert(offsetof(CollisionFilterContext, normalYCos) == 0x24);
static_assert(offsetof(CollisionFilterContext, facingCos) == 0x28);
static_assert(offsetof(CollisionFilterContext, pad2C) == 0x2C);
static_assert(offsetof(CollisionFilterContext, moveDir) == 0x30);
static_assert(offsetof(CollisionFilterContext, exceptObj) == 0x40);
static_assert(offsetof(CollisionFilterContext, pad44) == 0x44);
static_assert(sizeof(CollisionFilterContext) == 0x50);

}  // namespace manager
