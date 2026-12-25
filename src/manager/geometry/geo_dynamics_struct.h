#pragma once

#include <cstddef>
#include <cstdint>

// LayoutClass +0x19C: initLayoutCollisionWork allocates 0x90 bytes and stores it, or stores 0.
// ResetCharacterObjGeoDynamics and GetLayoutClassWindGeometry write it.
namespace manager {

struct GeoDynamics {
    float groundVelocity[4];         // guess
    float lastGroundVelocity[4];     // guess
    float geometryPointPos[4];       // guess
    float groundVelocityDelta[4];    // guess
    float groundRotAxis[4];          // guess
    float groundRotSpeed[4];         // guess
    float relativeWind[4];           // guess
    float wind[4];                   // guess
    float relativeWindSpeed;         // guess
    float windSpeedAgainstVelocity;  // guess
    float groundVelocityDeltaLen;    // guess
    std::int8_t warped;              // guess
    std::int8_t unused_8D;           // only zeroed
    std::int8_t lastHasGeometryPointer;  // guess
    std::uint8_t pad8F;
};
static_assert(offsetof(GeoDynamics, groundVelocity) == 0x00);
static_assert(offsetof(GeoDynamics, lastGroundVelocity) == 0x10);
static_assert(offsetof(GeoDynamics, geometryPointPos) == 0x20);
static_assert(offsetof(GeoDynamics, groundVelocityDelta) == 0x30);
static_assert(offsetof(GeoDynamics, groundRotAxis) == 0x40);
static_assert(offsetof(GeoDynamics, groundRotSpeed) == 0x50);
static_assert(offsetof(GeoDynamics, relativeWind) == 0x60);
static_assert(offsetof(GeoDynamics, wind) == 0x70);
static_assert(offsetof(GeoDynamics, relativeWindSpeed) == 0x80);
static_assert(offsetof(GeoDynamics, windSpeedAgainstVelocity) == 0x84);
static_assert(offsetof(GeoDynamics, groundVelocityDeltaLen) == 0x88);
static_assert(offsetof(GeoDynamics, warped) == 0x8C);
static_assert(offsetof(GeoDynamics, unused_8D) == 0x8D);
static_assert(offsetof(GeoDynamics, lastHasGeometryPointer) == 0x8E);
static_assert(sizeof(GeoDynamics) == 0x90);

}  // namespace manager
