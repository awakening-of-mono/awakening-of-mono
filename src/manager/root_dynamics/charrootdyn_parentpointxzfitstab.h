#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord,
                                                  ::manager::GeometryPointer* a0);  // link_bridges.h

namespace kernel {
inline void DivQuaternion(float* out, const float* a, const float* b);
}  // namespace kernel

namespace manager {

inline void charrootdyn_getForceNoLimitMode(uint32_t* result, uint8_t* charClass);

// Forward declarations (callees verified in-tree)
inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* cc);                    // 0x4025e0e8
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);       // 0x402abc88 (geometry_pointer.h)
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);       // 0x402ac758 (geometry_pointer.h)
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);     // 0x402abfa0 (geometry_pointer.h)
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);         // 0x4026f968 (game_util.h)
void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                            const float* helperParam);  // 0x4025ccf8
void charrootdyn_getGPRelativePositionWithQ(uint8_t* output, int32_t geoPtr, const uint8_t* quatPtr,
                                            const uint8_t* vecPtr);  // 0x4025d7d0 (disasm-true 4-arg)

void charrootdyn_getCompleteFittingYQFromYDir(float* out, const void* in1,
                                              const float* ydir);  // 0x4025ce68
int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t* out, ::manager::GeometryPointer* geomPt,
                                                                 float radiusXY, float radiusZ, uint8_t* collisionDB,
                                                                 uint8_t* srcQuat,
                                                                 uint8_t* dirParams);  // 0x4025d490
int32_t charrootdyn_getCyclicCollisionDetectZY(uint8_t* out_hit, uint8_t* motion_data, uint8_t* quat_ptr, int32_t count,
                                               uint8_t* collDB, float arcRadius);  // (6-arg ray-plane loop)

}  // namespace manager

