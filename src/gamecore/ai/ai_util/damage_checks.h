#pragma once
#include "ai_util_vector_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../small_manager_work_struct.h"

namespace manager {
int32_t GetDamagerClassDamageSheetType(uint8_t* damagerClass);
}

namespace gamecore {

// Exact port of AI_CheckDamage_Reaction (RETAIL GAMECORE 0x4019A128)
// UPGRADED: mods -- AI_CheckDamage_Reaction is hookable
inline int32_t AI_CheckDamage_Reaction(void* obj) {
    AOM_MOD_HOOK(AI_CheckDamage_Reaction, obj);
    constexpr int32_t DAMAGE_SOURCE_REACTION = 28;  // 0x1C

    // Get damage info structure
    ::manager::DamageClass* damageInfo = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));  // 4019a0d8 / 4019a138

    // Check if we have damage info and damage type is 1
    bool hasDamageInfo = (damageInfo != nullptr);
    int32_t damageType = hasDamageInfo ? static_cast<int32_t>(damageInfo->damageType) : 0;
    bool isCorrectType = (damageType == ::manager::kDamageTypeSheet);

    if (!hasDamageInfo || !isCorrectType) {
        return 0;
    }

    // Get damage source type
    int32_t sourceType =
        ::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(damageInfo));  // 4019a0fc / 4019a15c

    // Return 1 if source is reaction (28)
    return (sourceType == DAMAGE_SOURCE_REACTION) ? 1 : 0;
}

// Exact port of AI_CheckDamage_Sword (RETAIL GAMECORE 0x4019A0C8)
// UPGRADED: mods -- AI_CheckDamage_Sword is hookable
inline int32_t AI_CheckDamage_Sword(void* obj) {
    AOM_MOD_HOOK(AI_CheckDamage_Sword, obj);
    constexpr int32_t DAMAGE_SOURCE_SWORD = 29;  // 0x1D

    // Get damage info structure
    ::manager::DamageClass* damageInfo = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));  // 4019a0d8 / 4019a138

    if (damageInfo == nullptr) {
        return 0;
    }

    // Check if damage type is 1 (sword)
    int32_t damageType = static_cast<int32_t>(damageInfo->damageType);
    if (damageType != ::manager::kDamageTypeSheet) {
        return 0;
    }

    // Get damage source type
    int32_t sourceType =
        ::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(damageInfo));  // 4019a0fc / 4019a15c

    // Return 1 if source is sword (29)
    return (sourceType == DAMAGE_SOURCE_SWORD) ? 1 : 0;
}

// Exact port of AI_CheckDamage_Impact (RETAIL GAMECORE 0x4019A068)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018C3F0 -- rescheduled only
// UPGRADED: mods -- AI_CheckDamage_Impact is hookable
inline int32_t AI_CheckDamage_Impact(int32_t unread /* dead EABI slot, always 0 at every call site */, void* obj) {
    AOM_MOD_HOOK(AI_CheckDamage_Impact, unread, obj);
    constexpr int32_t DAMAGE_SOURCE_IMPACT = 4;

    ::manager::DamageClass* damageInfo = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));

    // 4019a080 `lw v1,0(v0)` is issued UNCONDITIONALLY, ahead of the null test.
    // Reading address 0 is harmless on the R5900 but faults on the host, so the load is guarded.
    // The result is unchanged: 4019a090 `and a1,a1,v1` forces the predicate to 0 when v0 == 0.
    const int32_t damageType = (damageInfo != nullptr) ? static_cast<int32_t>(damageInfo->damageType) : 0;

    if (!(damageInfo != nullptr && damageType == ::manager::kDamageTypeSheet)) {
        return 0;
    }

    const int32_t sourceType = ::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(damageInfo));

    return (sourceType == DAMAGE_SOURCE_IMPACT) ? 1 : 0;
}

// Exact port of AI_GetCurMotionKind (RETAIL GAMECORE 0x40199680):
// UPGRADED: mods -- AI_GetCurMotionKind is hookable
inline int32_t AI_GetCurMotionKind(int32_t objHandle) {
    AOM_MOD_HOOK(AI_GetCurMotionKind, objHandle);
    // 40199688 / 401996a8 jal 0x40045e38 [R_MIPS_26 'GetCharacterClass' sect=0 import]; the
    // delay slot is a bare nop, so a0 (objHandle) is forwarded unchanged.
    ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    return static_cast<int32_t>(objData->animation.curAnimation.addr);
}

// Exact port of AI_GetCurControlMode (RETAIL GAMECORE 0x401996A0):
// UPGRADED: mods -- AI_GetCurControlMode is hookable
inline int32_t AI_GetCurControlMode(int32_t objHandle) {
    AOM_MOD_HOOK(AI_GetCurControlMode, objHandle);
    // 40199688 / 401996a8 jal 0x40045e38 [R_MIPS_26 'GetCharacterClass' sect=0 import]; the
    // delay slot is a bare nop, so a0 (objHandle) is forwarded unchanged.
    ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    return static_cast<int32_t>(objData->controlMode);
}

std::uint8_t* GexInitCommonFunc(std::uint8_t* dbPlaneOut, std::uint8_t* quat, std::uint8_t* wallOut, std::uint8_t* obj,
                                std::int32_t flagT0, std::uint8_t* dirVec);

