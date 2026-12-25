#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

extern "C" {
std::int64_t CheckUnderVariableXZSurface(std::uint8_t*, const std::uint8_t*, const std::uint8_t*,
                                         const std::uint8_t*);  // 0x402a1e58
// Slide-exception filter callback (MANAGER 0x4025C618) — the raw address the
// disasm loads (lui 0x4026 + addiu -0x39E8 = 0x4025C618, NOT 0x4026c618).
// Passed as the ClipCollisionFinderCallBack `cb` param; must be a host fn-ptr.
std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);
}
namespace manager {
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB,
                                          std::int32_t filterParam);            // 0x402a09f0
std::int32_t AddTwoWayLinkNext(std::int32_t headAddr, std::int32_t nodeAddr);   // 0x402c1300
std::int32_t DeleteTwoWayLink(std::int32_t nodeAddr);                           // 0x402c1328
inline std::int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);  // 0x402ac8c8
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos,
                                         std::int32_t* finder);  // 0x402a0af8
}
namespace manager {
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402ac6b8
}
