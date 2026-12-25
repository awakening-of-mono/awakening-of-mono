#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry, std::int32_t param);

namespace manager {

inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
float GetPlaneSlopeDegree(const float* plane);
inline void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
inline int32_t testCollisionIntersection(uint32_t param1, uint32_t param2, uint8_t* param3, uint8_t* param4,
                                         int32_t param5, float* posStart, float* posEnd, int32_t* collDB);
inline int32_t* findNearbyCollisionSurface(const int32_t* surface, int32_t* finder);

// Exact port of charrootdyn_updateParentPointGPInfo (RETAIL MANAGER 0x4025ABC8)
// UPGRADED: mods -- charrootdyn_updateParentPointGPInfo is hookable
inline void charrootdyn_updateParentPointGPInfo(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(charrootdyn_updateParentPointGPInfo, charClass);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) std::uint8_t rayCtx[0x50] = {};
    alignas(16) float footOfs[4] = {};
    alignas(16) float rayParams[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float probeOfs[4] = {};
    alignas(16) float rotMat[16] = {};
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float planeQuat[4] = {};
    alignas(16) float refDir[4] = {};
    alignas(16) float posStart[4] = {};
    alignas(16) std::uint8_t surfaceAttr[0x10] = {};
    uint8_t* geo = reinterpret_cast<uint8_t*>(&charClass->layout.geometryPointer);
    uint8_t* const prev = ps2ptr<uint8_t>(charClass->layout.prevPosPtr.addr);
    uint8_t* const pos = ps2ptr<uint8_t>(charClass->layout.posPtr.addr);
    uint8_t* const quat = ps2ptr<uint8_t>(charClass->layout.quatPtr.addr);
    std::uint8_t* const finder = charClass->collisionFinder;

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(rotMat, r0);
        store(&rotMat[4], r1);
        store(&rotMat[8], r2);
        store(&rotMat[12], vmove_w(load(pos), VF00));
    }
    const vec4f m0 = load(rotMat), m1 = load(&rotMat[4]), m2 = load(&rotMat[8]), m3 = load(&rotMat[12]);

    // A MANAGER data cell (sect 6 + 0x6D50): its x and z are cleared and the cell is used in place.
    float* const cell = iyPlaneScratch();
    *reinterpret_cast<uint32_t*>(cell + 0) = 0;
    *reinterpret_cast<uint32_t*>(cell + 2) = 0;
    store(probeOfs, mat4_mul_vec4(m0, m1, m2, m3, load(cell)));
    store(rayParams, vadd_xyz(load(prev), load(probeOfs)));

    std::memcpy(footOfs, ::ZeroPoint, 16);
    footOfs[1] = -charClass->collisionRadius;
    store(rayEnd, mat4_mul_vec4(m0, m1, m2, m3, load(footOfs)));
    store(rayEnd, vadd_xyz(load(rayEnd), load(probeOfs)));

    if (ClipCollisionFinderCallBack(rayCtx, rayParams, reinterpret_cast<const int32_t*>(rayEnd),
                                    reinterpret_cast<int32_t*>(finder),
                                    reinterpret_cast<void*>(&collisionSurfTypeExclude30CB), 0) != nullptr) {
        GetGeometryPointerPosition(geometryPointerPos, reinterpret_cast<::manager::GeometryPointer*>(geo));
        if (geometryPointerPos[1] < reinterpret_cast<const ::manager::CollisionPoint*>(rayCtx)->hitPoint[1])
            geo = rayCtx;
    }

    const float* const plane = GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(geo));
    GetGeometryPointerSurfaceAttribute(reinterpret_cast<uint64_t*>(surfaceAttr),
                                       reinterpret_cast<const ::manager::GeometryPointer*>(geo));
    std::memcpy(&charClass->lastParentColAttr, surfaceAttr, 8);
    std::memcpy(&charClass->parentColAttr, surfaceAttr, 8);
    charClass->parentPlaneSlopeDegree = GetPlaneSlopeDegree(plane);
    std::memcpy(charClass->parentPlane, plane, 16);
    GetPlaneZTopYPlaneCoordQuaternion(planeQuat, plane);
    {
        // The root quaternion's Z axis.
        const vec4f q = load(ps2ptr<uint8_t>(charClass->layout.quatPtr.addr));
        const vec4f sq = vmul(q, q);
        const vec4f p = {q.y * q.x, q.z * q.y, q.w * q.z, q.x * q.w};
        const vec4f p2 = {q.z * q.x, q.w * q.y, q.x * q.z, q.y * q.w};
        vec4f z;
        z.z = (0.0f - sq.x) - sq.y;
        z.y = p.y + p.w;
        z.x = p2.x - p2.y;
        z = {z.x * 2.0f, z.y * 2.0f, z.z * 2.0f + 1.0f, 0.0f};
        store(refDir, z);
    }
    std::uint8_t* const wall = reinterpret_cast<std::uint8_t*>(&charClass->parentEdgeSearch);
    charClass->parentPlaneTurnYAngle = GetTurnYAngleFromGlobalDir(planeQuat, refDir);

    float* const curPos = ps2ptr<float>(charClass->layout.posPtr.addr);
    std::memcpy(posStart, curPos, 16);
    *reinterpret_cast<uint32_t*>(&charClass->parentEdgeSearch.upperPlaneSlope) = 0;
    charClass->parentEdgeSearch.edgeHeight = charClass->collisionRadius;
    charClass->parentEdgeSearch.edgeDistance = 100.0f;
    charClass->parentEdgeSearch.found = 0;
    charClass->parentEdgeSearch.hasUpperPlane = 0;
    const uint32_t slopeBits = *reinterpret_cast<const uint32_t*>(&charClass->parentEdgeSearch.upperPlaneSlope);
    if (testCollisionIntersection(0x3F000000u, slopeBits, wall, geo, 1, posStart, curPos,
                                  reinterpret_cast<int32_t*>(finder)) != 0)
        return;
    int32_t* const near =
        findNearbyCollisionSurface(reinterpret_cast<const int32_t*>(geo), reinterpret_cast<int32_t*>(finder));
    if (near != nullptr)
        (void)testCollisionIntersection(0x3F000000u, 0u, wall, reinterpret_cast<uint8_t*>(near), 1, posStart, curPos,
                                        reinterpret_cast<int32_t*>(finder));
}

}  // namespace manager
