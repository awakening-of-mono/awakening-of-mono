#pragma once

#include <cstddef>
#include <cstdint>

#include "../character/control_def_rec_struct.h"

namespace manager {

// The 0xC0-byte block computeSecureParentLinkInfo fills (it seeds all 192 bytes from a constant table first). Its one
// caller passes CharaControlInput + 0x100, so the names follow that struct's tail.
struct SecureParentLinkInfo {      // guess
    std::int32_t turnYAngleValid;  // guess
    float turnYAngle;              // guess
    std::uint8_t pad08[0x8];
    float groundVelocityDeltaDir[4];  // guess
    float groundVelocityDir[4];       // guess
    float localLandingVelocity[4];    // guess
    float landingSpeedSq;             // guess
    float downAngleYZ;                // guess
    float downAngleXZ;                // guess
    float tiltAngle;                  // guess
    float localGroundVelocity[4];     // guess
    float negGroundVelocityDir[4];    // guess
    float groundVelocityHeading;      // guess
    float groundSpeedSq;              // guess
    std::uint8_t pad78[0x8];
    float negLocalWind[4];         // guess
    float windDir[4];              // guess
    float windHeading;             // guess
    std::int32_t damageSheetType;  // guess
    std::int32_t weaponDamaged;    // guess
    float damageAngleXZ;           // guess
    float damageAngleYZ;           // guess
    std::uint8_t padB4[0x4];
    float rootRotTiltAngle;  // guess
    std::uint8_t padBC[0x4];
};
static_assert(offsetof(SecureParentLinkInfo, turnYAngleValid) == 0x00);
static_assert(offsetof(SecureParentLinkInfo, turnYAngle) == 0x04);
static_assert(offsetof(SecureParentLinkInfo, groundVelocityDeltaDir) == 0x10);
static_assert(offsetof(SecureParentLinkInfo, groundVelocityDir) == 0x20);
static_assert(offsetof(SecureParentLinkInfo, localLandingVelocity) == 0x30);
static_assert(offsetof(SecureParentLinkInfo, landingSpeedSq) == 0x40);
static_assert(offsetof(SecureParentLinkInfo, downAngleYZ) == 0x44);
static_assert(offsetof(SecureParentLinkInfo, downAngleXZ) == 0x48);
static_assert(offsetof(SecureParentLinkInfo, tiltAngle) == 0x4C);
static_assert(offsetof(SecureParentLinkInfo, localGroundVelocity) == 0x50);
static_assert(offsetof(SecureParentLinkInfo, negGroundVelocityDir) == 0x60);
static_assert(offsetof(SecureParentLinkInfo, groundVelocityHeading) == 0x70);
static_assert(offsetof(SecureParentLinkInfo, groundSpeedSq) == 0x74);
static_assert(offsetof(SecureParentLinkInfo, negLocalWind) == 0x80);
static_assert(offsetof(SecureParentLinkInfo, windDir) == 0x90);
static_assert(offsetof(SecureParentLinkInfo, windHeading) == 0xA0);
static_assert(offsetof(SecureParentLinkInfo, damageSheetType) == 0xA4);
static_assert(offsetof(SecureParentLinkInfo, weaponDamaged) == 0xA8);
static_assert(offsetof(SecureParentLinkInfo, damageAngleXZ) == 0xAC);
static_assert(offsetof(SecureParentLinkInfo, damageAngleYZ) == 0xB0);
static_assert(offsetof(SecureParentLinkInfo, rootRotTiltAngle) == 0xB8);
static_assert(sizeof(SecureParentLinkInfo) == 0xC0);

static_assert(offsetof(CharaControlInput, turnYAngleValid) == 0x100 + offsetof(SecureParentLinkInfo, turnYAngleValid));
static_assert(offsetof(CharaControlInput, turnYAngle) == 0x100 + offsetof(SecureParentLinkInfo, turnYAngle));
static_assert(offsetof(CharaControlInput, groundVelocityDeltaDirX) ==
              0x100 + offsetof(SecureParentLinkInfo, groundVelocityDeltaDir));
static_assert(offsetof(CharaControlInput, groundVelocityDirX) ==
              0x100 + offsetof(SecureParentLinkInfo, groundVelocityDir));
static_assert(offsetof(CharaControlInput, localLandingVelocityX) ==
              0x100 + offsetof(SecureParentLinkInfo, localLandingVelocity));
static_assert(offsetof(CharaControlInput, landingSpeedSq) == 0x100 + offsetof(SecureParentLinkInfo, landingSpeedSq));
static_assert(offsetof(CharaControlInput, downAngleYZ) == 0x100 + offsetof(SecureParentLinkInfo, downAngleYZ));
static_assert(offsetof(CharaControlInput, downAngleXZ) == 0x100 + offsetof(SecureParentLinkInfo, downAngleXZ));
static_assert(offsetof(CharaControlInput, tiltAngle) == 0x100 + offsetof(SecureParentLinkInfo, tiltAngle));
static_assert(offsetof(CharaControlInput, localGroundVelocityX) ==
              0x100 + offsetof(SecureParentLinkInfo, localGroundVelocity));
static_assert(offsetof(CharaControlInput, groundVelocityHeading) ==
              0x100 + offsetof(SecureParentLinkInfo, groundVelocityHeading));
static_assert(offsetof(CharaControlInput, groundSpeedSq) == 0x100 + offsetof(SecureParentLinkInfo, groundSpeedSq));
static_assert(offsetof(CharaControlInput, negLocalWindX) == 0x100 + offsetof(SecureParentLinkInfo, negLocalWind));
static_assert(offsetof(CharaControlInput, windHeading) == 0x100 + offsetof(SecureParentLinkInfo, windHeading));
static_assert(offsetof(CharaControlInput, damageSheetType) == 0x100 + offsetof(SecureParentLinkInfo, damageSheetType));
static_assert(offsetof(CharaControlInput, weaponDamaged) == 0x100 + offsetof(SecureParentLinkInfo, weaponDamaged));
static_assert(offsetof(CharaControlInput, damageAngleXZ) == 0x100 + offsetof(SecureParentLinkInfo, damageAngleXZ));
static_assert(offsetof(CharaControlInput, damageAngleYZ) == 0x100 + offsetof(SecureParentLinkInfo, damageAngleYZ));

}  // namespace manager
