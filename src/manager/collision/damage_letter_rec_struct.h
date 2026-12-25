#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/geometry_pointer_struct.h"

// Sizes: the copy lengths in SendDamageLetter (0x18), SendDamageCylinderLetter (0x2C), SendDamageBoxLetter (0x30) and
// SendVolumeShapeDamageLetter (0x3C), each followed by a 0x60 copy of the body.
namespace manager {

struct DamageSphereLetter {   // guess
    std::uint32_t ownerObj;   // guess
    float sphere[4];          // guess
    std::uint32_t damageDef;  // guess
};
static_assert(offsetof(DamageSphereLetter, ownerObj) == 0x0);
static_assert(offsetof(DamageSphereLetter, sphere) == 0x4);
static_assert(offsetof(DamageSphereLetter, damageDef) == 0x14);
static_assert(sizeof(DamageSphereLetter) == 0x18);

struct DamageBoxLetter {
    std::uint32_t ownerObj;   // guess
    float pos[3];             // guess
    float quat[4];            // guess
    float extent[3];          // guess
    std::uint32_t damageDef;  // guess
};
static_assert(offsetof(DamageBoxLetter, ownerObj) == 0x0);
static_assert(offsetof(DamageBoxLetter, pos) == 0x4);
static_assert(offsetof(DamageBoxLetter, quat) == 0x10);
static_assert(offsetof(DamageBoxLetter, extent) == 0x20);
static_assert(offsetof(DamageBoxLetter, damageDef) == 0x2C);
static_assert(sizeof(DamageBoxLetter) == 0x30);

struct DamageCylinderLetter {
    std::uint32_t ownerObj;   // guess
    float pos[3];             // guess
    float quat[4];            // guess
    float radiusHeight[2];    // guess
    std::uint32_t damageDef;  // guess
};
static_assert(offsetof(DamageCylinderLetter, ownerObj) == 0x0);
static_assert(offsetof(DamageCylinderLetter, pos) == 0x4);
static_assert(offsetof(DamageCylinderLetter, quat) == 0x10);
static_assert(offsetof(DamageCylinderLetter, radiusHeight) == 0x20);
static_assert(offsetof(DamageCylinderLetter, damageDef) == 0x28);
static_assert(sizeof(DamageCylinderLetter) == 0x2C);

struct DamageVolumeShapeLetter {
    std::uint32_t ownerObj;  // guess
    float pos[3];            // guess
    float quat[4];           // guess
    float extent[3];         // guess
    float shapeParam0;       // scaleData[1]; the judge volume info +0x54 (cone angle, scale by shape)  // guess
    float shapeParam1;       // scaleData[0]; the judge volume info +0x58  // guess
    std::uint32_t damageDef;  // guess
    std::int32_t shapeType;   // guess
};
static_assert(offsetof(DamageVolumeShapeLetter, ownerObj) == 0x0);
static_assert(offsetof(DamageVolumeShapeLetter, pos) == 0x4);
static_assert(offsetof(DamageVolumeShapeLetter, quat) == 0x10);
static_assert(offsetof(DamageVolumeShapeLetter, extent) == 0x20);
static_assert(offsetof(DamageVolumeShapeLetter, shapeParam0) == 0x2C);
static_assert(offsetof(DamageVolumeShapeLetter, shapeParam1) == 0x30);
static_assert(offsetof(DamageVolumeShapeLetter, damageDef) == 0x34);
static_assert(offsetof(DamageVolumeShapeLetter, shapeType) == 0x38);
static_assert(sizeof(DamageVolumeShapeLetter) == 0x3C);

struct DamageLetterBody {    // guess
    std::uint32_t isDirect;  // guess
    std::uint8_t pad04[0xC];
    std::int32_t ownerObj;   // guess
    std::int32_t damageDef;  // SendDirectDamageLetter stores its float f12 here instead  // guess
    float damageAmount;      // guess
    std::uint8_t pad1C[4];
    GeometryPointer geo20;
};
static_assert(offsetof(DamageLetterBody, isDirect) == 0x0);
static_assert(offsetof(DamageLetterBody, ownerObj) == 0x10);
static_assert(offsetof(DamageLetterBody, damageDef) == 0x14);
static_assert(offsetof(DamageLetterBody, damageAmount) == 0x18);
static_assert(offsetof(DamageLetterBody, geo20) == 0x20);
static_assert(sizeof(DamageLetterBody) == 0x60);

// Region A of the damage letter type: damageLetterRegionACtor clears +0x00 and fills +0x10..+0x50.
struct DamageLetterRegionA {   // guess
    std::uint32_t filterFunc;  // guess
    std::uint8_t pad04[0xC];
    std::uint8_t bytes10[0x40];
};
static_assert(offsetof(DamageLetterRegionA, filterFunc) == 0x0);
static_assert(offsetof(DamageLetterRegionA, bytes10) == 0x10);

}  // namespace manager
