#pragma once
// Exact port of charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit (PREVIEW MANAGER 0x4025d490):

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Forward declarations (exact signatures from ported leaves).
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // geometry_pointer.h:52  (0x402abc88)
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // geometry_pointer.h:174 (0x402ac758)
int32_t getAverageNormal(float* outNormal, uint8_t* outAvgQuads, uint8_t* srcQuat, float radiusX, float radiusY,
                         float radiusZ, uint8_t* centerPos, uint8_t* collisionDB, uint8_t* dirParams,
                         uint8_t* plane);  // get_average_normal.h (0x402574c0)

}  // namespace manager

namespace manager {

// Exact port of charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit (PREVIEW MANAGER 0x4025d490):
// UPGRADED: mods -- charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the host
//   interleave of (a2,a3,t0) against (f12,f13) is a CHOICE, not a derivation -- byte-
//   identical PS2 code either way.  Tie-breaker per CLAUDE.md rule 8: the order every
//   existing host call site already uses.
// Returns: int32_t (400ad5f4 `daddu v0,s2,zero` -- getAverageNormal's result).
inline int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t* out,
                                                                        ::manager::GeometryPointer* geomPt,
                                                                        float radiusXY, float radiusZ,
                                                                        uint8_t* collisionDB, uint8_t* srcQuat,
                                                                        uint8_t* dirParams) {
    AOM_MOD_HOOK(charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit, out, geomPt, radiusXY, radiusZ, collisionDB,
                 srcQuat, dirParams);
    using namespace vu0;

    alignas(16) float avgNormal[4];   // sp+0
    alignas(16) float gpPos[4];       // sp+0x10
    alignas(16) float dirWork[4][4];  // sp+0x20, getAverageNormal's four out quads
    alignas(16) float yAxis[4];       // sp+0x60, rotation-matrix row Y
    alignas(16) float zAxis[4];       // sp+0x70, rotation-matrix row Z
    alignas(16) float diffQuat[4];    // sp+0x80, quat-diff result

    // Registers:
    uint8_t* s1 = out;                        // output quat
    ::manager::GeometryPointer* s2 = geomPt;  // geometry point
    uint8_t* s0 = srcQuat;                    // 400ad4d4 `daddu s0,a3` — source quaternion
    uint8_t* s3 = dirParams;                  // 400ad4b0 `daddu s3,t0`
    uint8_t* s4 = collisionDB;                // 400ad4b8 `daddu s4,a2`
    float f20 = radiusXY;
    float f21 = radiusZ;

    GetGeometryPointerPosition(gpPos, s2);

    // Line 400ad4d8: jal 0x402ac758 (GetGeometryPointerSurfacePlane)
    //   a0 = geomPt (s2)
    // Returns: v0 = plane pointer
    const float* planeHandle = GetGeometryPointerSurfacePlane(s2);

    int32_t normalResult = getAverageNormal(avgNormal,                            // a0  float*   outNormal
                                            reinterpret_cast<uint8_t*>(dirWork),  // a1  uint8_t* directionPtr
                                            s0,                                   // a2  uint8_t* centerPos
                                            f20,                                  // f12
                                            f20,                                  // f13 = f12
                                            f21,                                  // f14
                                            reinterpret_cast<uint8_t*>(gpPos),    // a3  uint8_t* geomPtr
                                            s4,  // t0  uint8_t* param7 (forwarded verbatim to a2 of
                                                 //     0x40257180; the int32_t narrowing truncated it)
                                            s3,  // t1  uint8_t* dirParams
                                            const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(planeHandle)));
    // Line 400ad50c: s2 = v0 (save result)
    int32_t s2_result = normalResult;

    store(yAxis, quat_axis_y(load(s0)));  // 0x4025d514..d548
    store(zAxis, quat_axis_z(load(s0)));  // 0x4025d550..d588

    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, avgNormal, yAxis, zAxis);

    store(s1, quat_mul(load(s0), load(diffQuat)));  // 0x4025d59c..d5cc

    vec4f vf14 = load(s1);
    vec4f vf15 = vmul(vf14, vf14);
    vf15.x = vaddbc_y(vf15, vf15).x;
    vf15.x = vaddbc_z(vf15, vf15).x;
    vf15.x = vaddbc_w(vf15, vf15).x;
    store(s1, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 0x4025d5e4 vrsqrt Q,vf0w,vf15x

    return s2_result;
}

}  // namespace manager
