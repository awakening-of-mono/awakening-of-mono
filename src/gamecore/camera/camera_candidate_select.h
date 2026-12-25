#pragma once

#include "game_camera_struct.h"
#include <cmath>
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../game_util/status_manager.h"
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"
#include "camera_target_approach_struct.h"

// Forward declarations for MANAGER functions
namespace manager {
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
}

extern uint32_t CAM_get_target_obj(const void* obj);
extern int32_t GAMEUTIL_get_boss_obj();  // PREVIEW GAMECORE 0x40109118 — canonical int32_t()
namespace gamecore {
inline void* GAMEUTIL_get_data_record_info(uint32_t* work, int32_t index);
inline float GAMEUTIL_get_object_move_noise(const void* obj);
inline int32_t GAMEUTIL_is_boss_booting();
}
namespace manager {
inline int32_t GAMEUTIL_doit_position_filter(float* filterCurrent, const float* newPos, int32_t resetFlag);
inline void GAMEUTIL_set_parameter_col_plane_info_filter(float p1, float p2, char* work);
}
inline void GAMEUTIL_reset_position_filter(uint8_t* dst, const uint8_t* src);
inline void GAMEUTIL_set_parameter_position_filter(float coeff, char* work);
namespace gamecore {
inline void GAMEUTIL_doit_col_plane_info_filter(float deltaTime, uintptr_t filterWork, uintptr_t planeInfo);
}
namespace manager {
float GetPlaneSlopeDegree(const float* plane);
}
inline uint32_t get_camera_obj(void* obj);
namespace gamecore {
int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);
}
inline int32_t is_reset_or_lws_movie_game_camera(const char* gameCam);

namespace manager {
inline int32_t is_this_camera_region_alive(int32_t target, int32_t manageId);
inline int32_t get_manage_object_id_camera_region(int32_t regionPtr);
}  // namespace manager

// Exact port of updateCameraCollisionPlane (RETAIL GAMECORE 0x401D9858)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB430 -- the region is re-found by manage object id, kept at +0x10; timer at +0x14
// UPGRADED: mods -- updateCameraCollisionPlane is hookable
inline void updateCameraCollisionPlane(float deltaTime, uintptr_t placeStatusAddr, uintptr_t gameCameraAddr,
                                       uintptr_t cameraman) {
    AOM_MOD_HOOK(updateCameraCollisionPlane, deltaTime, placeStatusAddr, gameCameraAddr, cameraman);
    ::gamecore::CameraPlaceStatus* const placeStatus =
        reinterpret_cast<::gamecore::CameraPlaceStatus*>(placeStatusAddr);
    uint32_t* const regionCell = reinterpret_cast<uint32_t*>(&placeStatus->hitCameraRegion);
    int32_t* const manageIdCell = &placeStatus->manageId;
    float* const graceTimer = &placeStatus->graceTimer;

    uintptr_t targetObj =
        ::CAM_get_target_obj(&reinterpret_cast<const ::gamecore::GameCamera*>(gameCameraAddr)->controlBlock.camTarget);
    float moveNoise = ::gamecore::GAMEUTIL_get_object_move_noise(reinterpret_cast<const void*>(targetObj));
    *regionCell =
        static_cast<uint32_t>(::manager::is_this_camera_region_alive(static_cast<int32_t>(*regionCell), *manageIdCell));
    if (manager::get_region_type_camera_region(reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(*regionCell))) ==
        1) {
        if (moveNoise < ::manager::get_hit_region_ofst_camera_region(static_cast<int32_t>(*regionCell))) {
            moveNoise = ::manager::get_hit_region_ofst_camera_region(static_cast<int32_t>(*regionCell));
        }
    }
    ::manager::GAMEUTIL_set_parameter_col_plane_info_filter(
        moveNoise, 2.0f, reinterpret_cast<char*>(&placeStatus->colPlaneInfoFilterD0));
    ::gamecore::GAMEUTIL_doit_col_plane_info_filter(deltaTime, placeStatusAddr + 0xd0, gameCameraAddr + 0x27b0);
    uintptr_t cameraObj = static_cast<uintptr_t>(::get_camera_obj(reinterpret_cast<void*>(cameraman)));
    std::int32_t bossBooting = ::gamecore::GAMEUTIL_is_boss_booting();
    int32_t nextPlane =
        ::manager::get_apply_camera_region(static_cast<int32_t>(targetObj), placeStatus->colPlaneInfoFilterD0.exist,
                                           placeStatus->colPlaneInfoFilterD0.colAttr, static_cast<int32_t>(*regionCell),
                                           static_cast<int32_t>(cameraObj), static_cast<int32_t>(bossBooting));
    bool accept = true;
    if ((*regionCell != 0) && (static_cast<int32_t>(*regionCell) != nextPlane)) {
        int32_t oldRank =
            manager::get_priority_camera_region(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(*regionCell)));
        int32_t newRank = manager::get_priority_camera_region(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(nextPlane))));
        if (newRank <= oldRank) {
            *graceTimer = *graceTimer + deltaTime;
            if (*graceTimer <= ::manager::get_change_grace_time_camera_region(static_cast<int>(*regionCell))) {
                accept = false;
            }
        }
    }
    if (accept) {
        *regionCell = static_cast<uint32_t>(nextPlane);
        *reinterpret_cast<uint32_t*>(graceTimer) = 0;
    }
    *manageIdCell =
        (*regionCell != 0) ? ::manager::get_manage_object_id_camera_region(static_cast<int32_t>(*regionCell)) : -1;
}

