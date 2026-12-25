#pragma once
#include "camera_decls.h"
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"

float get_view_angle_value(int32_t isLwsAnime, int32_t controlBlock, void* lwsModeAddr);
float get_zoom_scale(intptr_t isLwsAnime, void* gameCamera, int32_t lwsModeAddr);
void adjust_params_by_velocity_ratio(float yawWeight, float pitchWeight, float* outYawWeight, float* outPitchWeight,
                                     float* velocity, const ::gamecore::CameraControlBlock* controlBlock);
float compute2DDirectionAngle(const uint8_t* param1, uint8_t* param2);
void projectDirectionOntoBasis(uint8_t* obj, uint8_t* vec1, uint8_t* vec2, uint8_t* outObj, uint32_t objHandle);
inline int get_cur_using_lws_anime_mode_base_class(int param);
inline bool is_view_angle_exist_lws_anime_mode_base(int param);

namespace gamecore {

inline void CAM_init_camera_warp_cntrl(int32_t*, int32_t, int32_t, int32_t);
// Exact port of init_camera_warp_work (RETAIL GAMECORE 0x401ED648)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF520 -- the warp words are +0x1830..+0x1838, the warp control +0x1840
// UPGRADED: mods -- init_camera_warp_work is hookable
inline void init_camera_warp_work(::gamecore::CameraControlBlock* cameraWork) {
    AOM_MOD_HOOK(init_camera_warp_work, cameraWork);
    // Tail-call target CAM_init_camera_warp_cntrl is defined in cam.h, included after this point.

    cameraWork->collisionHit = 0;
    cameraWork->collisionClear = 0;
    cameraWork->collisionWarped = 0;

    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&cameraWork->warpCntrl), 0, 0, 0);
}

}  // namespace gamecore
