#pragma once

#include "net_mirror_backend.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>                                  // std::fprintf (AOM_GETMAINANIM_UNBANK diag probes)
#include <cstdlib>                                 // std::getenv  (AOM_GETMAINANIM_UNBANK diag probes)
#include "../../kernel/memory/ps2_memory.h"        // ps2mem::createPartition (PS2-addressable def scratch)
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport (calcJumpTakeoffVelocity)
#include "../../link/extern_c_forward_decls.h"     // FUN_40231xxx, decodeAnimKeyframeQuat etc.
#include "../motion/anim_obj_def_struct.h"
#include "object_animation_frame_struct.h"
#include "anim_track_desc_struct.h"
#include "../motion/motion_ik_struct.h"
#include "../particle/particle_effect_struct.h"
#include "../tex/nto_header_struct.h"
#include "../demo/demo_orient_info_struct.h"

namespace manager {

void interpAnimKeyframe(float time, uint32_t* out1, uint32_t* out2, uint32_t* out3, int dataPtr, short count);
void interpAnimVec3(float t, float* out, int format, void* dataPtr, int frameA, int frameB);  // 0x40230528
inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850
extern "C" int GetMotionFrameWithOutsideLimit(float scaledTime, float multiplier, float* curFrame, float* totalFrame,
                                              int frameCount);
extern "C" int GetMotionFrameDirectResource(uint8_t* animData1, uint8_t* animData2, uint8_t* resPtr, float scaledTime,
                                            float speed);
inline void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos, uint8_t* rot);

// --- Geometry helpers ---
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
}  // namespace manager
#include "../geometry/geometry_pointer/get_geometry_pointer_object.h"
namespace manager {
void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* windVector);
int32_t GetClothDynamics(int32_t objHandle, float dt, float param2, int collisionMode, int collDB);
void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat,
                                    void* vec);

int32_t checkAnimationEventsInRange(float currentTime, float prevTime, uint8_t* flags, int32_t format,
                                    void** rangeData);

// --- Character helpers ---
void ResetCharacterClassAnimeFrameTableInfo(::manager::CharacterClass* charClass);
struct ScriptLwsOriClass;
ScriptLwsOriClass* GetScrLwsOriClass(uint8_t* obj);
int32_t CallMotShiftCallBackElemLeaveFunc(const int32_t* cbArray, int32_t motionId, int32_t param3);

// Forward declarations needed before mutual-recursion bodies below.
int GetMotionFrame(float speed, float deltaTime, float* curFrame, float* totalFrame, int totalFrames);
int32_t startMotionTransition(float dt, int32_t* desc, uint64_t obj);
void updateBlendIn(float speed, uint64_t ccBase);

void interpAnimQuatScale(float time, float prevTime, uint32_t* out, int dataPtr, short count);
void interpAnimQuatFormat6(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatEventExt(float time, float prevTime, uint32_t* out, int dataPtr, short count);
void interpAnimKeyframeQuat(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatBitfield(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatWithOffset(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatDualFrame(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatSmallFrames(float time, uint32_t* out, int dataPtr, short count);
void interpAnimPosKeyframeQuat(float time, uint32_t* out, int dataPtr, short count);
uint64_t interpAnimQuatWithEvents(float time, float prevTime, uint32_t* out, int dataPtr, short count);
void interpAnimQuatFormat21to23(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatWithMask(float time, float prevTime, uint32_t* out, int dataPtr, uint32_t mask, short count);
void interpAnimQuatBitfieldExt(float time, uint32_t* out, int dataPtr, short count);
void interpAnimQuatWithEventExt(float time, float prevTime, uint32_t* out, int dataPtr, short count);
int ExecMotionSyncAnimation(void* parentObj, void* syncData, float blendWeight, float timeDelta);
void isysAddGroupWithLinkParam(int32_t obj, int32_t groupId, int param3, int param4);

// TU restructure: bodies split into 5 files (included in original order).
#include "animation_slot_blend.h"
#include "../character/calc_jump_takeoff_velocity.h"
#include "animation_forward_decls.h"
#include "../tex/tex_animation_one.h"
#include "interp_anim_keyframe.h"
#include "animation_class.h"
#include "script_animation.h"
#include "character_anim_mode_dispatch.h"
