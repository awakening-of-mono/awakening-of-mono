#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/isys_backend.h"
#include "../../kernel/kernel.h"               // kernel::iosFree
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f + VU0 ops (BLOCK 1-5)
#include "../collision/judge_volume_class.h"   // GetJudgeVolumeClassWorkSize
#include "../motion/motion_ik_struct.h"
#include "control_def_rec_struct.h"

// KERNEL unresolved-helper prototypes used by InitCharacterObj / its demo-motion
// sub-call wrappers (extern "C" must be at global scope; these match the canonical
// signatures in link/extern_c_forward_decls.h).

namespace manager {

void ChangeCharacterObjControlTarget(int32_t obj, int32_t target);      // 0x4024C738
inline void ResetCharacterClassPositionMemoryInfo(uint8_t* charClass);  // 0x4024fd88
inline int32_t DeleteAllTwoWayLink(uint8_t* head,
                                   void (*callback)(int32_t));  // 0x402c1360
inline void FlushCollisionFinder(int32_t* finder);              // collision.h       0x402a48b0
inline void FlushLayoutObjImmediate(int32_t obj);               // 0x4026E9D0

// Forward declarations for functions called from GetScalableTurnQuaternionArray / fittingwithrot:
inline int32_t
CallMotShiftCallBackElemEntryFunc(const int32_t* cbArray, int32_t motionId,
                                  int64_t param3);  // defined below (needs forward decl for Leave wrapper)
inline void GetMotionNodeBasePos(float* outPos, const uint8_t* skelData, const float* quatArray,
                                 int32_t nodeIdx);  // 0x402381E0
inline void GetMotionNodeParentBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                              int32_t nodeIdx);  // 0x40238330
// GetMotionRootIntFrame (0x402353c0)
inline void GetMotionRootIntFrame(uintptr_t out, uint32_t motionRes, int32_t frameIdx);
// GetMotionRootFloatFrame: interpolated root position at float frame.
// GetMotionRootFloatFrame(float frameTime, uint64_t out, uint64_t motionHandle)
inline void GetMotionRootFloatFrame(float frameTime, uint64_t out, uint64_t motionHandle);  // 0x40235xx0

// TU restructure: bodies split into 3 files (included in original order).
#include "character_obj/character_obj_work_size.h"
#include "character_obj/init_character_obj.h"
#include "character_obj/character_class_motion.h"
