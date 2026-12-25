#pragma once

#include <cstddef>
#include <cstdint>
#include "damage_def_struct.h"
#include "damage_letter_rec_struct.h"
#include "../geometry/geometry_pointer_struct.h"

namespace manager {

// DamageClass::weaponType: what the attack letter came from, SendCharaAttackMsg's last argument (CheckDamageLetter
// stores it). The player's weapons follow WeaponId's names.
enum DamageWeaponType : std::int32_t {
    kDamageWeaponBound = -4,        // nico_SendPlayerBoundDamageMail
    kDamageWeaponFall = -3,         // nico_SendPlayerFallDownDamageMail, nico_SendSuicideMail
    kDamageWeaponNone = -1,         // InitDamageClass; a character's body attack
    kDamageWeaponSword = 0,         // the sword ray (testWeaponBoneCollision)
    kDamageWeaponBow = 1,           // an arrow
    kDamageWeaponHarpoon = 2,       // a harpoon
    kDamageWeaponWhistleBow = 3,    // a whistle arrow
    kDamageWeaponExplosiveBow = 4,  // an explosive arrow
    kDamageWeaponDive = 5,          // SCRPlayerSendDiveDamageLater (testWeaponBoneCollisionMode5)
};

// DamageClass::damageType, from its writers: InitDamageClass clears it, setDamageSheetFromObj stores 1 with the hit
// geometry, CheckDamageLetter stores 2 when the letter's sender is the receiver itself and 3 (with the hit geometry)
// otherwise.
enum DamageType : std::int32_t {
    kDamageTypeNone = 0,
    kDamageTypeSheet = 1,       // guess
    kDamageTypeLetterSelf = 2,  // guess
    kDamageTypeLetter = 3,      // guess
};

// The damage class (GetDamageClass, InitDamageClass, ResetDamageClass, DecreaseDamageLockTime). Embedded in
// CharacterClass at +0x200 and in ScriptLayoutClass at +0x230.
struct DamageClass {
    std::uint32_t damageType;  // guess
    std::uint8_t pad04[0xC];
    GeometryPointer hitGeometryPointer;  // guess
    std::uint32_t damageDef;             // guess
    std::int32_t damageLock;
    float damageLockTime;
    float attackParam;         // CheckDamageLetter copies SendCharaAttackMsg's float argument here  // guess
    std::int32_t weaponType;   // guess
    float damageAmount;        // guess
    float lastSheetDamage;     // the sheet value last added into damageAmount (setDamageSheetFromObj)  // guess
    std::uint32_t offsetNode;  // guess
    std::uint32_t hasOffset;   // guess
    std::uint8_t pad74[0xC];
    float offset[4];    // guess
    float judgeRadius;  // guess
    std::uint32_t judgeExternalFunc;
    std::uint8_t pad98[0x8];
};
static_assert(offsetof(DamageClass, damageType) == 0x0);
static_assert(offsetof(DamageClass, hitGeometryPointer) == 0x10);
static_assert(offsetof(DamageClass, damageDef) == 0x50);
static_assert(offsetof(DamageClass, damageLock) == 0x54);
static_assert(offsetof(DamageClass, damageLockTime) == 0x58);
static_assert(offsetof(DamageClass, attackParam) == 0x5C);
static_assert(offsetof(DamageClass, weaponType) == 0x60);
static_assert(offsetof(DamageClass, damageAmount) == 0x64);
static_assert(offsetof(DamageClass, lastSheetDamage) == 0x68);
static_assert(offsetof(DamageClass, offsetNode) == 0x6C);
static_assert(offsetof(DamageClass, hasOffset) == 0x70);
static_assert(offsetof(DamageClass, offset) == 0x80);
static_assert(offsetof(DamageClass, judgeRadius) == 0x90);
static_assert(offsetof(DamageClass, judgeExternalFunc) == 0x94);
static_assert(sizeof(DamageClass) == 0xA0);

}  // namespace manager