inline std::uint8_t* GexInitCommonFunc(std::uint8_t* dbPlaneOut, std::uint8_t* quat, std::uint8_t* wallOut,
                                       std::uint8_t* obj, std::int32_t flagT0, std::uint8_t* dirVec);
// Exact port of GexCeilInitFunc (PREVIEW GAMECORE 0x4019FE50):
// UPGRADED: mods -- GexCeilInitFunc is hookable
inline std::uint8_t* GexCeilInitFunc(uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut, uintptr_t obj,
                                     uintptr_t loadedCount) {
    AOM_MOD_HOOK(GexCeilInitFunc, dbPlaneOut, quat, wallOut, obj, loadedCount);
    float direction[4] = {};
    direction[1] = 1.0f;
    return GexInitCommonFunc(reinterpret_cast<std::uint8_t*>(dbPlaneOut), reinterpret_cast<std::uint8_t*>(quat),
                             reinterpret_cast<std::uint8_t*>(wallOut), reinterpret_cast<std::uint8_t*>(obj),
                             static_cast<std::int32_t>(loadedCount), reinterpret_cast<std::uint8_t*>(direction));
}

inline std::uint8_t* GexInitCommonFunc(std::uint8_t* dbPlaneOut, std::uint8_t* quat, std::uint8_t* wallOut,
                                       std::uint8_t* obj, std::int32_t flagT0, std::uint8_t* dirVec);
// Exact port of GexInitFunc (PREVIEW GAMECORE 0x4019FDC8):
// UPGRADED: mods -- GexInitFunc is hookable
inline std::uint8_t* GexInitFunc(uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut, uintptr_t obj,
                                 uintptr_t loadedCount) {
    AOM_MOD_HOOK(GexInitFunc, dbPlaneOut, quat, wallOut, obj, loadedCount);
    float direction[4] = {};
    direction[1] = -1.0f;
    return GexInitCommonFunc(reinterpret_cast<std::uint8_t*>(dbPlaneOut), reinterpret_cast<std::uint8_t*>(quat),
                             reinterpret_cast<std::uint8_t*>(wallOut), reinterpret_cast<std::uint8_t*>(obj),
                             static_cast<std::int32_t>(loadedCount), reinterpret_cast<std::uint8_t*>(direction));
}

std::uint8_t* GetInitWallFunc(float scale_, std::uint8_t* dbPlaneOut, std::uint8_t* quat, std::uint8_t* wallOut,
                              std::uint8_t* obj, std::int32_t flagT0, std::uint8_t* dirVec);

inline std::uint8_t* GetInitWallFunc(float scale_, std::uint8_t* dbPlaneOut, std::uint8_t* quat, std::uint8_t* wallOut,
                                     std::uint8_t* obj, std::int32_t flagT0, std::uint8_t* dirVec);
// Exact port of GexWallInitFunc (RETAIL GAMECORE 0x401B1998)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019FED8 -- degrees convert by one multiply with 0x3C8EFA35, not *pi/180
// UPGRADED: mods -- GexWallInitFunc is hookable
inline std::uint8_t* GexWallInitFunc(float scale, uintptr_t dbPlaneOut, uintptr_t quat, uintptr_t wallOut,
                                     uintptr_t obj, uintptr_t loadedCount) {
    AOM_MOD_HOOK(GexWallInitFunc, scale, dbPlaneOut, quat, wallOut, obj, loadedCount);
    // (deg * 0x3C8EFA35 * 32768) / pi, pi = 0x40490FDA; cvt.w.s truncates.
    const float pi = 0x1.921fb4p+1f;
    const int16_t angle = reinterpret_cast<const LayoutPoint*>(obj)->wallAngleDeg;
    const int16_t angleFixed =
        static_cast<int16_t>(static_cast<int32_t>((static_cast<float>(angle) * 0x1.1df46ap-6f * 32768.0f) / pi));
    float direction[4] = {};
    direction[0] = ::kernel::iosGetTableSin(angleFixed);
    direction[2] = ::kernel::iosGetTableCos(angleFixed);

    return GetInitWallFunc(scale, reinterpret_cast<std::uint8_t*>(dbPlaneOut), reinterpret_cast<std::uint8_t*>(quat),
                           reinterpret_cast<std::uint8_t*>(wallOut), reinterpret_cast<std::uint8_t*>(obj),
                           static_cast<std::int32_t>(loadedCount), reinterpret_cast<std::uint8_t*>(direction));
}

}  // namespace gamecore

// Exact port of AI_CheckDamage_Bow (RETAIL GAMECORE 0x40199FC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018C3A8 -- arrow kinds 1, 2 and 4 count, preview only 1
// UPGRADED: mods -- AI_CheckDamage_Bow is hookable
extern "C" inline int AI_CheckDamage_Bow(int unread, void* obj) {
    AOM_MOD_HOOK(AI_CheckDamage_Bow, unread, obj);
    // a0 is dead in the binary: the jal's delay slot overwrites it with a1.
    ::manager::DamageClass* dc = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));
    if (dc == 0) {
        return 0;
    }
    if (static_cast<int32_t>(dc->damageType) != ::manager::kDamageTypeLetter) {
        return 0;
    }
    const int32_t kind = dc->weaponType;
    return (static_cast<uint32_t>(kind - ::manager::kDamageWeaponBow) < 2u ||
            kind == ::manager::kDamageWeaponExplosiveBow)
               ? 1
               : 0;  // sltiu (kind-1),2 / kind == 4
}
