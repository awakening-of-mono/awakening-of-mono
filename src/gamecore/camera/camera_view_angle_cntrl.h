#pragma once

#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"

namespace gamecore {
inline void doit_double_spring_interp_cntrl(uint8_t* ctx, float in, float springK, int32_t mode);
// Exact port of doit_camera_view_angle_cntrl (RETAIL GAMECORE 0x401E3328)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4C50 -- control block at gameCam+0x1370; spring params at common param +0x154..+0x15C
// UPGRADED: mods -- doit_camera_view_angle_cntrl is hookable
inline void doit_camera_view_angle_cntrl(::gamecore::CameraViewAngleCntrl* viewAngleCntrl, void* gameCam, int resetFlag,
                                         float deltaTime) {
    AOM_MOD_HOOK(doit_camera_view_angle_cntrl, viewAngleCntrl, gameCam, resetFlag, deltaTime);
    int* controlBlockWords = reinterpret_cast<int*>(&static_cast<::gamecore::GameCamera*>(gameCam)->controlBlock);

    int lwsMode =
        ::get_cur_using_lws_anime_mode_base_class(static_cast<int>(reinterpret_cast<std::uintptr_t>(gameCam)));
    bool hasViewAngle = false;
    if (lwsMode != 0) {
        hasViewAngle = ::is_view_angle_exist_lws_anime_mode_base(lwsMode);
    }

    if (resetFlag == 1) {
        float view_angle = ::get_view_angle_value(
            hasViewAngle, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(controlBlockWords)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(lwsMode)));
        ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring00, view_angle);
        ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring20, 1.0f);
    } else {
        float f21_view_angle = ::get_view_angle_value(
            hasViewAngle, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(controlBlockWords)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(lwsMode)));
        float f20_zoom_scale = ::get_zoom_scale(static_cast<intptr_t>(hasViewAngle), gameCam, lwsMode);

        const ::gamecore::SCameraModeCommonParam* const modeParam =
            static_cast<::gamecore::GameCamera*>(gameCam)->controlBlock.commonParam.get();
        if (hasViewAngle) {
            char* springBytes = reinterpret_cast<char*>(&viewAngleCntrl->spring20);
            ::manager::set_param_double_spring_interp_common(
                modeParam->viewAngleSpringK1, modeParam->viewAngleMaxSpeed1, modeParam->viewAngleSpringK2, -1.0f,
                reinterpret_cast<float*>(springBytes));
            doit_double_spring_interp_cntrl(reinterpret_cast<uint8_t*>(springBytes), f20_zoom_scale, deltaTime, 0);
            // The multiplier is the view angle, not the zoom scale.
            float adjVal = viewAngleCntrl->spring20.value * f21_view_angle;
            ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring00, adjVal);
        } else {
            ::manager::set_param_double_spring_interp_common(
                modeParam->viewAngleSpringK1, modeParam->viewAngleMaxSpeed1, modeParam->viewAngleSpringK2, -1.0f,
                reinterpret_cast<float*>(viewAngleCntrl));
            doit_double_spring_interp_cntrl(reinterpret_cast<uint8_t*>(viewAngleCntrl), f20_zoom_scale * f21_view_angle,
                                            deltaTime, 0);
            ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring20, 1.0f);
        }
    }

    // Clamp result at offset 0x1c to [1.0f, 179.0f]
    float viewAngle = viewAngleCntrl->spring00.value;
    if (viewAngle < 1.0f) {
        ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring00, 1.0f);
    } else if (viewAngle > 179.0f) {
        ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring00, 179.0f);
    }
}

}  // namespace gamecore
