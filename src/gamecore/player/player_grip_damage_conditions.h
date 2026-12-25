#pragma once
#include "../../manager/collision/collision_point_struct.h"
#include "player_common_decls.h"
#include "../script/scr_data_ctrl_work_struct.h"

namespace gamecore {

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of player_collision_check_direct (RETAIL GAMECORE 0x401D5C10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B80B0 -- the plane filter is playerPlaneJudgeFuncCameraFilter
// UPGRADED: mods -- player_collision_check_direct is hookable
inline int32_t player_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                             intptr_t exceptionObj, intptr_t addTarget) {
    AOM_MOD_HOOK(player_collision_check_direct, resultOut, rayStart, rayEnd, cameraman, exceptionObj, addTarget);
    int32_t exceptionList[8];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(reinterpret_cast<uint32_t*>(exceptionList));

    if (exceptionObj != 0) {
        exceptionList[exceptionList[0] + 1] = static_cast<int32_t>(exceptionObj);
        exceptionList[0]++;
    }

    if (addTarget == 1) {
        int32_t target = get_cur_camera_target(static_cast<const char*>(cameraman));
        if (target != 0) {
            exceptionList[exceptionList[0] + 1] = target;
            exceptionList[0]++;
        }
    }

    int32_t group = get_player_collision_group_cameraman(static_cast<const char*>(cameraman));
    return static_cast<int32_t>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(resultOut), static_cast<float*>(rayStart), static_cast<float*>(rayEnd), group,
        &::manager::CollisionObjectJudgeCallbackExceptPluralObj, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFuncCameraFilter)),
        exceptionList));
}

}  // namespace gamecore
namespace manager {
inline int32_t GetWaterSurfacePositionY(float* out, const uint8_t* posQuad, int32_t groupId, float rayStartY,
                                        float rayEndY);
struct CollisionPoint;
inline void ConstructorCollisionPoint(CollisionPoint* out);
inline void CopyCollisionPoint(uint8_t* dst, const uint8_t* src);
}  // namespace manager
namespace gamecore {

// Exact port of player_collision_check_direct_water_surface_plus (RETAIL GAMECORE 0x401D5108)
// UPGRADED: mods -- player_collision_check_direct_water_surface_plus is hookable
inline int32_t player_collision_check_direct_water_surface_plus(void* resultOut, void* rayStart, void* rayEnd,
                                                                void* cameraman, intptr_t exceptionObj,
                                                                intptr_t addTarget) {
    AOM_MOD_HOOK(player_collision_check_direct_water_surface_plus, resultOut, rayStart, rayEnd, cameraman, exceptionObj,
                 addTarget);
    alignas(16) uint8_t groundPoint[0x50];
    alignas(16) uint8_t waterPoint[0x50];
    int32_t exceptionList[8];
    float waterY;
    ::manager::ConstructorCollisionObjectJudgeCallbackData(reinterpret_cast<uint32_t*>(exceptionList));

    if (exceptionObj != 0) {
        exceptionList[exceptionList[0] + 1] = static_cast<int32_t>(exceptionObj);
        exceptionList[0]++;
    }

    if (addTarget == 1) {
        int32_t target = get_cur_camera_target(static_cast<const char*>(cameraman));
        if (target != 0) {
            exceptionList[exceptionList[0] + 1] = target;
            exceptionList[0]++;
        }
    }

    const int32_t group = get_player_collision_group_cameraman(static_cast<const char*>(cameraman));
    const int32_t groundHit = static_cast<int32_t>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(groundPoint), static_cast<float*>(rayStart), static_cast<float*>(rayEnd), group,
        &::manager::CollisionObjectJudgeCallbackExceptPluralObj, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFuncCameraFilter)),
        exceptionList));

    const int32_t waterGroup = get_player_collision_group_cameraman(static_cast<const char*>(cameraman));
    const int32_t waterHit = ::manager::GetWaterSurfacePositionY(&waterY, static_cast<const uint8_t*>(rayStart),
                                                                 waterGroup, static_cast<const float*>(rayStart)[1],
                                                                 static_cast<const float*>(rayEnd)[1]);
    if (waterHit == 1) {
        ::manager::ConstructorCollisionPoint(reinterpret_cast<::manager::CollisionPoint*>(waterPoint));
        std::memcpy(waterPoint + 0x40, rayStart, 16);
        reinterpret_cast<::manager::CollisionPoint*>(waterPoint)->hitPoint[1] = waterY;
    }

    uint8_t* const out = static_cast<uint8_t*>(resultOut);
    if (groundHit == 1) {
        if (waterHit == groundHit && !(reinterpret_cast<const ::manager::CollisionPoint*>(waterPoint)->hitPoint[1] <=
                                       reinterpret_cast<const ::manager::CollisionPoint*>(groundPoint)->hitPoint[1])) {
            ::manager::CopyCollisionPoint(out, waterPoint);
        } else {
            ::manager::CopyCollisionPoint(out, groundPoint);
        }
    } else if (waterHit == 1) {
        ::manager::CopyCollisionPoint(out, waterPoint);
    }

    return (groundHit == 1 || waterHit == 1) ? 1 : 0;
}

