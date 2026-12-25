#pragma once
#include "../gamecore_cells_scalar.h"
#include <cstdint>
#include "boss_common_decls.h"
#include "../camera/cameraman_struct.h"
#include "../camera/camera_control_block_struct.h"

namespace gamecore {

// Exact port of get_boss_param_conditional (PREVIEW GAMECORE 0x401B8AC8)
// Name invented: not in the binary
// UPGRADED: mods -- get_boss_param_conditional is hookable
inline float get_boss_param_conditional(void* obj, float* paramPair) {
    AOM_MOD_HOOK(get_boss_param_conditional, obj, paramPair);
    float paramForBoss = paramPair[1];     // lwc1 f20,4(v0)
    float paramForDefault = paramPair[0];  // lwc1 f21,0(v0)  (branch delay)

    const bool isBoss = GAMEUTIL_is_boss_obj(static_cast<std::int32_t>(reinterpret_cast<intptr_t>(obj)), 1);

    // beq v0,v1 (v1=1): boss -> f20 (paramPair[1]); fall-through -> f21 (paramPair[0]).
    if (isBoss) {
        return paramForBoss;
    }
    return paramForDefault;
}

// Exact port of selectBossContactPoint (RETAIL GAMECORE 0x401D9A00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB5B0 -- retail place-status and game-camera offsets
// UPGRADED: mods -- selectBossContactPoint is hookable
inline void selectBossContactPoint(float deltaTime, uintptr_t placeStatus, uintptr_t scriptCtx) {
    AOM_MOD_HOOK(selectBossContactPoint, deltaTime, placeStatus, scriptCtx);
    ::gamecore::CameraPlaceStatus* const placeStatusObj = reinterpret_cast<::gamecore::CameraPlaceStatus*>(placeStatus);
    bool active = false;
    ::manager::GAMEUTIL_set_parameter_col_plane_info_filter(
        0.0f, 2.0f, reinterpret_cast<char*>(&placeStatusObj->colPlaneInfoFilter150));
    GAMEUTIL_doit_col_plane_info_filter(deltaTime, placeStatus + 0x150, scriptCtx + 0x27B0);
    if ((placeStatusObj->colPlaneInfoFilter150.exist == 1) &&
        ((placeStatusObj->colPlaneInfoFilter150.colAttr & ::manager::kCollisionAttrBoss) != 0)) {
        // GAMEUTIL_get_boss_obj returns the 32-bit PS2 object address in v0 (canonical
        // int32_t()); the next line stores it back as a 32-bit word, so widen, don't reinterpret.
        uintptr_t bossObj = static_cast<uintptr_t>(static_cast<uint32_t>(::gamecore::GAMEUTIL_get_boss_obj()));
        placeStatusObj->bossObj = static_cast<uint32_t>(bossObj);
        if (bossObj != 0) {
            uint64_t selected = placeStatusObj->selectedAttributeKey;
            if (placeStatusObj->colPlaneInfoFilter150.updated == 1) {
                float bestY = -1.0f;
                uintptr_t count = static_cast<uintptr_t>(::manager::GetCollisionCameraAttributeShareArrayNumber(
                    placeStatusObj->colPlaneInfoFilter150.geometryP));
                placeStatusObj->shareArrayCount = static_cast<uint32_t>(count);
                ::gamecore::CameraAttributeShareEntry* entry = &placeStatusObj->shareArray[0];
                ::manager::GetCollisionCameraAttributeShareArray(
                    reinterpret_cast<uintptr_t>(entry),
                    static_cast<uint32_t>(placeStatusObj->colPlaneInfoFilter150.geometryP));
                int32_t remaining = placeStatusObj->shareArrayCount;
                while (remaining > 0) {
                    --remaining;
                    if (bestY < entry->weight) {
                        selected = entry->attributeKey;
                        bestY = entry->weight;
                    }
                    ++entry;
                }
            }
            placeStatusObj->selectedAttributeKey = selected;
            active = true;
        }
    }
    if (!active) {
        placeStatusObj->bossObj = 0;
        placeStatusObj->selectedAttributeKey = 0xffffffffffffffffULL;
        placeStatusObj->shareArrayCount = 0;
    }
}

// Exact port of getBossInterestKey (PREVIEW GAMECORE 0x401CE290)
// 0x401CE298 `lw v0,-22148(0x40210000)` = 0x4020A97C, the cell setBossInterestKey writes.
// UPGRADED: mods -- getBossInterestKey is hookable
inline uint32_t getBossInterestKey() {
    AOM_MOD_HOOK(getBossInterestKey);
    return bossInterestKey();
}

void reset_and_doit_aim_double_spring_interp3D(uint8_t* springTargetBytes, const float* springParams, int targetFound,
                                               uint8_t* targetPos);

// Exact port of initCameraAimFromBossInterest (RETAIL GAMECORE 0x401ED370)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF248 -- the warp control is at control block +0x1840
// UPGRADED: mods -- initCameraAimFromBossInterest is hookable
inline void initCameraAimFromBossInterest(::gamecore::CameraControlBlock* cameraWork, int* modeCtrl) {
    AOM_MOD_HOOK(initCameraAimFromBossInterest, cameraWork, modeCtrl);
    uint64_t interestPos[2];
    uint64_t gotInterest = GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(interestPos), 1);

    const ::gamecore::SCameraBossInterestModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(static_cast<uint32_t>(*modeCtrl));
    // sp+0..sp+12: one quad, handed to reset_and_doit_aim_double_spring_interp3D as a1 (0x401CF2E8 `daddu a1,sp,zero`).
    float springParams[4];
    springParams[0] = cfg->aimSpringK1;
    springParams[1] = cfg->aimSpringK2;
    springParams[2] = cfg->aimSpringMaxSpeed1;
    springParams[3] = cfg->aimDirRadius;

    const uint32_t* zp = reinterpret_cast<const uint32_t*>(ZeroPoint);
    const uint32_t* zv = reinterpret_cast<const uint32_t*>(ZeroVector);

    auto* const ctrl = reinterpret_cast<::gamecore::BossInterestCameraModeCtrl*>(modeCtrl);
    auto* const track = reinterpret_cast<::gamecore::CameraAimTrackWork*>(ctrl->rec90);
    ctrl->targetAcquired = 0;  // 401cf2cc sw zero,0(s0)
    ctrl->targetPosX = zp[0];
    ctrl->targetPosY = zp[1];
    ctrl->targetPosZ = zp[2];
    ctrl->targetPosW = zp[3];
    ::manager::constructor_double_spring_interp_cntrl3D(
        0x1.0624dcp-10f, 1.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctrl->interestSpring));
    ctrl->aimDirValid = 0;  // 401cf2e0 sw zero,96(s0)
    reinterpret_cast<uint32_t*>(ctrl->aimDir)[0] = zv[0];
    reinterpret_cast<uint32_t*>(ctrl->aimDir)[1] = zv[1];
    reinterpret_cast<uint32_t*>(ctrl->aimDir)[2] = zv[2];
    reinterpret_cast<uint32_t*>(ctrl->aimDir)[3] = zv[3];
    ::gamecore::reset_and_doit_aim_double_spring_interp3D(reinterpret_cast<uint8_t*>(&ctrl->targetAcquired),
                                                          springParams, static_cast<int>(gotInterest),
                                                          reinterpret_cast<uint8_t*>(interestPos));
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    track->aimRegionHeld = 0;
    track->regionHoldTime = 0.0f;
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&cameraWork->warpCntrl), 2, 3, 0);
}

}  // namespace gamecore
