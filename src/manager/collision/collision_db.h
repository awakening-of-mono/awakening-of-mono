#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../lighting/fog_col_man_struct.h"

// Forward declarations needed within the body of this file before the
// transitional bottom-includes make them available via collision_and_character_includes.h / clip_finder.h.

namespace manager {
void triangleDispSetup();
void trianglePolyColor(int32_t mode, float r, float g, float b, float a);
}  // namespace manager

// attrClassExceptionJudgeCB: collision-filter callback passed to ClipCollisionFinderCallBack.
// Declared at GLOBAL scope (never inside a namespace — a namespaced extern-C decl aliases the
// global symbol and makes &fn an ambiguous overload set).
extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

namespace manager {
extern int GetLayoutParentObj(uint8_t* layoutClassPtr);

extern int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);

extern void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);

extern float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii);
extern float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);

extern void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
extern void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);

// iosDlPushLayer/PopLayer: PS2 DMA layer control — used in DebugDispCollisionFinder.
// Defined in kernel (ported stub). Forward-declared here to avoid PS2-hardware skip.
extern void iosDlPushLayer(int32_t layer);
extern void iosDlPopLayer();

extern void GetCollisionDBEdgeInfo(int32_t* out, int32_t collResult);

extern bool GetCollisionEdgePointerOtherSideDBData(int32_t* out, const int32_t* edgeInfo);

extern void GetCollisionEdgePointerVertexPoint(int32_t* out, const int32_t* edgeInfo);

extern int32_t GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc(int32_t* outBuf, int32_t objHandle, void* cbRaw);

extern void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

extern void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

extern void GetPlaneFittingPointForUnnormalizedPlane(float* out, const float* plane, const float* point);

extern float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);

extern void glBlendFunc(int32_t srcFactor, int64_t dstFactor);
}  // end forward-decl block

namespace manager {

extern uint32_t triEdgeNextVertex[4];  // defined in coll_constraint_solver.h
extern uint32_t triEdgePrevVertex[4];

// TU restructure: bodies split into 3 files (included in original order).
#include "../root_dynamics/charrootdyn_collision_db.h"
#include "collision_finder_edge_link.h"
#include "collision_db_tail_includes.h"