// Exact port of SCRFuncSetGripDamage (RETAIL GAMECORE 0x40219C28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7F90 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetGripDamage is hookable
inline void SCRFuncSetGripDamage(void* ctx, float gripDamageRate) {
    AOM_MOD_HOOK(SCRFuncSetGripDamage, ctx, gripDamageRate);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    player_SetGripDamage(gripDamageRate * gcGlobal()->gameDelta, ctrl->playerObj.addr);
}

// Exact port of SCRConditionDamagedWeaponType (RETAIL GAMECORE 0x4021D290)
// UPGRADED: mods -- SCRConditionDamagedWeaponType is hookable
inline bool SCRConditionDamagedWeaponType(void* charaObj, int wantedWeaponType) {
    AOM_MOD_HOOK(SCRConditionDamagedWeaponType, charaObj, wantedWeaponType);
    ::manager::DamageClass* damageClass = ::manager::GetDamageClass(static_cast<uint8_t*>(charaObj));
    if (damageClass == 0)
        return false;

    if (static_cast<int>(damageClass->damageType) != ::manager::kDamageTypeLetter)
        return false;

    int weaponType = damageClass->weaponType;
    if (wantedWeaponType == ::manager::kDamageWeaponBow) {
        // the arrows that do no damage
        return (weaponType == ::manager::kDamageWeaponBow) || (weaponType == ::manager::kDamageWeaponWhistleBow);
    } else if (wantedWeaponType == ::manager::kDamageWeaponSword) {
        // every weapon that damages
        return (weaponType == ::manager::kDamageWeaponDive) || (weaponType == ::manager::kDamageWeaponSword) ||
               (weaponType == ::manager::kDamageWeaponHarpoon) || (weaponType == ::manager::kDamageWeaponExplosiveBow);
    } else {
        return wantedWeaponType == weaponType;
    }
}

// Exact port of SCRConditionOverPlayerGrip (PREVIEW GAMECORE 0x401FD818):
// UPGRADED: mods -- SCRConditionOverPlayerGrip is hookable
inline bool SCRConditionOverPlayerGrip(float threshold) {
    AOM_MOD_HOOK(SCRConditionOverPlayerGrip, threshold);
    return threshold <= getPlayerGrip();
}

// Exact port of SCRConditionLessPlayerGrip (RETAIL GAMECORE 0x4021FE60)
// UPGRADED: mods -- SCRConditionLessPlayerGrip is hookable
inline bool SCRConditionLessPlayerGrip(float threshold) {
    AOM_MOD_HOOK(SCRConditionLessPlayerGrip, threshold);
    return getPlayerGrip() <= threshold;
}
}  // namespace gamecore
