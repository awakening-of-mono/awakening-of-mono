#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"
#include <cstring>  // std::memset -- the 0x401283d0 `memset` call inside gameCameraTargetWarpCheck
#include "camera_control_block_struct.h"

inline void updatePositionTracking(uint8_t* warpWork, ::gamecore::CameraControlBlock* controlBlock);

inline void accumulateCameraDistance(float targetYaw, float targetPitch, float deltaTime, int32_t warpWorkAddr,
                                     uint64_t controlBlockAddr);

inline void computeAngularOffsetVU0(uint8_t* resultObj, ::gamecore::CameraControlBlock* transformObj, void* camObjPtr);

inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);

namespace gamecore {

inline void buildCameraBasisFromLookAt(uint8_t* obj, ::gamecore::CameraControlBlock* cam_data, int mode,
                                       float angle_param);

// Exact port of CAM_doit_base_look_at (PREVIEW GAMECORE 0x401C3108)
// UPGRADED: mods -- CAM_doit_base_look_at is hookable
inline void CAM_doit_base_look_at(float deltaTime, void* baseLookAt, ::gamecore::CameraControlBlock* cameraWork,
                                  char* gameCam, void* camObjPtr) {
    AOM_MOD_HOOK(CAM_doit_base_look_at, deltaTime, baseLookAt, cameraWork, gameCam, camObjPtr);
    int32_t isResetOrLws = ::is_reset_or_lws_movie_or_cutout_game_camera(gameCam);
    ::gamecore::buildCameraBasisFromLookAt(static_cast<uint8_t*>(baseLookAt),  // 0x401C0B68
                                           cameraWork, isResetOrLws, deltaTime);
    ::computeAngularOffsetVU0(static_cast<uint8_t*>(baseLookAt),  // 0x401C4590
                              cameraWork, camObjPtr);
}

// Exact port of cameraWarpStepRiseFall (RETAIL GAMECORE 0x401E2730)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4250 -- the control block's warp-hold word is +0x1834
// UPGRADED: mods -- cameraWarpStepRiseFall is hookable
// UNRECOVERABLE: a0/a1 come from the GPR pool and the step from the FP pool, and the PS2 EABI draws
// those pools independently, so no disassembly can decide whether `step` precedes or follows the two
// pointers in the source declaration. The CHOICE is pointers-first; the tie-breaker is this
// function's only call site, CAM_doit_camera_warp_cntrl below, which agrees by construction.
inline void cameraWarpStepRiseFall(void* warpWork, ::gamecore::CameraControlBlock* gameCam, float step) {
    AOM_MOD_HOOK(cameraWarpStepRiseFall, warpWork, gameCam, step);
    ::gamecore::CameraWarpCntrl* const work = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpWork);
    ::gamecore::CameraControlBlock* cam = gameCam;

    if (static_cast<uint32_t>(work->collisionWarpEnable) != 0 && static_cast<uint32_t>(cam->collisionClear) != 1) {
        float raised = work->collisionWarpTime + step;
        work->unused_collisionWarped = 1.0f;
        work->collisionWarpTime = raised;
        return;
    }

    float lowered = work->collisionWarpTime - step * 0.5f;
    work->collisionWarpTime = lowered;
    if (lowered < 0.0f) {
        work->collisionWarpTime = 0.0f;
    }
}

// Exact port of cameraWarpRampNearLookAt (RETAIL GAMECORE 0x401E2888)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C43A8 -- the control block's warp-hold word is +0x1834
// UPGRADED: mods -- cameraWarpRampNearLookAt is hookable
// UNRECOVERABLE: same independent-argument-pool ambiguity as cameraWarpStepRiseFall -- the order of
// {work; gameCam} against {step; delta} is not decidable from any disassembly. The CHOICE is pointers-first.
inline void cameraWarpRampNearLookAt(void* warpWork, ::gamecore::CameraControlBlock* gameCam, float step, float delta) {
    AOM_MOD_HOOK(cameraWarpRampNearLookAt, warpWork, gameCam, step, delta);
    ::gamecore::CameraWarpCntrl* const work = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpWork);
    ::gamecore::CameraControlBlock* cam = gameCam;

    bool rose = false;

    work->nearActive = 0;

    if (static_cast<uint32_t>(work->nearWarpEnable) != 0 && 0.0f < step && step <= cam->camData[2].distance) {
        work->nearActive = 1;
        if (static_cast<uint32_t>(cam->collisionClear) == 0) {
            work->nearTime = work->nearTime + delta;
            rose = true;
        }
    }

    if (!rose) {
        float lowered = work->nearTime - delta;
        work->nearTime = lowered;
        if (lowered < 0.0f) {
            work->nearTime = 0.0f;
        }
    }
}

