#pragma once

#include <cstdint>
#include <cstdio>    // std::fprintf (blend-chain diag)
#include <cstdlib>   // std::getenv (AOM_DIAG_BLEND)
#include <malloc.h>  // alloca: the host form of `subu sp,sp,v0`
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"        // ps2low/ps2lowp: sub-64KB main-RAM shadow
#include "../../kernel/isys/strhash_resolve.h"     // kernel::xff2sym::resolveExternal/MakeStrHashValue
                                                   // (runtime-linked _AnimObjDef/_BlendMotionDef class sentinels)
#include "../../kernel/math/ios_math_constants.h"  // reloc-named KERNEL .rodata unit vectors

void* ResetDamageClass(void* obj);                      // ::  0x402df678
void CheckLetter(void* obj, void (*cb)(void*, void*));  // ::  0x402df430

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

#include "../animation/motion_ik_base_position.h"
#include "anim_obj_def_struct.h"
#include "../animation/anim_key_track_struct.h"
#include "../animation/anim_track_desc_struct.h"
#include "blend_motion_def_struct.h"
#include "motion_ik_struct.h"

namespace manager {

// Debug text logger
void debugLog(const char* fmt, ...);

// GetMotionFloatFrameNoCaribration (MANAGER 0x4022ec88).
// Distinct from the local GetMotionFloatFrameNoCaribration (0x40237bc0) below.
extern "C" void GetMotionFloatFrameNoCaribration(uint8_t* quatBuffer, uint8_t* nodeStruct, int nodeCount, float frame);

extern int32_t DldSysUndefSymbol;
uint32_t getBlendBaseMotion(const uint32_t* blendRef);
uint32_t getBlendLastMotion(const uint32_t* blendRef);

void GetMotionNodeQuaternionPosWithFlags(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId,
                                         int nodeIdx, int flags);

void getMotionNodeQuatIntFrame(uintptr_t out, uint32_t motionRes, int32_t frame, uint32_t count);

// TU restructure: bodies split into 10 files (included in original order).
#include "motion_direct_resource_frame.h"
#include "motion_frame_info.h"
#include "motion_matrix_of_childs.h"
#include "../root_dynamics/motrootdyn_startparentpointxzfit.h"
#include "../root_dynamics/motrootdyn_startxz.h"
#include "../root_dynamics/motrootdyn_startxzfit_from.h"
#include "../root_dynamics/motrootdyn_startmotionfall.h"
#include "../root_dynamics/charrootdyn_offset.h"
#include "../root_dynamics/motrootdyn_startpendulum.h"
#include "motion_tail_includes.h"
