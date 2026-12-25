#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

namespace kernel {}  // namespace kernel

namespace manager {

float GetYHeightOfPlaneXZProjection(const float* plane, const float* point);  // 0x402AE210
float GetPointDistanceFromPlane(const float* v1, const float* v2);            // 0x402AE0A0
void CopyCollisionEdge(std::uint32_t* dst, const std::uint32_t* src);         // 0x402A2A70
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane,
                                 const ::vu0::vec4f& point);  // 0x402AE2E0
void GetGeometryPointerWithCollisionEdgeGlobalPoint(::manager::GeometryPointer* out, const std::int32_t* edgeInfo,
                                                    const float* targetPoint, std::int32_t param4);  // 0x40296940
bool GetCollisionEdgePointerOtherSideDBData(std::int32_t* out,
                                            const std::int32_t* edgeInfo);    // 0x40295990
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);                  // 0x402A04D0
std::int32_t GetCollisionDBAttributeAdr(const std::uint8_t* collResult);      // 0x402A0860
void GetCollisionDBSurfBoundary(float* out, const std::int32_t* collResult);  // 0x40294620
float GetPlaneSlopeDegree(const float* plane);                                // 0x402AE3C8
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, std::int32_t* finder);
inline void GetCollisionEdgePointerVertexPoint3(std::uint32_t* outTri, std::uint32_t* edgePtr);

}  // namespace manager

namespace kernel {
inline float iosGetACosfExact(float val);
}  // namespace kernel

