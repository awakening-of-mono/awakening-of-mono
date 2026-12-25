#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"

namespace kernel {
void SetQuaternionByAxisRotateV(float* q, std::int16_t angle, const float* axis);  // 0x4000F990
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle,
                                                const float* axis);             // 0x4000F9D8
void iosGetStabXZVector(float* out, const float* in);                           // 0x400117A0
void GetYRotQuaternionFromDir(float* q, const float* dir);                      // 0x400100F8
float iosGetASinfExact(float val);                                              // 0x40011408
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
}  // namespace kernel

namespace manager {

std::int32_t GetCollisionEdgePointerHVPlane(std::int32_t* outA, std::int32_t* outB, std::int32_t* outC,
                                            std::int32_t* outD, const std::int32_t* edgeInfo);
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
bool GetCollisionEdgePointerOtherSideDBData(std::int32_t* out, const std::int32_t* edgeInfo);
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
void GetCollisionEdgePointerVertexPoint(std::int32_t* out, const std::int32_t* edgeInfo);
float GetPlaneSlopeDegree(const float* plane);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline void CompletePlaneD(float* plane, const float* point);
inline void charrootdyn_getNoLimitMode(int32_t* out, int32_t cc);
int charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X(float radiusX, float radiusY, float radiusZ,
                                                               ::manager::GeometryPointer* geomPt,
                                                               std::uint8_t* hitRecords, std::int32_t* hitResults,
                                                               std::uint8_t* outQuat, std::uint8_t* collisionDB,
                                                               std::uint8_t* srcQuat, std::uint64_t noLimitMode);
inline int32_t charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB(uint8_t* rayCtx, const uint8_t* posData,
                                                                     const uint8_t* quatData, int32_t count,
                                                                     int32_t* collDB, float radius, float angleSpan);

// UNRECOVERABLE: the GPR and FP argument pools are independent on PS2, so where the three floats sit in
//   the C parameter list is undecidable from the binary. CHOICE: after the first GPR argument, as every
//   call site already spells it.
// Exact port of computeCameraTransform (RETAIL MANAGER 0x402677D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40262258 -- rewritten; a1 receives the up plane, t3 returns the
// unblended edge quaternion
// UPGRADED: mods -- computeCameraTransform is hookable
inline void computeCameraTransform(std::uint8_t* out, float radiusX, float radiusY, float radiusZ, std::uint8_t* plane,
                                   std::uint8_t* hitRecords, std::uint8_t* hitResults, std::uint8_t* charClass,
                                   std::int32_t noUpFlip, std::int32_t otherSide, std::int32_t rawEdgeQuat) {
    AOM_MOD_HOOK(computeCameraTransform, out, radiusX, radiusY, radiusZ, plane, hitRecords, hitResults, charClass,
                 noUpFlip, otherSide, rawEdgeQuat);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    alignas(16) float fitZDir[4] = {};
    alignas(16) float hitToPos[4] = {};
    alignas(16) float edgeZDir[4] = {};
    alignas(16) float sp10[4] = {};
    alignas(16) float edgeDir[4] = {};
    alignas(16) float sp30[4] = {};
    alignas(16) std::uint8_t noLimitMode[0xC] = {};
    alignas(16) std::uint32_t edgeVertices[2] = {};
    alignas(16) std::uint8_t otherSideDBData[0x10] = {};
    alignas(16) float fitQuat[4] = {};
    alignas(16) float turnAxis[4] = {};
    alignas(16) float fitXAxis[4] = {};
    alignas(16) float edgeQuat[4] = {};
    alignas(16) float turnQuat[4] = {};
    alignas(16) float yawQuat[4] = {};
    alignas(16) std::uint8_t rayCtx[0x50] = {};
    alignas(16) float downStabDir[4] = {};
    alignas(16) float slopePlane[4] = {};
    alignas(16) float negUp[4] = {};
    alignas(16) float slopeNormal[4] = {};
    alignas(16) float blendYawQ[4] = {};
    alignas(16) float pitchQuat[4] = {};
    alignas(16) float upStabDir[4] = {};
    alignas(16) float quat[4] = {};
    std::int32_t edgeHVPlane = 0;
    ::manager::GeometryPointer* const edge =
        reinterpret_cast<::manager::GeometryPointer*>(&charClassObj->layout.geometryPointer);
    std::uint8_t* const pos = reinterpret_cast<std::uint8_t*>(sp30);
    std::uint8_t* const up = reinterpret_cast<std::uint8_t*>(sp10);
    std::uint8_t* const fitQ = reinterpret_cast<std::uint8_t*>(fitQuat);
    std::uint8_t* const yawQ = reinterpret_cast<std::uint8_t*>(yawQuat);
    std::uint8_t* const edgeQ = reinterpret_cast<std::uint8_t*>(edgeQuat);

    edgeHVPlane =
        GetCollisionEdgePointerHVPlane(nullptr, nullptr, nullptr, nullptr, reinterpret_cast<const std::int32_t*>(edge));
    charrootdyn_getNoLimitMode(reinterpret_cast<std::int32_t*>(noLimitMode),
                               static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charClass)));
    GetGeometryPointerPosition(reinterpret_cast<float*>(pos), edge);
    GetCollisionEdgePointerVertexPoint(reinterpret_cast<std::int32_t*>(edgeVertices),
                                       reinterpret_cast<const std::int32_t*>(edge));
    {
        const vec4f v1 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(edgeVertices[1]));
        const vec4f v0 = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(edgeVertices[0]));
        store(edgeDir, vmove_xyz(v1, vsub(v1, v0)));
    }
    std::memcpy(up, GetGeometryPointerSurfacePlane(edge), 16);

    if (otherSide != 0 && GetCollisionEdgePointerOtherSideDBData(reinterpret_cast<std::int32_t*>(otherSideDBData),
                                                                 reinterpret_cast<const std::int32_t*>(edge))) {
        std::uint8_t* const other = GetCollisionDBPlane(otherSideDBData);
        vec4f c = vopmsub(vopmula(load(up), load(other)), load(other), load(up));
        c.w = c.w - c.w;
        store(turnAxis, c);
        ::kernel::SetQuaternionByAxisRotateV(turnQuat, 16384, turnAxis);
        vec4f r0, r1, r2;
        quat_matrix_rows(load(turnQuat), r0, r1, r2);
        store(up, mat4_mul_vec4(r0, r1, r2, VF00, load(other)));
    }

    {
        vec4f c = vopmsub(vopmula(load(edgeDir), load(up)), load(up), load(edgeDir));
        c.w = c.w - c.w;
        store(fitZDir, c);
        const vec4f v = load(fitZDir);
        store(fitZDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(fitQ), fitZDir, reinterpret_cast<const float*>(up));

    (void)charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit_X(
        radiusX, radiusY, radiusZ, edge, hitRecords, reinterpret_cast<std::int32_t*>(hitResults), fitQ,
        charClassObj->collisionFinder, fitQ, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(noLimitMode)));

    {
        // The fitted quaternion's Y axis.
        const vec4f q = load(fitQ);
        const vec4f sq = vmul(q, q);
        const vec4f p = {q.y * q.x, q.z * q.y, q.w * q.z, q.x * q.w};
        vec4f y;
        y.z = (0.0f + p.y) - p.w;
        y.y = (0.0f - sq.x) - sq.z;
        y.x = p.x + p.z;
        y = {y.x * 2.0f, y.y * 2.0f + 1.0f, y.z * 2.0f, 0.0f};
        store(up, y);
    }

    if (otherSide == 0) {
        const float c6d8 = charClassObj->motionInterpRootOfs[2];
        const std::int32_t sign = (c6d8 < 0.0f) ? -1 : 1;
        if (sign <= 0) {
            const float c6d4 = charClassObj->motionInterpRootOfs[1];
            const float r = ::vu0::ps2_sqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(c6d4, c6d4), ::vu0::ps2_fmul(c6d8, c6d8)));
            const float radius = ::vu0::ps2_fmul(static_cast<float>(sign), r);

            // The fitted quaternion's X axis.
            const vec4f q = load(fitQ);
            const vec4f sq = vmul(q, q);
            const vec4f p = {q.y * q.x, q.z * q.y, q.w * q.z, q.x * q.w};
            const vec4f p2 = {q.z * q.x, q.w * q.y, q.x * q.z, q.y * q.w};
            vec4f x;
            x.y = 0.0f + (p.x - p.z);
            x.x = (0.0f - sq.y) - sq.z;
            x.z = p2.z + p2.w;
            x = {x.x * 2.0f + 1.0f, x.y * 2.0f, x.z * 2.0f, 0.0f};
            store(fitXAxis, x);

            const std::uint32_t spanBits = 0x4016CBE3u;
            float span;
            std::memcpy(&span, &spanBits, 4);
            if (charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB(
                    rayCtx, pos, fitQ, 4, &charClassObj->collisionFinderCount, radius, span) != 0) {
                store(hitToPos, vmove_xyz(load(pos), vsub(load(pos), load(rayCtx + 0x40))));
                vec4f c = vopmsub(vopmula(load(hitToPos), load(fitXAxis)), load(fitXAxis), load(hitToPos));
                c.w = c.w - c.w;
                store(up, c);
            }
            if (noUpFlip == 0 && *reinterpret_cast<const float*>(up + 4) < 0.0f) {
                const vec4f yAxis = load(::YUnitVector);
                vec4f c = vopmsub(vopmula(yAxis, load(fitXAxis)), load(fitXAxis), yAxis);
                c.w = c.w - c.w;
                store(up, c);
            }
            const vec4f v = load(up);
            store(up, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
        }
    }

    if (plane != nullptr) {
        std::memcpy(plane, up, 16);
        CompletePlaneD(reinterpret_cast<float*>(plane), reinterpret_cast<const float*>(pos));
    }

    const std::int32_t hv = edgeHVPlane;
    if (hv > 0) {
        store(negUp, vmulbc_xyz_x(load(up), qmtc2(-1.0f)));
        ::kernel::iosGetStabXZVector(downStabDir, negUp);
        ::kernel::GetYRotQuaternionFromDir(reinterpret_cast<float*>(yawQ), downStabDir);
        const float a = ::kernel::iosGetASinfExact(*reinterpret_cast<const float*>(up + 4));
        const std::int32_t whole = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(a, 32768.0f), 0x1.921fb4p+1f));
        const std::int16_t angle =
            static_cast<std::int16_t>(static_cast<std::uint16_t>(0u - static_cast<std::uint32_t>(whole)));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(pitchQuat, angle, ::XUnitVector);
        store(yawQ, quat_mul(load(pitchQuat), load(yawQ)));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, 16384, ::XUnitVector);
        store(yawQ, quat_mul(load(quat), load(yawQ)));
    } else if (hv < 0) {
        ::kernel::iosGetStabXZVector(upStabDir, reinterpret_cast<const float*>(up));
        ::kernel::GetYRotQuaternionFromDir(reinterpret_cast<float*>(yawQ), upStabDir);
        const float a = ::kernel::iosGetASinfExact(*reinterpret_cast<const float*>(up + 4));
        const std::int32_t whole = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(a, 32768.0f), 0x1.921fb4p+1f));
        const std::int32_t diff = 16384 - whole;
        const std::int16_t angle =
            static_cast<std::int16_t>(static_cast<std::uint16_t>(0u - static_cast<std::uint32_t>(diff)));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, angle, ::XUnitVector);
        store(yawQ, quat_mul(load(quat), load(yawQ)));
    } else {
        std::memcpy(yawQ, ::kernel::ps2mem::ps2ptr<std::uint8_t>(charClassObj->layout.quatPtr.addr), 16);
    }

    {
        vec4f c = vopmsub(vopmula(load(edgeDir), load(up)), load(up), load(edgeDir));
        c.w = c.w - c.w;
        store(edgeZDir, c);
        const vec4f v = load(edgeZDir);
        store(edgeZDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(edgeQ), edgeZDir, reinterpret_cast<const float*>(up));

    if (rawEdgeQuat != 0) {
        std::memcpy(out, edgeQ, 16);
        return;
    }

    const float y = edgeZDir[1];
    const float perp = ::vu0::ps2_sqrt(::vu0::ps2_fsub(1.0f, ::vu0::ps2_fmul(y, y)));
    reinterpret_cast<std::uint32_t&>(slopeNormal[0]) = 0u;
    slopeNormal[1] = perp;
    slopeNormal[2] = y;
    reinterpret_cast<std::uint32_t&>(slopeNormal[3]) = 0u;
    std::memcpy(slopePlane, slopeNormal, 16);
    const float slopeDeg = GetPlaneSlopeDegree(slopePlane);
    if (!(slopeDeg < 45.0f)) {
        std::memcpy(out, yawQ, 16);
        return;
    }

    const float t = ::vu0::ps2_div(slopeDeg, 45.0f);
    std::memcpy(blendYawQ, yawQ, 16);
    const float oneMinusT = ::vu0::ps2_fsub(1.0f, t);
    const float dot = dot4(load(edgeQ), load(blendYawQ));
    // The sign BIT decides (an integer bgez on the stored word), so -0.0f flips.
    std::int32_t dotBits;
    std::memcpy(&dotBits, &dot, 4);
    if (dotBits < 0)
        store(blendYawQ, vmulbc_x(load(blendYawQ), qmtc2(-1.0f)));
    const vec4f vf7 = qmtc2(oneMinusT);
    const vec4f vf8 = vsubbc_x(VF00, vf7);
    store(out, vmaddbc_w(vmulabc_x(load(edgeQ), vf7), load(blendYawQ), vf8));
    const vec4f q = load(out);
    store(out, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));
}

}  // namespace manager
