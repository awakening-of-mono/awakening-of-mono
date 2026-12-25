#pragma once

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <intrin.h>  // for __debugbreak() (MSVC replacement for __builtin_trap)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector, ::IdentityQuaternion, ::ZeroPoint, ::All1Vector, ::ZeroVector
#include "../window/window_class_struct.h"

namespace manager {
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548
}  // namespace manager

extern "C" {}
namespace manager {
uint32_t ClipPoint(const float* point, const float* clipMatrix);  // 0x402AD2C0
#ifndef SETGEOMETRYPOINTERNODE_DECL
#define SETGEOMETRYPOINTERNODE_DECL
void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat1,
                                    void* quat2);  // 0x402ACB68
#endif
}  // namespace manager
namespace manager {
struct CameraContext;
}
namespace manager {
CameraContext* iosgluGetCameraContext();
}  // 0x40213570
namespace manager {
inline void texTransRequest(int32_t texObj, int32_t flags, int32_t ctx);                              // 0x4022C7A8
int32_t get_particle_camera_follow_attr_from_effect_id(int32_t effectId);                             // 0x402B9340
std::int32_t CreateScriptSpriteObj(uint64_t partition, int32_t extraDataSize, uint64_t createParam);  // 0x4028F9A8
inline int GetScriptObjWorkSize(void* obj);                                                           // 0x40280158
}  // namespace manager

namespace manager {
extern uint64_t g_sceMpegStreamTypeTable[10][2];
}
using manager::g_sceMpegStreamTypeTable;

#include "../input/pad_manager_data.h"  // spriteMenuCheckSelectPushPad
#include "../input/menu_control_button_context_struct.h"

namespace manager {
void cleanupParticleSegment(int32_t segmentID);  // 0x402B3A88
}  // namespace manager

#include "../particle/particle_lag_backend.h"
#include "../particle/roof_wind_backend.h"

// TU restructure: bodies split into 4 files (included in original order).
#include "../sprite/script_sprite_obj.h"
#include "../particle/particle_system.h"
#include "../sprite/sprite_menu_parts_by_hash.h"
#include "../particle/particle_on_off.h"
