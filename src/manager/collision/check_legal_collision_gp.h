#pragma once

#include <cstdint>
#include <cstring>

namespace manager {

bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);  // (0x402acc60)
std::int32_t GetClothDynamics(std::int32_t objHandle, float dt, float param2, std::int32_t targetParam,
                              std::int32_t flagParam);  // geometry_pointer.h:1442 (0x402b1928)
void CompletePlaneD(float* plane, const float* point);  // (0x402ae130)
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane,
                                 const ::vu0::vec4f& point);                  // 0x402ae2e0
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);  // geometry_pointer.h:161 (0x402ac700)
void GetGeometryPointerSurfaceAttribute(
    std::uint64_t* out,
    const ::manager::GeometryPointer* geo);  // (0x402ac9f8)
void GetLayoutClassWindGeometry(::manager::LayoutClass* obj,
                                const float* windVector);  // (0x40270388)

// NOTE (2): ClipCollisionDirectCallBackOneObj is intentionally NOT adapted here —
// it is DEFERRED (no faithful 8-arg body in-tree; see header banner + db_update_queue.md).

}  // namespace manager
