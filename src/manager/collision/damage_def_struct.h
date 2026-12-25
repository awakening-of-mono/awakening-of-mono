#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// One entry of DamageDef::damageTable, picked by damageTableTypeCell (`idx * 8`).
struct DamageDefTableEntry {  // guess
    std::int32_t sheetType;   // GetDamagerClassDamageSheetType returns it  // guess
    float damage;             // guess
};
static_assert(offsetof(DamageDefTableEntry, sheetType) == 0x0);
static_assert(offsetof(DamageDefTableEntry, damage) == 0x4);
static_assert(sizeof(DamageDefTableEntry) == 0x8);

// A `_DamageDef` record (csv damage_def, 0x2C, refs 0x24 and 0x28): what DamageClass::damageDef points to.
// DamageDef::reactionType: the turn processCharacterActionDamage gives the hit character; any other
// value leaves it unturned.
enum DamageReactionType : std::int32_t {
    kDamageReactionFacePush = 33,  // yaw toward the push's source; guess
    kDamageReactionAxisX = 34,     // yaw to the hit geometry's +X
    kDamageReactionAxisNegX = 35,
    kDamageReactionAxisY = 36,
    kDamageReactionAxisNegY = 37,
    kDamageReactionAxisZ = 38,
    kDamageReactionAxisNegZ = 39,
};

struct DamageDef {
    std::uint8_t pad00[0x4];
    std::uint32_t filterCallback;  // testDamageLetterSphere's hit filter, called with the target object  // guess
    union {
        std::int32_t lockWord;  // the word testDamageLetter* tests kDamageDefLineOfSight in (lw)  // guess
        struct {
            std::int16_t lockPower;  // compared with DamageClass::damageLock  // guess
            std::uint8_t pad0A[0x2];
        };
    };
    float lockFrames;                                     // guess
    DamageDefTableEntry damageTable[2];                   // guess
    std::int32_t reactionType;                            // switched on by processCharacterActionDamage  // guess
    ::kernel::ps2mem::BackRef<void> reactionGeometryRef;  // dispatchEntitySubAction resolves it  // guess
    ::kernel::ps2mem::BackRef<void> hitEffectRef;         // handed to ExecEff  // guess
};
static_assert(offsetof(DamageDef, filterCallback) == 0x4);
static_assert(offsetof(DamageDef, lockWord) == 0x8);
static_assert(offsetof(DamageDef, lockPower) == 0x8);
static_assert(offsetof(DamageDef, lockFrames) == 0xC);
static_assert(offsetof(DamageDef, damageTable) == 0x10);
static_assert(offsetof(DamageDef, reactionType) == 0x20);
static_assert(offsetof(DamageDef, reactionGeometryRef) == 0x24);
static_assert(offsetof(DamageDef, hitEffectRef) == 0x28);
static_assert(sizeof(DamageDef) == 0x2C);

}  // namespace manager
