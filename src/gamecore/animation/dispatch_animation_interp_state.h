#pragma once
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../camera/camera_control_block_struct.h"
#include "../camera/lws_anime_mode_base_struct.h"

namespace gamecore {
inline std::int32_t computePositionOffsetDispatch(float* out, const float* srcA, void* state,
                                                  ::gamecore::CameraControlBlock* work);
}

float getTargetRollAngle(::gamecore::CameraControlBlock* obj);  // 0x401c8c90

// Exact port of dispatchAnimationInterpState (RETAIL GAMECORE 0x401EACF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CCCC8 -- retail LWS-param/record/control-block offsets; states 3,4 do nothing
// UPGRADED: mods -- dispatchAnimationInterpState is hookable
// Jump table at 0x40233A60 maps state 0,1 -> 0x401ead70; 2 -> 0x401eae18; 3,4 -> the epilogue.
inline void dispatchAnimationInterpState(std::uint8_t* lwsModeRaw, std::uint8_t* controlBlockRaw,
                                         std::uint8_t* cameraTargetRaw) {
    AOM_MOD_HOOK(dispatchAnimationInterpState, lwsModeRaw, controlBlockRaw, cameraTargetRaw);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockRaw);
    ::gamecore::LwsAnimeModeBase* const lwsMode = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsModeRaw);
    std::int32_t state = lwsMode->interpState;
    if (static_cast<std::uint32_t>(state) >= 5u)
        return;

    ::gamecore::CameraBaseData* lwsData = &lwsMode->lwsBaseData;
    ::gamecore::CameraBaseData* curData = &lwsMode->curBaseData;
    ::gamecore::CameraBaseData* startData = &lwsMode->startBaseData;
    ::gamecore::CameraBaseData* outStartData = &lwsMode->outStartBaseData;

    float f20, f21, distRatio, dirRatio;

    switch (state) {
    case ::gamecore::kLwsInterpIn:
    case ::gamecore::kLwsInterpInDone: {
        f20 = 0.0f;
        // 0x401ccd4c R_MIPS_26 -> get_camera_lws_animation_param (MANAGER 0x402DA990); the
        // returned handle is a flat 32-bit PS2 address, as at cam.h's and
        // camera/game_camera.h's sites for the same callee.
        const std::int32_t lwsParam = ::manager::get_camera_lws_animation_param(reinterpret_cast<std::uint8_t*>(
            static_cast<std::uintptr_t>(reinterpret_cast<std::int32_t&>(lwsMode->lwsAnimation.addr))));
        std::uint8_t* lwsParamRec = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(lwsParam));
        float curvePower = lwsMode->interpCurvePower;
        float interpTime = lwsMode->interpTime;
        f21 = gamecore::CAM_get_interp_ratio_by_time(
            curvePower, interpTime,
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lwsParamRec)->inDirTime, f20, 1);
        f20 = gamecore::CAM_get_interp_ratio_by_time(
            curvePower, interpTime,
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lwsParamRec)->inDistTime, 0.0f, 1);

        int interpMode = lwsMode->interpMode;
        gamecore::CAM_get_interp_cam_and_look_at_posi(curData->camPosi, curData->lookAtPosi, startData->camPosi,
                                                      startData->lookAtPosi, lwsData->camPosi, lwsData->lookAtPosi, f21,
                                                      f20, interpMode);

        curData->roll = ::manager::GAMEUTIL_get_interp_value(lwsData->roll, startData->roll, f21);
        curData->viewAngle = ::manager::GAMEUTIL_get_interp_value(lwsData->viewAngle, startData->viewAngle, f20);
        curData->timeScaleRatio =
            ::manager::GAMEUTIL_get_interp_value(lwsData->timeScaleRatio, startData->timeScaleRatio, f20);
        break;
    }

    case ::gamecore::kLwsInterpOut: {
        f20 = 0.0f;
        dirRatio = gamecore::CAM_get_interp_ratio_by_time(lwsMode->interpCurvePower, lwsMode->interpTime2,
                                                          lwsMode->outDirTime, f20, 1);
        distRatio = gamecore::CAM_get_interp_ratio_by_time(lwsMode->interpCurvePower, lwsMode->interpTime2,
                                                           lwsMode->outDistTime, f20, 1);

        f21 = lwsMode->baseDistToLookAt;
        if (f21 <= f20) {
            f21 = get_mode_common_data_filter_base_dist_to_look_at(reinterpret_cast<const int*>(controlBlockRaw));
        }

        // Three distinct 16-byte frame slots: sp+0, sp+0x10, sp+0x20.
        alignas(16) std::uint8_t sp00_buf[16];
        alignas(16) std::uint8_t sp16_buf[16];
        alignas(16) std::uint8_t sp32_buf[16];

        *reinterpret_cast<std::uint64_t*>(sp32_buf) =
            reinterpret_cast<std::uint64_t&>(controlBlock->baseLookAt.lookAt[0]);
        *reinterpret_cast<std::uint64_t*>(sp32_buf + 8) =
            reinterpret_cast<std::uint64_t&>(controlBlock->baseLookAt.lookAt[2]);

        gamecore::computePositionOffsetDispatch(reinterpret_cast<float*>(sp16_buf),
                                                reinterpret_cast<const float*>(sp32_buf), lwsModeRaw, controlBlock);
        gamecore::CAM_get_camera_position_by_look_at(f21, reinterpret_cast<float*>(sp00_buf),
                                                     reinterpret_cast<const float*>(sp16_buf),
                                                     reinterpret_cast<const float*>(sp32_buf));

        int outInterpType = lwsMode->outInterpType;
        if (outInterpType == 2) {
            gamecore::CAM_get_safety_cam_and_look_at_posi(sp00_buf, sp32_buf, sp00_buf, sp32_buf, controlBlockRaw,
                                                          cameraTargetRaw, 1);
        } else {
            gamecore::CAM_get_safety_cam_and_look_at_posi(sp00_buf, sp32_buf, sp00_buf, sp32_buf, controlBlockRaw,
                                                          cameraTargetRaw, 0);
        }

        int interpMode = lwsMode->interpMode;
        gamecore::CAM_get_interp_cam_and_look_at_posi(
            curData->camPosi, curData->lookAtPosi, outStartData->camPosi, outStartData->lookAtPosi,
            reinterpret_cast<const float*>(sp00_buf), reinterpret_cast<const float*>(sp32_buf), dirRatio, distRatio,
            interpMode);

        f20 = getTargetRollAngle(controlBlock);

        curData->roll = ::manager::GAMEUTIL_get_interp_value(f20, outStartData->roll, dirRatio);
        curData->viewAngle = ::manager::GAMEUTIL_get_interp_value(controlBlock->commonParam->viewAngle,
                                                                  outStartData->viewAngle, distRatio);
        curData->timeScaleRatio = ::manager::GAMEUTIL_get_interp_value(controlBlock->commonParam->timeScaleRatio,
                                                                       outStartData->timeScaleRatio, distRatio);
        break;
    }

    default:
        break;
    }
}