// Exact port of acceptEdgeCollisionCandidate (RETAIL MANAGER 0x40259D30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40255128 -- the candidate must clear the edge-normal probes against
// UPGRADED: mods -- acceptEdgeCollisionCandidate is hookable
// t4's collision DB and have an other-side surface; the angle uses acos*57.29578f
extern "C" inline int acceptEdgeCollisionCandidate(std::uint8_t* a0, float f12, float f13, std::uint8_t* a1,
                                                   std::uint8_t* a2, std::uint8_t* a3, std::uint8_t* t0,
                                                   std::uint8_t* t1, std::uint8_t* t2, std::uint8_t* t3,
                                                   std::uint8_t* t4) {
    AOM_MOD_HOOK(acceptEdgeCollisionCandidate, a0, f12, f13, a1, a2, a3, t0, t1, t2, t3, t4);
    using namespace manager;
    using namespace vu0;

    std::uint8_t* const out = a0;
    ::manager::EdgeSearchResult* const res = reinterpret_cast<::manager::EdgeSearchResult*>(a0);
    std::uint8_t* const edge = a1;
    std::uint8_t* const surface = a2;
    const float* const planeA = reinterpret_cast<const float*>(a3);
    const float* const planeB = reinterpret_cast<const float*>(t0);
    const std::int32_t count =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(t1)));
    const float* const point = reinterpret_cast<const float*>(t2);
    std::int32_t* const collDB = reinterpret_cast<std::int32_t*>(t4);

    alignas(16) float targetPoint[4] = {};
    alignas(16) float normalNudge[4] = {};
    alignas(16) float probeStart[4] = {};
    alignas(16) std::uint8_t clipRec[0x50] = {};
    alignas(16) float surfBoundary[4] = {};
    alignas(16) float fitPoint[4] = {};
    alignas(16) float probeEnd[4] = {};
    std::memcpy(targetPoint, point, 16);
    const float edgeHeight = res->edgeHeight;
    const float edgeDistance = res->edgeDistance;

    const float hY = GetYHeightOfPlaneXZProjection(planeA, point);
    targetPoint[1] = hY;
    const float heightGap = ::vu0::ps2_fsub(hY, point[1]);
    const float planeBDist = (GetPointDistanceFromPlane(planeB, point) < 0.0f)
                                 ? -GetPointDistanceFromPlane(planeB, point)
                                 : GetPointDistanceFromPlane(planeB, point);
    const float lhs = ::vu0::ps2_fadd(::vu0::ps2_fmul(heightGap, heightGap), ::vu0::ps2_fmul(planeBDist, planeBDist));
    const float rhs =
        ::vu0::ps2_fadd(::vu0::ps2_fmul(edgeHeight, edgeHeight), ::vu0::ps2_fmul(edgeDistance, edgeDistance));
    if (!(lhs < rhs))
        return 0;

    {
        const vec4f pt = load(targetPoint);
        GetPlaneFittingPoint(reinterpret_cast<vec4f*>(targetPoint), *reinterpret_cast<const vec4f*>(planeB), pt);
    }
    const float* const edgePlane = reinterpret_cast<const float*>(GetCollisionDBPlane(edge));
    {
        const vec4f n = load(edgePlane);
        store(normalNudge, vmove_xyz(n, vmulq(n, vrsqrt(VF00.w, dot3(n, n)))));
        store(normalNudge, vmulbc_xyz_x(load(normalNudge), qmtc2(0.00999999977648258209228515625f)));
    }
    store(probeStart, vadd_xyz(load(targetPoint), load(normalNudge)));
    if (ClipCollisionFinder(clipRec, probeStart, t3, collDB) != nullptr) {
        GetPlaneFittingPoint(reinterpret_cast<vec4f*>(fitPoint), *reinterpret_cast<const vec4f*>(edgePlane),
                             *reinterpret_cast<const vec4f*>(t3));
        store(probeEnd, vadd_xyz(load(fitPoint), load(normalNudge)));
        if (ClipCollisionFinder(clipRec, probeStart, probeEnd, collDB) != nullptr) {
            alignas(16) std::uint32_t vtx[4] = {};
            GetCollisionEdgePointerVertexPoint3(vtx, reinterpret_cast<std::uint32_t*>(edge));
            store(probeStart, vadd_xyz(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(vtx[2])), load(normalNudge)));
            if (ClipCollisionFinder(clipRec, probeStart, probeEnd, collDB) != nullptr)
                return 0;
        }
    }

    std::uint8_t* const other = reinterpret_cast<std::uint8_t*>(&res->upperPlaneHit);
    if (!GetCollisionEdgePointerOtherSideDBData(reinterpret_cast<std::int32_t*>(other),
                                                reinterpret_cast<const std::int32_t*>(edge)))
        return 0;
    CopyCollisionEdge(&res->edgeObject, reinterpret_cast<const std::uint32_t*>(edge));
    GetGeometryPointerWithCollisionEdgeGlobalPoint(&res->geometryPointer, reinterpret_cast<const std::int32_t*>(edge),
                                                   targetPoint,
                                                   static_cast<std::int32_t>(static_cast<std::uint32_t>(count) >> 31));
    if (GetCollisionEdgePointerOtherSideDBData(reinterpret_cast<std::int32_t*>(other),
                                               reinterpret_cast<const std::int32_t*>(edge))) {
        res->hasUpperPlane = 1;
        const float* const otherPlane = reinterpret_cast<const float*>(GetCollisionDBPlane(other));
        const float* const surfPlane = reinterpret_cast<const float*>(GetCollisionDBPlane(surface));
        float* const angle = &res->upperPlaneSlope;
        const std::uint32_t degBits = 0x42652EE0u, twoPiBits = 0x40C90FDAu;
        float deg, twoPi;
        std::memcpy(&deg, &degBits, 4);
        std::memcpy(&twoPi, &twoPiBits, 4);
        *angle = ::vu0::ps2_fmul(::kernel::iosGetACosfExact(dot3(load(surfPlane), load(otherPlane))), deg);
        const std::int32_t attr = GetCollisionDBAttributeAdr(other);
        std::memcpy(&res->upperPlaneAttr, ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(attr)), 8);
        GetCollisionDBSurfBoundary(surfBoundary, reinterpret_cast<const std::int32_t*>(surface));
        if (0.0f <= GetPointDistanceFromPlane(otherPlane, surfBoundary))
            *angle = ::vu0::ps2_fsub(twoPi, *angle);
        *angle = -::vu0::ps2_fsub(*angle, 90.0f);
    }

    std::memcpy(res->edgePoint, point, 16);
    GetPlaneFittingPoint(reinterpret_cast<vec4f*>(res->edgeFitPoint), *reinterpret_cast<const vec4f*>(planeB),
                         *reinterpret_cast<const vec4f*>(point));
    res->edgeHeight = heightGap;
    res->edgeDistance = planeBDist;
    res->found = 1;
    res->edgeSlope = GetPlaneSlopeDegree(planeA);
    return 1;
}
