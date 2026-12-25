#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry,
                                                     std::int32_t unusedFilterArg);  // 0x4025f688

namespace manager {

const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // 0x402AC758
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402ABC88
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams,  // 0x402A09F0
                                     const int32_t* raySegment, int32_t* collDB, void* filterCB, int32_t filterParam);
void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane,  // 0x402AE2E0
                          const vu0::vec4f& point);

inline int32_t testRadialCollision8Dir(uint8_t* geom, float* outDist, uint8_t* collisionDB, float probeRadiusX,
                                       float probeRadiusY, float probeRadiusZ, uint8_t* matrix, int32_t flags);

// Exact port of charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X (RETAIL MANAGER 0x4025CEE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40257A18 -- each of the two probes is testRadialCollision8Dir (flags 1
// and 3) against the quaternion matrix with the geometry point as row 3, in place of three inlined clip calls
// UPGRADED: mods -- charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X is hookable
inline int
charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X(float radiusX, float radiusY, float radiusZ,
                                                           ::manager::GeometryPointer* geomPt,
                                                           uint8_t* hitRecords,      // caller a1
                                                           int32_t* hitResults,      // caller a2
                                                           uint8_t* outQuat,         // caller a0
                                                           uint8_t* collisionDB,     // caller t0
                                                           uint8_t* srcQuat,         // caller t1
                                                           std::uint64_t noLimitMode /*caller t2, never read*/
) {
    AOM_MOD_HOOK(charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X, radiusX, radiusY, radiusZ, geomPt,
                 hitRecords, hitResults, outQuat, collisionDB, srcQuat, noLimitMode);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float sidePoints[8] = {};
    alignas(16) float fitPoints[8] = {};
    alignas(16) float upperPoint[4] = {};
    alignas(16) float lowerPoint[4] = {};
    alignas(16) float center[4] = {};
    alignas(16) float axisOfs[4] = {};
    alignas(16) float frameMat[16] = {};
    alignas(16) float pointDir[4] = {};
    alignas(16) float zAxis[4] = {};
    alignas(16) float fitUp[4] = {};
    alignas(16) float spF0[4] = {};
    alignas(16) float fallbackAxis[4] = {};
    alignas(16) float differencialQuat[4] = {};
    float sp120 = 0.0f;

    const float* const surfPlane = GetGeometryPointerSurfacePlane(geomPt);

    // The three axis-offset vectors take f12/f13/f14 in lanes x/y/z.
    fittingYqAxisOffsetZLaneZ() = radiusZ;
    *fittingYqAxisOffsetX() = radiusX;
    fittingYqAxisOffsetYLaneY() = radiusY;

    GetGeometryPointerPosition(center, geomPt);

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(srcQuat), r0, r1, r2);
        store(frameMat, r0);
        store(&frameMat[4], r1);
        store(&frameMat[8], r2);
        store(&frameMat[12], VF00);
    }
    auto xform = [&](uint32_t vec) {
        return mat4_mul_vec4(load(frameMat), load(&frameMat[4]), load(&frameMat[8]), load(&frameMat[12]),
                             load(ps2ptr<uint8_t>(vec)));
    };
    store(axisOfs, xform(cell::manager::fittingYqAxisOffsetZ));
    store(center, vadd_xyz(load(center), load(axisOfs)));
    store(axisOfs, xform(cell::manager::fittingYqAxisOffsetY));
    store(upperPoint, vadd_xyz(load(center), load(axisOfs)));
    store(lowerPoint, vmove_xyz(load(center), vsub(load(center), load(axisOfs))));
    store(axisOfs, xform(cell::manager::fittingYqAxisOffsetX));
    store(sidePoints, vadd_xyz(load(center), load(axisOfs)));
    store(&sidePoints[4], vmove_xyz(load(center), vsub(load(center), load(axisOfs))));

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(srcQuat), r0, r1, r2);
        store(frameMat, r0);
        store(&frameMat[4], r1);
        store(&frameMat[8], r2);
        store(&frameMat[12], vmove_w(load(center), VF00));
    }

    uint8_t* rec = hitRecords;
    int32_t* result = hitResults;
    int32_t flags = 1;
    for (int i = 0; i < 2; ++i, rec += 80) {
        const int32_t hit = testRadialCollision8Dir(rec, &sp120, collisionDB, radiusX, radiusY, radiusZ,
                                                    reinterpret_cast<uint8_t*>(frameMat), flags);
        flags += 2;
        *result++ = hit;
        if (hit != 0) {
            store(&fitPoints[i * 4], load(rec + 64));
        } else {
            GetPlaneFittingPoint(reinterpret_cast<vec4f*>(&fitPoints[i * 4]),
                                 *reinterpret_cast<const vec4f*>(surfPlane),
                                 *reinterpret_cast<const vec4f*>(&sidePoints[i * 4]));
        }
    }

    // sp+192 = sp+32 - sp+48 (all lanes), xyz normalized: vmul.xyz then vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z by
    // vf0.w = 1.
    {
        const vec4f d = vsub(load(fitPoints), load(&fitPoints[4]));
        store(pointDir, vmove_xyz(d, vmulq(d, vrsqrt(1.0f, dot3(d, d)))));
    }
    store(zAxis, quat_axis_z(load(srcQuat)));
    {
        // sp+224 = normalize(sp+208 x sp+192), w = 0.
        const vec4f a = load(zAxis), b = load(pointDir);
        vec4f c = vopmsub(vopmula(a, b), b, a);
        c.w = 0.0f;
        store(fitUp, vmove_xyz(c, vmulq(c, vrsqrt(1.0f, dot3(c, c)))));
    }
    store(spF0, quat_axis_y(load(srcQuat)));
    store(fallbackAxis, quat_axis_z(load(srcQuat)));

    ::kernel::GetDifferencialQuaternionWithNoRegularize(differencialQuat, fitUp, spF0, fallbackAxis);

    store(outQuat, quat_mul(load(srcQuat), load(differencialQuat)));
    {
        const vec4f r = load(outQuat);
        store(outQuat, vmulq(r, vrsqrt(1.0f, dot4(r, r))));
    }
    store(spF0, quat_axis_y(load(outQuat)));
    return (spF0[1] < 0.0f) ? 1 : 0;
}

}  // namespace manager