// Exact port of CAM_doit_camera_warp_cntrl (PREVIEW GAMECORE 0x401C2AD8)
// UPGRADED: mods -- CAM_doit_camera_warp_cntrl is hookable
inline void CAM_doit_camera_warp_cntrl(void* warpWork, void* gameCam, float targetYaw, float targetPitch,
                                       float nearLookAtDist, float deltaTime) {
    AOM_MOD_HOOK(CAM_doit_camera_warp_cntrl, warpWork, gameCam, targetYaw, targetPitch, nearLookAtDist, deltaTime);
    ::gamecore::CameraControlBlock* const gameCamObj = reinterpret_cast<::gamecore::CameraControlBlock*>(gameCam);
    ::updatePositionTracking(static_cast<uint8_t*>(warpWork),
                             gameCamObj);                     // 0x401C4198
    cameraWarpStepRiseFall(warpWork, gameCamObj, deltaTime);  // 0x401C4250
    ::accumulateCameraDistance(targetYaw, targetPitch, deltaTime,
                               static_cast<int32_t>(reinterpret_cast<uintptr_t>(warpWork)),
                               static_cast<uint64_t>(reinterpret_cast<uintptr_t>(gameCam)));
    cameraWarpRampNearLookAt(warpWork, gameCamObj, nearLookAtDist, deltaTime);  // 0x401C43A8 (tail call)
}

// Exact port of gameCameraTargetWarpCheck (RETAIL GAMECORE 0x401E2B58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4690 -- the spring is driven toward a zero vector; a1/a2 are not read
// UPGRADED: mods -- gameCameraTargetWarpCheck is hookable
// UNRECOVERABLE: a0..a3 come from the GPR pool and springK from the FP pool, and the PS2 EABI draws
// those pools independently, so no disassembly can decide whether springK precedes or follows the
// four GPR arguments. The CHOICE is GPRs-first; the tie-breaker is this function's only call site,
// CAM_doit_look_at_spring below, in this same file.
inline void gameCameraTargetWarpCheck(void* springCtx, void* lookAtWork, void* targetObj, int32_t mode, float springK) {
    AOM_MOD_HOOK(gameCameraTargetWarpCheck, springCtx, lookAtWork, targetObj, mode, springK);
    float vec[4];
    std::memset(vec, 0, 16);

    ::doit_double_spring_interp_cntrl3D(reinterpret_cast<uint8_t*>(springCtx), reinterpret_cast<uint8_t*>(vec), mode,
                                        springK);
}

// Exact port of gameCameraTargetWarpFall (PREVIEW GAMECORE 0x401C4860)
// Name invented: not in the binary
// UPGRADED: mods -- gameCameraTargetWarpFall is hookable
// the ANONYMOUS GAMECORE leaf at 0x401C4860 (0x401C4860..0x401C48A4).
inline float gameCameraTargetWarpFall(float divisor, float value, float minimum) {
    AOM_MOD_HOOK(gameCameraTargetWarpFall, divisor, value, minimum);
    float r;
    if (value < 0.0f) {                       // 401c4864/401c4868
        r = ::vu0::ps2_div(-value, divisor);  // 401c4870/401c487c
    } else {
        r = ::vu0::ps2_div(value, divisor);  // 401c4890
    }
    if (r < minimum) {  // 401c4894/401c4898
        r = minimum;    // 401c489c
    }
    return r;
}

