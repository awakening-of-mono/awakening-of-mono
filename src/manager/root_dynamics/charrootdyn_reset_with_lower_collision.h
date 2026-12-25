#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Forward declarations
// ClipCollisionFinderCallBack (0x402A09F0)
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);  // 0x4026f5f0
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);         // 0x402ac758
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);         // 0x402abc88
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);           // 0x4026f968
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);       // 0x402abfa0

}  // namespace manager

namespace manager {}  // namespace manager
