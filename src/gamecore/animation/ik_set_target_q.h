#pragma once
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include <cstdint>
#include <cstring>

extern int32_t DldSysUndefSymbol;


namespace manager {
int32_t GetSkeletonFocusNode(uint32_t* refAddr);
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
void GetCharacterClassNodeQuaternionPos(std::int32_t* outQuatPtr, std::int32_t* outPosPtr,
                                        ::manager::CharacterClass* cc, std::int32_t nodeIdx, std::int32_t useCached);
void GetTargetLookAtQuaternionOnBase(void* outQuat, const void* a1, const void* a2, const void* a3, const void* t0,
                                     const void* t1, const void* t2, const void* t3, const void* stack0,
                                     const void* stack8);
}  // namespace manager

alignas(16) static const float ikAimUpVector0[4] = {-0.0f, 1.0f, -0.0f, 0.0f};
alignas(16) static const float ikAimUpVector1[4] = {-0.0f, 1.0f, -0.0f, 0.0f};

