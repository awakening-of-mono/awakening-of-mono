#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"

namespace manager {
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);
}  // namespace manager

namespace kernel {}  // namespace kernel
