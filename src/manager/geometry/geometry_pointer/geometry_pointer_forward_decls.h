#pragma once

#include <cstdint>

namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // geometry_pointer.h:52  (0x402abc88)
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // geometry_pointer.h:174 (0x402ac758)
std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);  // 0x402acbd0
float GetPointDistanceFromPlane(const float* v1, const float* v2);  // (0x402ae0a0)
void GetPlaneFittingVector(float* out, const float* a, const float* b);  // game_util.h:7362     (0x402ae550)
float GetDistanceSquare(const float* a, const float* b);                 // 0x402afaa0
std::int32_t FlushCollisionWork(std::int32_t obj);                       // (0x4026f478)
void ForceUnparentLayoutObj(std::int32_t obj);  // (0x4026f6d0); a0=char obj -> GetLayoutClass(obj)
}  // namespace manager