// Exact port of gameCameraTargetWarpRise (RETAIL GAMECORE 0x401E2BB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4748 -- each axis reads a precomputed mode-local-parameter delta
// UPGRADED: mods -- gameCameraTargetWarpRise is hookable
// UNRECOVERABLE: independent GPR/FP argument pools again -- springK's position relative to a0..a2 is
// not decidable. The CHOICE is GPRs-first, tie-broken by this function's only call site
// (CAM_doit_look_at_spring below) and by gameCameraTargetWarpCheck above.
inline void gameCameraTargetWarpRise(void* springCtx, ::gamecore::CameraControlBlock* lookAtWork, int32_t mode,
                                     float springK) {
    AOM_MOD_HOOK(gameCameraTargetWarpRise, springCtx, lookAtWork, mode, springK);
    ::gamecore::CameraControlBlock* work = lookAtWork;
    ::gamecore::SCameraModeCommonParam* const record = work->commonParam.get();
    uint8_t* ctx = reinterpret_cast<uint8_t*>(springCtx) + 0x40;

    float vec[4];
    std::memset(vec, 0, 16);

    vec[0] = gameCameraTargetWarpFall(work->modeLocalParam[11] * work->baseLookAt.viewHalfWidth,
                                      work->baseLookAt.lookAtVelocityLocal[0], work->modeLocalParam[8]);
    vec[1] = gameCameraTargetWarpFall(work->modeLocalParam[12] * work->baseLookAt.viewHalfHeight,
                                      work->baseLookAt.lookAtVelocityLocal[1], work->modeLocalParam[9]);
    vec[2] = gameCameraTargetWarpFall(work->modeLocalParam[13] * work->camData[1].distance,
                                      work->baseLookAt.lookAtVelocityLocal[2], work->modeLocalParam[10]);

    ::manager::set_param_double_spring_interp_common(record->warpRiseSpringK1, record->warpRiseMaxSpeed1,
                                                     record->warpRiseSpringK2, -1.0f, reinterpret_cast<float*>(ctx));

    ::doit_double_spring_interp_cntrl3D(ctx, reinterpret_cast<uint8_t*>(vec), mode, springK);
}

// Exact port of CAM_doit_look_at_spring (PREVIEW GAMECORE 0x401C3200)
// ⚠ UNRECOVERABLE: same independent-pool ambiguity as gameCameraTargetWarpCheck.  The CHOICE is GPRs-first;
// no other call site of this function exists in the tree to constrain it, so the tie-breaker is
// consistency with the rest of this file.
// UPGRADED: mods -- CAM_doit_look_at_spring is hookable
inline void CAM_doit_look_at_spring(void* springCtx, int32_t* lookAtWork, char* gameCam, float springK) {
    AOM_MOD_HOOK(CAM_doit_look_at_spring, springCtx, lookAtWork, gameCam, springK);
    ::gamecore::CameraControlBlock* const lookAtWorkObj = reinterpret_cast<::gamecore::CameraControlBlock*>(lookAtWork);
    int32_t isResetOrLws = ::is_reset_or_lws_movie_or_cutout_game_camera(gameCam);
    gameCameraTargetWarpCheck(springCtx, lookAtWork, ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*lookAtWork)),
                              isResetOrLws, springK);                           // 0x401C4690
    gameCameraTargetWarpRise(springCtx, lookAtWorkObj, isResetOrLws, springK);  // 0x401C4748 (tail call)
}

// Exact port of act_horse_look_at_ofst_decrease_camera_place_status (RETAIL GAMECORE 0x401DA238):
// UPGRADED: mods -- act_horse_look_at_ofst_decrease_camera_place_status is hookable
// Checks if horse look-at offset decrease is active.
// Tests placeStatus+0xd8 state and placeStatus+0xe0 flags for specific pattern.
inline int32_t act_horse_look_at_ofst_decrease_camera_place_status(const char* placeStatus) {
    AOM_MOD_HOOK(act_horse_look_at_ofst_decrease_camera_place_status, placeStatus);
    const ColPlaneInfoFilter& work = reinterpret_cast<const CameraPlaceStatus*>(placeStatus)->colPlaneInfoFilterD0;
    int32_t state = work.exist;

    if (state != 1) {
        return 0;
    }

    uint64_t flags = work.colAttr;
    uint64_t masked = flags & 0xf000000000000000ULL;

    if (masked == 0x9000000000000000ULL) {
        return 1;
    }

    return 0;
}

