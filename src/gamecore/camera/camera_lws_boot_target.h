#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"

// Forward declarations
uint32_t CAM_get_target_obj(const void* obj);
namespace manager {
inline void SetGeometryPointerGlobalStatePointer(::manager::GeometryPointer* geoPtr, uint32_t nodeId, uint32_t boneId,
                                                 uint32_t* rotVec, uint32_t* posVec);
extern int DldSysUndefSymbol;
inline int is_same_camera_lws_animation(int slotIndex, int animPtr);
inline int32_t end_camera_lws_animation(int32_t slot);
int32_t boot_camera_lws_animation(float startFrame, int32_t resObj, int32_t geoSrc, int32_t cbPC, int32_t cbArg,
                                  int32_t cbX);
}
inline int32_t is_base_mode_manager_update_game_camera_param_manager(const int32_t* paramMgr);
