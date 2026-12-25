#pragma once

#include <cstdint>

namespace manager {

std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB, std::int32_t filterParam);
// ClipCollisionFinder (0x402A0AF8)
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, std::int32_t* finder);
// GetCollisionDBLastPointOnCurrentPlane (0x402A30F0)
inline void GetCollisionDBLastPointOnCurrentPlane(float* outPoint, std::uint8_t* collisionDB, const float* refPoint);
void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const std::int32_t* collResult,
                                                      const float* targetPoint);
}  // namespace manager