namespace manager {

// Exact port of charrootdyn_parentpointxzfitstab (RETAIL MANAGER 0x40269500)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40263D40 -- record bits 2/3 force the no-limit mode (bit 3 through the
// +0xC30 plane judge); the parent-relative tail clamps +0x6D4 to 0.01 and keeps +0xB40 with DivQuaternion
// UPGRADED: mods -- charrootdyn_parentpointxzfitstab is hookable
inline void charrootdyn_parentpointxzfitstab(uint8_t* charClass, uint8_t* geomPtrSrc, uint8_t* a2Ptr) {
    AOM_MOD_HOOK(charrootdyn_parentpointxzfitstab, charClass, geomPtrSrc, a2Ptr);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;

    // Low-4GB arena: charrootdyn_getGPRelativePositionWithQ takes the frame's geometry pointer as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(0x130, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_stack);
    std::memset(sp, 0, 0x130);
    std::uint8_t* const sp10 = sp + 0x10;
    std::uint8_t* const sp20 = sp + 0x20;
    std::uint8_t* const sp70 = sp + 0x70;
    std::uint8_t* const sp80 = sp + 0x80;
    float* const rotatedOfs = reinterpret_cast<float*>(sp + 0x90);
    float* const fitRow0 = reinterpret_cast<float*>(sp + 0xa0);
    float* const fitRow1 = reinterpret_cast<float*>(sp + 0xb0);
    float* const fitRow2 = reinterpret_cast<float*>(sp + 0xc0);
    float* const fitRow3 = reinterpret_cast<float*>(sp + 0xd0);
    std::uint8_t* const relativePosition = sp + 0xe0;
    float* const invFitRow0 = reinterpret_cast<float*>(sp + 0xf0);
    float* const invFitRow1 = reinterpret_cast<float*>(sp + 0x100);
    float* const invFitRow2 = reinterpret_cast<float*>(sp + 0x110);
    float* const invFitRow3 = reinterpret_cast<float*>(sp + 0x120);

    uint8_t* const cc = charClass;
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    ::manager::GeometryPointer* const geo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    uint8_t* const mode = sp10;
    ::manager::GeometryPointer* const hitGeo = reinterpret_cast<::manager::GeometryPointer*>(sp20);
    uint8_t* const pos = sp70;
    uint8_t* const parentQ = sp80;
    uint8_t* const rel = reinterpret_cast<uint8_t*>(&ccObj->parentPointXzFitWork.relativeQuat[0]);
    uint8_t* const finder = ccObj->collisionFinder;
    const float slopeLimit = ccObj->fitSlopeLimit;

    uint32_t rec = 0;
    {
        uint8_t* const tagCell = geomPtrSrc + 12;
        const uint32_t tag = *reinterpret_cast<const uint32_t*>(tagCell);
        const uint32_t mask = tag & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t res = mask ? *reinterpret_cast<const uint32_t*>(tagCell - mask) : 0;
        if (res != 0 && res != static_cast<uint32_t>(DldSysUndefSymbol))
            rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->type->recordSize;
    }

    if (rec != 0 && ((*ps2ptr<uint32_t>(rec) >> 2) & 1) != 0)
        charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(mode), cc);
    else
        charrootdyn_getLimitMode(mode, cc);
    std::memcpy(sp, ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr), 16);

    bool fitted = false;
    if (rec != 0) {
        const uint32_t bits = *ps2ptr<uint32_t>(rec);
        if ((bits & 1) != 0) {
            charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(sp, geo, slopeLimit, slopeLimit, finder, sp, mode);
            fitted = true;
        } else if (((bits >> 1) & 1) != 0) {
            charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(sp), GetGeometryPointerSurfacePlane(geo),
                                                     reinterpret_cast<const float*>(sp));
            fitted = true;
        }
    }
    if (fitted) {
        const vec4f q = load(sp);
        store(sp, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));
        SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(sp));
        if (a2Ptr != nullptr)
            charrootdyn_getLocalOffsetFromParentGP(&ccObj->motionInterpRootOfs[0], reinterpret_cast<const float*>(sp),
                                                   ps2ptr<const float>(ccObj->layout.posPtr.addr),
                                                   reinterpret_cast<const float*>(geo));
        return;
    }

    GetGeometryPointerPosition(reinterpret_cast<float*>(pos), geo);
    GetGeometryPointerQuaternion(reinterpret_cast<float*>(parentQ), geo);
    if (a2Ptr != nullptr)
        std::memcpy(ccObj->motionInterpRootOfs, a2Ptr, 16);
    else
        store(sp, quat_mul(load(rel), load(parentQ)));

    {
        float* const cell = xzFitStabScratch();
        cell[0] = ccObj->motionInterpRootOfs[0];
        vec4f r0, r1, r2;
        quat_matrix_rows(load(sp), r0, r1, r2);
        store(rotatedOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(cell)));
        store(pos, vadd_xyz(load(pos), load(rotatedOfs)));
    }

    if (charrootdyn_getCyclicCollisionDetectZY(reinterpret_cast<uint8_t*>(hitGeo), pos, sp, 4, finder,
                                               ccObj->motionInterpRootOfs[2]) == 0)
        return;

    if (rec != 0 && ((*ps2ptr<uint32_t>(rec) >> 3) & 1) != 0) {
        const uint32_t judge = ccObj->parentPlaneDiscontinuousJudgeFunc;
        if (judge != 0 && aomcc_avgNormal_execPlaneJudge(judge, hitGeo) == 0)
            charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(mode), cc);
    }
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(sp), GetGeometryPointerSurfacePlane(hitGeo),
                                             reinterpret_cast<const float*>(sp));
    charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(sp, hitGeo, slopeLimit, slopeLimit, finder, sp, mode);
    {
        const vec4f q = load(sp);
        store(sp, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));
    }
    SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(sp));

    float* const height = &ccObj->motionInterpRootOfs[1];
    const float minHeight = 0.00999999977648258209228515625f;
    *height = (minHeight < *height) ? *height : minHeight;
    float* const offsetCell = ps2ptr<float>(cell::manager::xzFitStabHeightOffset);
    offsetCell[1] = *height;
    charrootdyn_getGPRelativePositionWithQ(relativePosition,
                                           static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(hitGeo)), sp,
                                           reinterpret_cast<const uint8_t*>(offsetCell));

    vec4f r0, r1, r2;
    quat_matrix_rows(load(sp), r0, r1, r2);
    const vec4f t = vmove_w(load(relativePosition), VF00);
    store(fitRow0, r0);
    store(fitRow1, r1);
    store(fitRow2, r2);
    store(fitRow3, t);
    uint8_t* const rootPos = ps2ptr<uint8_t>(ccObj->layout.posPtr.addr);
    if (a2Ptr == nullptr) {
        store(rootPos, mat4_mul_vec4(r0, r1, r2, t, load(ccObj->parentPointXzFitWork.rootLocalPos)));
        return;
    }
    // Rigid inverse: transpose the rotation (pextlw/pextuw/pcpyld/pcpyud), translation -R^T t.
    vec4f nt = vmulbc_xyz_x(t, vec4f{-1.0f, 0.0f, 0.0f, 0.0f});
    nt.w = nt.w - nt.w;
    const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f acc = vmulabc_x(c0, nt);
    acc = vmaddabc_y(acc, c1, nt);
    acc = vmaddabc_z(acc, c2, nt);
    vec4f it = vmaddbc_w(acc, VF00, nt);
    it.w = it.w - it.w;
    it.w = it.w + VF00.w;
    store(invFitRow0, c0);
    store(invFitRow1, c1);
    store(invFitRow2, c2);
    store(invFitRow3, it);
    store(ccObj->parentPointXzFitWork.rootLocalPos, mat4_mul_vec4(c0, c1, c2, it, load(rootPos)));
    ::kernel::DivQuaternion(reinterpret_cast<float*>(rel), reinterpret_cast<const float*>(sp),
                            reinterpret_cast<const float*>(parentQ));
}

}  // namespace manager