// Exact port of getAngleInRadians (RETAIL GAMECORE 0x401DAFE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BC9F0 -- one multiply by the pi/180 word replaces pi then /180
// UPGRADED: mods -- getAngleInRadians is hookable
inline float getAngleInRadians(const float* plane) {
    AOM_MOD_HOOK(getAngleInRadians, plane);
    return ::manager::GetPlaneSlopeDegree(plane) * 0x1.1df46ap-6f;  // 0x3C8EFA35
}

// Exact port of getTargetDistanceScale (PREVIEW GAMECORE 0x401BD288)
// Name invented: not in the binary
// UPGRADED: mods -- getTargetDistanceScale is hookable
inline float getTargetDistanceScale(uintptr_t camTargetAddr, intptr_t status) {
    AOM_MOD_HOOK(getTargetDistanceScale, camTargetAddr, status);
    uint32_t targetObj = ::CAM_get_target_obj(reinterpret_cast<const void*>(camTargetAddr));
    float scale = 1.0f;
    if (::gamecore::GAMEUTIL_get_riding_horse_object(targetObj) != 0) {
        scale = 2.0f;
    }
    if (status == 1) {
        scale += 0.5f;
    }
    return scale;
}

// Exact port of isWithinAngularThreshold (RETAIL GAMECORE 0x401DBAC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD5A8 -- the 2-degree threshold is 0x3D0EFA35, one ulp up
// UPGRADED: mods -- isWithinAngularThreshold is hookable
inline uint32_t isWithinAngularThreshold(int32_t* lostAngleWords, uintptr_t controlBlockAddr) {
    AOM_MOD_HOOK(isWithinAngularThreshold, lostAngleWords, controlBlockAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    const ::gamecore::CameraTargetLostAngle* const lostAngle =
        reinterpret_cast<const ::gamecore::CameraTargetLostAngle*>(lostAngleWords);
    if (lostAngleWords[0] != 0) {
        float delta;
        if (lostAngleWords[0] == 1) {
            delta = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(
                controlBlock->camData[0].yaw,  // 401bd5d4 lwc1 f12,48(s0)
                lostAngle->yaw);               // 401bd5dc lwc1 f13,32(s1)
        } else {
            delta = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(controlBlock->camData[0].yaw,
                                                                   lostAngle->yaw);  // 401bd610 lwc1 f13,32(s1)
            if (0x1.1df46ap-5f < delta) {
                return 0;
            }
            delta = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(
                controlBlock->camData[0].pitch,  // 401bd620 lwc1 f12,52(s0)
                lostAngle->pitch);               // 401bd628 lwc1 f13,36(s1)
        }
        if (delta <= 0x1.1df46ap-5f) {
            return 1;
        }
    }
    return 0;
}

// Exact port of selectNearestCameraCandidate (RETAIL GAMECORE 0x401DC6C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BE1C8 -- the base yaw is at +0xA94; the penalty is 0x3DB2B8C2
namespace gamecore {
inline int32_t selectNearestCameraCandidate(int32_t count, std::uint8_t* const* candidates, uintptr_t visAngleMgr,
                                            uintptr_t gameCamAddr) {
    ::gamecore::CameraControlBlock* const controlBlock = reinterpret_cast<::gamecore::CameraControlBlock*>(gameCamAddr);
    int32_t index = 0;       // 401be1d4 s2 = 0
    int32_t bestIndex = -1;  // 401be1ec s5 = -1
    const float baseYaw = controlBlock->defaultAngle.visibleYawCntrl.currentAngle;
    float best = 3.40282346638528859812e+38f;  // 0x7F7FFFFF
    while (index < count) {                    // 401be214 blez / 401be280
        const float candYaw =
            reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(*candidates)->yaw;  // 401be23c
        float distance = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(candYaw,
                                                                        baseYaw);  // 401be238
        // 401be244/248: the penalty arm is entered only when *(mgr+0x3D0) == 1, and 0x401be260 is
        // a branch-LIKELY `beql v0,s0` -- s0 IS that 1 -- so `add.s f20,f20,f23` runs exactly
        // when GAMEUTIL_is_between_yaw_and_yaw returned 1.
        if (reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldAngleValid == 1 &&
            ::manager::GAMEUTIL_is_between_yaw_and_yaw(
                baseYaw, candYaw,
                reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldYaw) ==
                1) {                     // 401be258
            distance += 0x1.657184p-4f;  // 0x3DB2B8C2
        }
        if (distance < best) {
            best = distance;    // 401be274
            bestIndex = index;  // 401be278
        }
        ++index;       // 401be270 / 401be27c
        ++candidates;  // 401be288 (delay slot)
    }
    return bestIndex;  // 401be28c
}
}  // namespace gamecore

// Exact port of isCandidateWithinExclusionZone (RETAIL GAMECORE 0x401DC7C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BE2C8 -- target visibility at +0x520; threshold 0x3D0EFA35
// UNRECOVERABLE: the ORDER of the two FP arguments relative to the three GPR arguments is not
// decidable from any PS2 disassembly — EABI draws GPR and FP argument registers from independent
// pools, so (float,float,ptr,ptr,ptr) and (ptr,ptr,ptr,float,float) compile to byte-identical PS2
// code.  CHOICE: keep the order this port already had (floats first).  Tie-breaker: it is this
// function's OWN pre-existing spelling, so no in-file reader has to be re-checked; the pools are
// NOT independent on x64, so any future change must move every call site together.
// GAMECORE 0x401BE2C8 -- same module argument and same caller as selectNearestCameraCandidate.
namespace gamecore {
inline bool isCandidateWithinExclusionZone(float unusedYaw, float pitchIn, uintptr_t candidate, uintptr_t visAngleMgr,
                                           uintptr_t gameCamAddr) {
    ::gamecore::CameraControlBlock* const controlBlock = reinterpret_cast<::gamecore::CameraControlBlock*>(gameCamAddr);
    if (reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldAngleValid == 1) {
        if (::gamecore::CAM_is_visible_now_target_visibility(
                reinterpret_cast<const char*>(&controlBlock->targetVisibility)) == 0) {
            if ((::manager::GAMEUTIL_is_nearly_equal_yaw(
                     reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldYaw,
                     controlBlock->camData[0].yaw, 0x1.1df46ap-5f) == 1) &&
                (::manager::GAMEUTIL_is_nearly_equal_pitch(pitchIn, controlBlock->camData[0].pitch, 0x1.1df46ap-5f) ==
                 1)) {
                return false;
            }
        }
        const float yaw = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(candidate)->yaw;
        float distance = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(
            yaw, reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldYaw);
        if (distance <=
            reinterpret_cast<const ::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->angleStep * 1.1999999f) {
            return true;
        }
    }
    return false;
}
}  // namespace gamecore

// Exact port of advancePositionFilter (RETAIL GAMECORE 0x401DD868)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BF688 -- the CAM target at +0x23C, its record info at +0x2CC
// UPGRADED: mods -- advancePositionFilter is hookable
inline void advancePositionFilter(uintptr_t visWorkAddr, uintptr_t targetPosAddr, uintptr_t controlBlockAddr,
                                  uintptr_t gameCameraAddr) {
    AOM_MOD_HOOK(advancePositionFilter, visWorkAddr, targetPosAddr, controlBlockAddr, gameCameraAddr);
    ::gamecore::CameraTargetVisibility* const visWork =
        reinterpret_cast<::gamecore::CameraTargetVisibility*>(visWorkAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    const ::gamecore::StatusManager& statusManager = visWork->status;
    int32_t preStatus = ::gamecore::GAMEUTIL_get_pre_status_status_manager(statusManager);
    if (preStatus == 0) {
        if (visWork->returnCamPosi == 1) {
            visWork->returnFilterActive = 1;
        }
    } else if (::gamecore::getCurStatus(statusManager) == 0) {
        if (visWork->returnCamPosi == 1) {
            visWork->returnFilterActive = 1;
        }
    }
    if (::is_reset_or_lws_movie_game_camera(reinterpret_cast<const char*>(gameCameraAddr)) == 1) {
        ::GAMEUTIL_reset_position_filter(reinterpret_cast<uint8_t*>(visWorkAddr),
                                         reinterpret_cast<const uint8_t*>(targetPosAddr));
        visWork->returnFilterActive = 0;
        return;
    }
    bool force = visWork->returnFilterActive == 0;
    if (::gamecore::getCurStatus(statusManager) == 0) {
        int32_t count = 2;
        if (static_cast<int32_t>(controlBlock->camTarget.recordInfo[3]) < 2) {
            count = static_cast<int32_t>(controlBlock->camTarget.recordInfo[3]);
        }
        bool hasRecord = false;
        for (int32_t i = 0; i < count; ++i) {
            int32_t* record = reinterpret_cast<int32_t*>(
                ::gamecore::GAMEUTIL_get_data_record_info(&controlBlock->camTarget.recordInfo[0], i));
            if (record[0] == 1) {
                hasRecord = true;
                break;
            }
        }
        if (hasRecord) {
            force = true;
        }
    } else {
        force = true;
    }
    float moveNoise = ::gamecore::GAMEUTIL_get_object_move_noise(
        reinterpret_cast<const void*>(static_cast<uintptr_t>(controlBlock->camTarget.targetObj)));
    ::GAMEUTIL_set_parameter_position_filter(moveNoise, reinterpret_cast<char*>(visWorkAddr));
    if (::manager::GAMEUTIL_doit_position_filter(reinterpret_cast<float*>(visWorkAddr),
                                                 reinterpret_cast<const float*>(targetPosAddr), force ? 1 : 0) == 1) {
        visWork->returnFilterActive = 0;
    }
}

// Exact port of resetCameraPlaceStatusWork (RETAIL GAMECORE 0x401DA318)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BBCF0 -- the two words are at +0x18/+0x1C
// UPGRADED: mods -- resetCameraPlaceStatusWork is hookable
inline void resetCameraPlaceStatusWork(uintptr_t objRaw) {
    AOM_MOD_HOOK(resetCameraPlaceStatusWork, objRaw);
    ::gamecore::CameraPlaceStatus* const obj = reinterpret_cast<::gamecore::CameraPlaceStatus*>(objRaw);
    obj->bossObj = 0;
    obj->selectedAttributeKey = static_cast<uint64_t>(static_cast<int32_t>(-1));
    obj->shareArrayCount = 0;
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