// Exact port of is_cliff_rise_delay_camera_place_status (RETAIL GAMECORE 0x401da188):
// UPGRADED: mods -- is_cliff_rise_delay_camera_place_status is hookable
inline int32_t is_cliff_rise_delay_camera_place_status(const char* placeStatus) {
    AOM_MOD_HOOK(is_cliff_rise_delay_camera_place_status, placeStatus);
    const ColPlaneInfoFilter& work = reinterpret_cast<const CameraPlaceStatus*>(placeStatus)->colPlaneInfoFilterD0;
    int32_t state = work.exist;

    if (state != 1) {
        return 0;
    }

    uint64_t flags = work.colAttr;                // 401da198 ld a0,16(a0)
    uint64_t masked = flags & (0xf000ULL << 30);  // 401da19c/a0 ori 0xf000 ; dsll 30

    if (masked == (0xa000ULL << 30)) {  // 401da1c0/c4 ori 0xa000 ; dsll 30
        return 1;
    }

    return 0;
}

// Exact port of get_snipe_position_decide_parameter_game_camera (RETAIL GAMECORE 0x401EBDA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDD48 -- retail game camera, control block and common-param offsets
// UPGRADED: mods -- get_snipe_position_decide_parameter_game_camera is hookable
inline void get_snipe_position_decide_parameter_game_camera(float* lookAtOut, float* pitchYawOut, int32_t gameCam) {
    AOM_MOD_HOOK(get_snipe_position_decide_parameter_game_camera, lookAtOut, pitchYawOut, gameCam);
    char* cam = ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(gameCam));
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(cam);
    ::gamecore::SCameraModeCommonParam* const common = &gc->paramManager.curParam.commonParam;
    ::gamecore::CameraControlBlock* ctrl = &gc->controlBlock;

    int32_t targetObj = CAM_get_target_obj(reinterpret_cast<int32_t*>(&ctrl->camTarget));

    if (targetObj == 0) {
        targetObj = ::gamecore::GAMEUTIL_get_player_obj();
    }

    ::gamecore::GAMEUTIL_get_camera_target_look_at_position(lookAtOut, targetObj);

    float yawLimit = common->sideOfst;
    pitchYawOut[0] = yawLimit;
    pitchYawOut[1] = common->upOfst;

    int32_t mode = ctrl->targetOffset.nearObstacle;

    float distOffset;
    if (mode != 1) {
        distOffset = ctrl->camData[0].distance;
    } else {
        float yawMax = common->offsetLimitX;

        if (yawMax >= 0.0f) {
            if (yawLimit < 0.0f) {
                if (yawMax < -yawLimit) {
                    pitchYawOut[0] = (pitchYawOut[0] >= 0.0f) ? yawMax : -yawMax;
                }
            } else if (yawMax < yawLimit) {
                pitchYawOut[0] = (pitchYawOut[0] >= 0.0f) ? yawMax : -yawMax;
            }
        }

        float pitchMax = common->offsetLimitY;
        if (pitchMax >= 0.0f) {
            float pitch = pitchYawOut[1];
            if (pitch < 0.0f) {
                if (-pitch > pitchMax) {
                    pitchYawOut[1] = (pitchYawOut[1] >= 0.0f) ? pitchMax : -pitchMax;
                }
            } else if (pitch > pitchMax) {
                pitchYawOut[1] = (pitchYawOut[1] >= 0.0f) ? pitchMax : -pitchMax;
            }
        }

        distOffset = ctrl->camData[0].distance;
    }

    pitchYawOut[3] = 0.0f;
    pitchYawOut[2] = -distOffset;
}

// Exact port of is_proper_camera_target_game_camera (PREVIEW GAMECORE 0x401CDC78):
// UPGRADED: mods -- is_proper_camera_target_game_camera is hookable
inline int32_t is_proper_camera_target_game_camera(const char* cameraman) {
    AOM_MOD_HOOK(is_proper_camera_target_game_camera, cameraman);
    int32_t target = get_cur_camera_target(cameraman);
    if (target == 0) {
        return 0;
    }
    uint8_t* charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target))));
    if (charClass != 0) {
        return 1;
    }
    return 0;
}
}  // namespace gamecore
