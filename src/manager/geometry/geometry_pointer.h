#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdio>  // AOM_DIAG_CLOTH probes
#include <cstdlib>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"   // vu0::, VF00, vec4f, etc.
#include "../../kernel/isys/strhash_resolve.h"  // kernel::xff2sym::resolveExternal (cloth-cfg bind)
#include "../collision/clip_finder.h"           // GetCollisionDB*, GetCollisionEdge*
#include "../../debug/debug_hooks_backend.h"    // debugLog
#include "../debug/edit_work_pool.h"

extern "C" int aomcc_cloth_execCustomSim(uint32_t fnAddr, int32_t obj, float dt, float p2, int32_t tgt, int32_t flag);
extern "C" int aomcc_cloth_constraintCb(uint32_t fnAddr, uint8_t* clothNode, uint8_t* objData, void* clothParams);

namespace kernel {
void SetQuaternionByAxisRotateV(float* q, std::int16_t angle, const float* axis);
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
}  // namespace kernel

namespace manager {

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii);
inline float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);
inline void GetNormalPlane(float* outPlane, const float* inPlane);
inline void GetQuaternionFromDir(float* outQuat, const float* fromDir, const float* toDir, int useAcos);
// Forward declarations for functions defined later in this file whose callers precede them.
inline float GetDistanceSquare(const float* a, const float* b);
inline float GetPointDistanceFromPlane(const float* plane, const float* point);  // 0x402ae0a0
inline void SetGeometryPointerChainPos(::manager::GeometryPointer* geomPtr, float s, uint32_t objId, uint32_t nodeId);
inline void GetMatrixFromQuatPos(float* outMatrix, const float* quatPos);                                 // 0x402af648
inline void GetClothQuaternion(float* outQ, int32_t obj, int32_t chainIdx, int32_t nodeIdx, float time);  // 0x402b3190
inline void GetClothPosition(float* outPos, int32_t obj, int32_t chainIdx, int32_t nodeIdx, float time);  // 0x402b3310

// Forward declarations for externals used in this file
// iosGetCosf is a C-linkage KERNEL function (0x40011048)

// TU restructure: bodies split into 4 files (included in original order).
#include "geometry_pointer/geometry_pointer_position.h"
#include "geometry_pointer/direction_matrix.h"
#include "geometry_pointer/plane_intersection.h"
#include "geometry_pointer/look_at_quaternion.h"
#include "geometry_pointer/region_volume.h"
#include "geometry_pointer/cloth_dynamics.h"
#include "geometry_pointer/localize_matrix_plane_ops.h"
#include "geometry_pointer/matrix_from_quat_pos.h"
#include "geometry_pointer/plane_fitting.h"
#include "geometry_pointer/cloth_work.h"
#include "geometry_pointer/cube_cylinder_volume.h"
#include "geometry_pointer/elliptical_includes.h"
