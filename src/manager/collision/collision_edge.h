#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

// Exact port of GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc (RETAIL MANAGER 0x4029E928)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402941A0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc is hookable
inline int32_t GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc(int32_t* outBuf, int32_t objHandle, void* cbRaw) {
    AOM_MOD_HOOK(GetLayoutObjCollisionDBWithTargetAttributeJudgeFunc, outBuf, objHandle, cbRaw);
    typedef int32_t (*JudgeCB)(int32_t attrPtr);
    JudgeCB cb = reinterpret_cast<JudgeCB>(cbRaw);

    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (!layoutClass)
        return 0;
    ::manager::CollisionDbHeader* const collDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
    int32_t collData = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.addr);
    if (!collData)
        return 0;

    int32_t groupCount = collDataObj->groupCount;
    if (groupCount <= 0)
        return 0;

    const ::manager::CollisionDbGroup* const surfGroupBase = collDataObj->groups.get();
    int32_t maskFF = 0x00FFFFFF;

    for (int gi = 0; gi < groupCount; gi++) {
        const ::manager::CollisionDbGroup* const surfGroup = &surfGroupBase[gi];

        // Phase 1: Independent surfaces (bit 31 set)
        int32_t indepCount = surfGroup->surfaceCount;
        for (int si = 0; si < indepCount; si++) {
            int32_t packed = (gi << ::manager::kCollisionSurfGroupShift) | si |
                             static_cast<int32_t>(::manager::kCollisionSurfInGroup);
            outBuf[0] = objHandle;
            outBuf[1] = packed;

            // Resolve attribute for this surface
            ::manager::LayoutClass* lc2 =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
            int32_t boneIdx = (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) &
                              ::manager::kCollisionSurfGroupMask;
            int32_t surfIdx = packed & maskFF;
            ::manager::CollisionDbHeader* cD =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)->header20.get();
            const ::manager::CollisionDbGroup* const sG = &cD->groups.get()[boneIdx];
            uint8_t flag = sG->compact;

            int32_t attr;
            if (flag != 0) {
                // Compressed: halfword attribute from link table
                attr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(sG->surfaces.addr)[surfIdx]
                           .attribute;
            } else {
                // Full: attribute from surface data at offset 0x30
                attr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(sG->surfaces.addr)[surfIdx].attribute;
            }

            // Get attribute pointer and call callback
            int32_t attrBase =
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)
                                         ->header20.get()
                                         ->attributes.addr);
            int32_t attrPtr = attrBase + attr * 16;
            if (cb(attrPtr) != 0)
                return 1;
        }

        // Phase 2: Dependent surfaces (bit 31 clear)
        int32_t depCount = surfGroup->multiDepSurfaceCount;
        for (int si = 0; si < depCount; si++) {
            int32_t packed = (gi << ::manager::kCollisionSurfGroupShift) | si;
            outBuf[0] = objHandle;
            outBuf[1] = packed;

            ::manager::LayoutClass* lc2 =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
            int32_t boneIdx = (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) &
                              ::manager::kCollisionSurfGroupMask;
            int32_t surfIdx = packed & maskFF;
            ::manager::CollisionDbHeader* cD =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)->header20.get();
            const ::manager::CollisionDbGroup* const sG = &cD->groups.get()[boneIdx];
            uint8_t flag = sG->compact;

            int32_t attr;
            if (packed < 0) {
                // Independent path (shouldn't happen here but matches assembly)
                if (flag != 0) {
                    attr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(sG->surfaces.addr)[surfIdx]
                               .attribute;
                } else {
                    attr =
                        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(sG->surfaces.addr)[surfIdx].attribute;
                }
            } else {
                // Dependent path: via vertex mapping
                int32_t vertIdx = sG->multiDepSurfaceSlots.get()[surfIdx];
                attr = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(cD->cornerSurfaces.addr)[vertIdx]
                           .attribute;
            }

            int32_t attrBase =
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)
                                         ->header20.get()
                                         ->attributes.addr);
            int32_t attrPtr = attrBase + attr * 16;
            if (cb(attrPtr) != 0)
                return 1;
        }
    }
    return 0;
}

// 0x402944A0, defined further down this file.
inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj, uint32_t layoutIdx,
                                                         uint32_t surfIdx);

inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionDBSurfBoundary (RETAIL MANAGER 0x4029EDA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40294620 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBSurfBoundary is hookable
inline void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBSurfBoundary, out, collResult);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
    ::manager::LayoutCollisionWork* const collWork =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork);

    if (static_cast<int32_t>(packed) < 0) {
        // 0x400E4688: the callee builds the boundary when its cache byte is still 0.
        const uint8_t* ctr = getLayoutClassCollisionIndepSurfBoundary(lc, groupIdx, surfIdx);
        std::memcpy(out, ctr, 16);
        out[3] = ::vu0::ps2_fmul(out[3], out[3]);  // 0x400E469C mul.s
    } else {
        // Full surface: bounding sphere from collisionPointTriCheck path
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        uint32_t vertSurfIdx =
            static_cast<uint32_t>(collData->groups.get()[groupIdx].multiDepSurfaceSlots.get()[surfIdx]);
        int32_t boundCache = collWork->multiDepSurfaceBoundaries.elements + vertSurfIdx * 0x10;

        if (*::kernel::ps2mem::ps2ptr<int8_t>(static_cast<uint32_t>(collWork->multiDepSurfaceBoundaries.modifiedFlags) +
                                              vertSurfIdx) == 0) {
            // Compute bounding sphere: centroid of 3 verts, radius = max dist from centroid
            alignas(16) int32_t vertPtrs[4] = {};
            collGetVertexPoints3Full(
                vertPtrs, nullptr,
                static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                                 static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
                static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
                static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
                static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
                static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
                static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                                 static_cast<int32_t>(vertSurfIdx) * 0x40));
            const float* v0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0]));
            const float* v1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]));
            const float* v2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]));
            // 0x3EAAAAAA is one ulp below the nearest float to 1/3.
            float third;
            {
                const uint32_t b = 0x3EAAAAAAu;
                std::memcpy(&third, &b, 4);
            }
            using ::vu0::ps2_fadd;
            using ::vu0::ps2_fsub;
            using ::vu0::ps2_fmul;
            const float cx = ps2_fmul(ps2_fadd(ps2_fadd(v0[0], v1[0]), v2[0]), third);
            const float cy = ps2_fmul(ps2_fadd(ps2_fadd(v0[1], v1[1]), v2[1]), third);
            const float cz = ps2_fmul(ps2_fadd(ps2_fadd(v0[2], v1[2]), v2[2]), third);
            const ::vu0::vec4f c = {cx, cy, cz, 0.0f};
            const ::vu0::vec4f e0 = ::vu0::vsub(::vu0::load(v0), c);  // vsub.xyz; vmul.xyz; vaddbc.x.y; vaddbc.x.z
            const ::vu0::vec4f e1 = ::vu0::vsub(::vu0::load(v1), c);
            const ::vu0::vec4f e2 = ::vu0::vsub(::vu0::load(v2), c);
            const float d0 = ::vu0::dot3(e0, e0), d1 = ::vu0::dot3(e1, e1), d2 = ::vu0::dot3(e2, e2);
            float maxD = d0 > d1 ? d0 : d1;  // vmaxbc.x.x
            maxD = maxD > d2 ? maxD : d2;
            float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(boundCache));
            dst[0] = cx;
            dst[1] = cy;
            dst[2] = cz;
            dst[3] = maxD;
            ::manager::EntryModifiedManager(reinterpret_cast<int32_t*>(&collWork->multiDepSurfaceBoundaries),
                                            vertSurfIdx);
        }
        const float* bnd = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(boundCache));
        out[0] = bnd[0];
        out[1] = bnd[1];
        out[2] = bnd[2];
        out[3] = bnd[3];
    }
}

// Exact port of GetCollisionDBPlaneNormalZQuaternion (RETAIL MANAGER 0x4029F1E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40294A58 -- retail layout class collision-data pointer at +0x184
// UPGRADED: mods -- GetCollisionDBPlaneNormalZQuaternion is hookable
inline void GetCollisionDBPlaneNormalZQuaternion(float* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBPlaneNormalZQuaternion, out, collResult);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t packed = static_cast<uint32_t>(collResult[1]);
    const uint32_t surf = packed & ::manager::kCollisionSurfIndexMask;
    const uint32_t grp = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

    alignas(16) int32_t verts[4] = {};
    alignas(16) int32_t vertIdx[8] = {};  // Full stores three 8-byte id pairs here (0x400E17F0 sdl/sdr)
    const uint8_t* center;
    const uint8_t* vert;
    ::manager::ModifiedManager* planeMgr;
    int32_t planeSlot;
    uint32_t planeRec;
    bool buildPlane;

    if (collResult[1] < 0) {
        center = getLayoutClassCollisionIndepSurfBoundary(lc, grp, surf);
        vert = collGetVertexPointComp(lc, static_cast<int32_t>(grp), static_cast<int32_t>(surf));
        planeMgr = &ps2ptr<::manager::CollisionWorkGroup>(
                        static_cast<uint32_t>(ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups))[grp]
                        .surfacePlanes;
        planeRec = surf;
        planeSlot = planeMgr->elements + static_cast<int32_t>(surf) * 0x10;
        buildPlane = *ps2ptr<uint8_t>(static_cast<uint32_t>(planeMgr->modifiedFlags + static_cast<int32_t>(surf))) == 0;
        if (buildPlane)
            collGetVertexPoints3Comp(verts, vertIdx, lc, grp, surf);
    } else {
        ::manager::CollisionDbHeader* const collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        const uint32_t vsi = static_cast<uint32_t>(collData->groups.get()[grp].multiDepSurfaceSlots.get()[surf]);
        const int32_t vsiI = static_cast<int32_t>(vsi);
        ::manager::LayoutCollisionWork* const collWork = ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork);
        ::manager::ModifiedManager* const sphereMgr = &collWork->multiDepSurfaceBoundaries;
        const int32_t sphereSlot = sphereMgr->elements + vsiI * 0x10;
        if (*ps2ptr<uint8_t>(static_cast<uint32_t>(sphereMgr->modifiedFlags + vsiI)) == 0) {
            collGetVertexPoints3Full(
                verts, nullptr, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&collWork->multiDepVertexPoints)),
                collWork->groups, static_cast<int32_t>(lc->nodeMatrices4.addr),
                static_cast<int32_t>(collData->groups.addr), static_cast<int32_t>(collData->vertexGroupLists.addr),
                static_cast<int32_t>(collData->cornerSurfaces.addr) + vsiI * 0x40);
            const vec4f v0 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[0])));
            const vec4f v1 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[1])));
            const vec4f v2 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[2])));
            const uint32_t thirdBits = 0x3EAAAAAAu;  // 0x40294C4C lui/ori
            float third;
            std::memcpy(&third, &thirdBits, 4);
            // 0x400e4c78..0x400e4cb8: vadd.xyz x2, vmulbc.xyz.x, then vsub.xyz / vmul.xyz / vaddbc per vertex.
            const vec4f c = vmulbc_xyz_x(vadd_xyz(vadd_xyz(v0, v1), v2), vec4f{third, 0.0f, 0.0f, 0.0f});
            const float cx = c.x, cy = c.y, cz = c.z;
            const vec4f e0 = vsub(v0, c), e1 = vsub(v1, c), e2 = vsub(v2, c);
            const float d0 = dot3(e0, e0), d1 = dot3(e1, e1), d2 = dot3(e2, e2);
            float m = d0 > d1 ? d0 : d1;
            m = m > d2 ? m : d2;
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(sphereSlot)), vec4f{cx, cy, cz, m});
            EntryModifiedManager(reinterpret_cast<int32_t*>(sphereMgr), vsiI);
        }
        center = ps2ptr<uint8_t>(static_cast<uint32_t>(sphereSlot));
        vert = collGetVertexPosWorld(lc, vsiI);
        planeMgr = &collWork->multiDepSurfacePlanes;
        planeRec = vsi;
        planeSlot = planeMgr->elements + vsiI * 0x10;
        buildPlane = *ps2ptr<uint8_t>(static_cast<uint32_t>(planeMgr->modifiedFlags + vsiI)) == 0;
        if (buildPlane) {
            ::manager::CollisionDbHeader* const collData2 =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            collGetVertexPoints3Full(
                verts, vertIdx, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&collWork->multiDepVertexPoints)),
                collWork->groups, static_cast<int32_t>(lc->nodeMatrices4.addr),
                static_cast<int32_t>(collData2->groups.addr), static_cast<int32_t>(collData2->vertexGroupLists.addr),
                static_cast<int32_t>(collData2->cornerSurfaces.addr) + vsiI * 0x40);
        }
    }

    if (buildPlane) {
        const vec4f a = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[0])));
        const vec4f b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[1])));
        const vec4f c = load(ps2ptr<uint8_t>(static_cast<uint32_t>(verts[2])));
        // VU0-rounded lane by lane, as every other writer of this plane cache (vopmula at 0x400e4b64 / 0x400e4d74).
        const vec4f e1 = {ps2_fsub(a.x, b.x), ps2_fsub(a.y, b.y), ps2_fsub(a.z, b.z), 0.0f};
        const vec4f e2 = {ps2_fsub(b.x, c.x), ps2_fsub(b.y, c.y), ps2_fsub(b.z, c.z), 0.0f};
        vec4f n = {ps2_fsub(ps2_fmul(e1.y, e2.z), ps2_fmul(e2.y, e1.z)),
                   ps2_fsub(ps2_fmul(e1.z, e2.x), ps2_fmul(e2.z, e1.x)),
                   ps2_fsub(ps2_fmul(e1.x, e2.y), ps2_fmul(e2.x, e1.y)), 0.0f};
        const float q = vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, n.x), ps2_fmul(n.y, n.y)), ps2_fmul(n.z, n.z)));
        n.x = ps2_fmul(n.x, q);
        n.y = ps2_fmul(n.y, q);
        n.z = ps2_fmul(n.z, q);
        // VU0-rounded, the sum GetPointDistanceFromPlane (0x402AE0A0) forms (0x400e4ba4..).
        const float d = ps2_fadd(ps2_fadd(ps2_fmul(n.x, a.x), ps2_fmul(n.y, a.y)), ps2_fmul(n.z, a.z));
        n.w = ps2_fsub(0.0f, d);
        store(ps2ptr<uint8_t>(static_cast<uint32_t>(planeSlot)), n);
        EntryModifiedManager(reinterpret_cast<int32_t*>(planeMgr), static_cast<int32_t>(planeRec));
    }

    const float* plane = reinterpret_cast<const float*>(ps2ptr<uint8_t>(static_cast<uint32_t>(planeSlot)));
    alignas(16) float dir[4];
    {
        vec4f d = load(center);
        const vec4f v = load(vert);
        d.x -= v.x;
        d.y -= v.y;
        d.z -= v.z;
        store(dir, d);
    }
    ::manager::GetPlaneFittingVector(dir, plane, dir);
    {
        vec4f d = load(dir);
        const float q = vrsqrt(1.0f, (d.x * d.x + d.y * d.y) + d.z * d.z);
        d.x *= q;
        d.y *= q;
        d.z *= q;
        store(dir, d);
    }
    ::kernel::GetQuaternionByAxisDirZY(out, plane, dir);
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionEdgeHangQuaternion (RETAIL MANAGER 0x4029F5E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40294E60 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionEdgeHangQuaternion is hookable
inline void GetCollisionEdgeHangQuaternion(float* out, const int32_t* edgeInfo, int32_t flipSide) {
    AOM_MOD_HOOK(GetCollisionEdgeHangQuaternion, out, edgeInfo, flipSide);
    uint32_t packed = static_cast<uint32_t>(edgeInfo[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    int32_t edgeIdx = edgeInfo[2];
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])));

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        int32_t vertSurfIdx = collData->groups.get()[groupIdx].multiDepSurfaceSlots.get()[surfIdx];
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }

    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    const ::vu0::vec4f edge =
        ::vu0::vsub(::vu0::load(::kernel::ps2mem::ps2ptr<const float>(
                        static_cast<std::uint32_t>(vertPtrs[kEdgeNextVertex[edgeIdx]]))),
                    ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[edgeIdx]))));
    ::vu0::vec4f perp = ::vu0::cross3(edge, ::vu0::load(::YUnitVector));
    if (flipSide != 0)
        perp = {ps2_fmul(perp.x, -1.0f), ps2_fmul(perp.y, -1.0f), ps2_fmul(perp.z, -1.0f), perp.w};
    const float q = ::vu0::vrsqrt(
        1.0f, ps2_fadd(ps2_fadd(ps2_fmul(1.0f, ps2_fmul(perp.x, perp.x)), ps2_fmul(1.0f, ps2_fmul(perp.y, perp.y))),
                       ps2_fmul(1.0f, ps2_fmul(perp.z, perp.z))));
    alignas(16) float dir[4] = {ps2_fmul(perp.x, q), ps2_fmul(perp.y, q), ps2_fmul(perp.z, q), perp.w};
    ::kernel::GetYRotQuaternionFromDir(out, dir);
}

// GetCollisionEdgePointerGlobalVerticalPlane (0x40295038) and
// GetCollisionEdgePointerHVPlane (0x40295530) are in this TU already.

// Exact port of GetCollisionEdgePointerOtherSideDBData (RETAIL MANAGER 0x402A0118)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40295990 -- a miss leaves out untouched (preview copied a null
// record into it); layout class collision data at +0x184
// UPGRADED: mods -- GetCollisionEdgePointerOtherSideDBData is hookable
inline bool GetCollisionEdgePointerOtherSideDBData(int32_t* out, const int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgePointerOtherSideDBData, out, edgeInfo);
    int32_t objHandle = edgeInfo[0];
    uint32_t packed = static_cast<uint32_t>(edgeInfo[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    int32_t edgeIdx = edgeInfo[2];
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    const ::manager::CollisionDbGroup* const group =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
             ->header20.get()
             ->groups.get()[groupIdx];
    int8_t isCompact = static_cast<int8_t>(group->compact);

    bool found = false;
    if (isCompact == 0) {
        const ::manager::CollisionDbEdge* edgeBase;
        if (static_cast<int32_t>(packed) < 0) {
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].edges;
        } else {
            ::manager::CollisionDbHeader* collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                           collData->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                           .edges;
        }
        const ::manager::CollisionDbEdge* edgePtr = edgeBase + edgeIdx;
        uint32_t nextIdx = edgePtr->nextSurface;
        if (nextIdx != 0xFFFFFFFF) {
            out[0] = objHandle;
            int32_t nextGroup = edgePtr->nextGroup;
            uint32_t newPacked = (nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx;
            if (nextGroup < 0)
                newPacked |= ::manager::kCollisionSurfInGroup;
            out[1] = static_cast<int32_t>(newPacked);
            found = true;
        }
    } else {
        const uint16_t* edgeData =
            &::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx]
                 .edges[edgeIdx * 2];
        if ((edgeData[0] & 0x8000) == 0) {
            out[0] = objHandle;
            out[1] = static_cast<int32_t>(edgeData[1] | ::manager::kCollisionSurfInGroup);
            found = true;
        }
    }
    return found;
}

// Exact port of GetCollisionDBEdgeInfoNext3 (RETAIL MANAGER 0x402A0318)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40295BA0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBEdgeInfoNext3 is hookable
inline int32_t GetCollisionDBEdgeInfoNext3(int32_t* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBEdgeInfoNext3, out, collResult);
    int32_t objHandle = collResult[0];
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    const ::manager::CollisionDbGroup* const group =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
             ->header20.get()
             ->groups.get()[groupIdx];
    int8_t isCompact = static_cast<int8_t>(group->compact);

    int32_t count = 0;
    if (isCompact == 0) {
        // Non-compact surface
        const ::manager::CollisionDbEdge* edgeBase;
        if (static_cast<int32_t>(packed) < 0) {
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].edges;
        } else {
            ::manager::CollisionDbHeader* collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                           collData->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                           .edges;
        }
        const ::manager::CollisionDbEdge* edgePtr = edgeBase;
        for (int i = 0; i < 3; i++) {
            if (edgePtr->edgeId == 0) {
                // No direct link — follow redirect
                uint32_t nextIdx = edgePtr->nextSurface;
                if (nextIdx != 0xFFFFFFFF) {
                    int32_t nextGroup = edgePtr->nextGroup;
                    uint32_t newPacked;
                    if (nextGroup < 0) {
                        newPacked = (nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx |
                                    ::manager::kCollisionSurfInGroup;
                    } else {
                        newPacked = (nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx;
                    }
                    // Resolve the redirected surface's edges
                    uint32_t rGroupIdx =
                        (newPacked >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
                    ::manager::LayoutClass* rlc =
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
                    ::manager::CollisionDbHeader* rCollData =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(rlc->collisionData.addr)
                            ->header20.get();
                    const ::manager::CollisionDbEdge* rEdgeBase;
                    if (static_cast<int32_t>(newPacked) < 0) {
                        rEdgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(
                                        rCollData->groups.get()[rGroupIdx]
                                            .surfaces.addr)[newPacked & ::manager::kCollisionSurfIndexMask]
                                        .edges;
                    } else {
                        rEdgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                                        rCollData->cornerSurfaces
                                            .addr)[rCollData->groups.get()[rGroupIdx].multiDepSurfaceSlots.get()
                                                       [newPacked & ::manager::kCollisionSurfIndexMask]]
                                        .edges;
                    }
                    const ::manager::CollisionDbEdge* rEdgePtr = rEdgeBase;
                    for (int j = 0; j < 3; j++) {
                        if (rEdgePtr[j].edgeId != 0) {
                            out[0] = objHandle;
                            out[1] = static_cast<int32_t>(newPacked);
                            out[2] = j;
                            out[3] = rEdgePtr[j].edgeId;
                            out += 4;
                            count++;
                        }
                    }
                }
            } else {
                out[0] = objHandle;
                out[1] = static_cast<int32_t>(packed);
                out[2] = i;
                out[3] = edgePtr->edgeId;
                out += 4;
                count++;
            }
            ++edgePtr;
        }
    } else {
        // Compact surface
        const uint16_t* edgeData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].edges;
        for (int i = 0; i < 3; i++) {
            uint16_t edgeVal = edgeData[i * 2];
            if ((edgeVal & 0x7FFF) == 0) {
                if ((edgeVal & 0x8000) == 0) {
                    // The redirect packs nextSurf | 0x80000000, so its group bits are always 0 (retail 0x402A0464).
                    uint16_t nextSurf = edgeData[i * 2 + 1];
                    ::manager::LayoutClass* rlc =
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
                    const uint16_t* rEdge =
                        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(
                            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(rlc->collisionData.addr)
                                ->header20.get()
                                ->groups.get()
                                ->surfaces.addr)[nextSurf]
                            .edges;
                    for (int j = 0; j < 3; j++) {
                        if ((rEdge[j * 2] & 0x7FFF) != 0) {
                            out[0] = objHandle;
                            out[1] = static_cast<int32_t>(nextSurf | ::manager::kCollisionSurfInGroup);
                            out[2] = j;
                            out[3] = rEdge[j * 2] & 0x7FFF;
                            out += 4;
                            count++;
                        }
                    }
                }
            } else {
                out[0] = objHandle;
                out[1] = static_cast<int32_t>(packed);
                out[2] = i;
                out[3] = edgeVal & 0x7FFF;
                out += 4;
                count++;
            }
        }
    }
    return count;
}

// Exact port of GetCollisionDBNext3 (RETAIL MANAGER 0x402A0770)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40295FF8 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBNext3 is hookable
inline int32_t GetCollisionDBNext3(int32_t* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBNext3, out, collResult);
    int32_t objHandle = collResult[0];
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    const ::manager::CollisionDbGroup* const group =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
             ->header20.get()
             ->groups.get()[groupIdx];
    int8_t isCompact = static_cast<int8_t>(group->compact);

    int32_t count = 0;
    if (isCompact == 0) {
        // Non-compact: edge links are 3 pairs of [nextIdx, nextGroup] at surfBase
        const ::manager::CollisionDbEdge* edgeBase;
        if (static_cast<int32_t>(packed) < 0) {
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].edges;
        } else {
            ::manager::CollisionDbHeader* collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                           collData->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                           .edges;
        }
        const ::manager::CollisionDbEdge* edgePtr = edgeBase;
        for (int i = 0; i < 3; i++) {
            if (edgePtr->edgeId == 0) {
                // No direct link: check redirect
                uint32_t nextIdx = edgePtr->nextSurface;
                if (nextIdx != 0xFFFFFFFF) {
                    out[0] = objHandle;
                    int32_t nextGroup = edgePtr->nextGroup;
                    if (nextGroup < 0) {
                        out[1] = static_cast<int32_t>((nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx |
                                                      ::manager::kCollisionSurfInGroup);
                    } else {
                        out[1] = static_cast<int32_t>((nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx);
                    }
                    out += 2;
                    count++;
                }
            }
            ++edgePtr;
        }
    } else {
        // Compact: uint16 edge data
        const uint16_t* edgeData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].edges;
        for (int i = 0; i < 3; i++) {
            if ((edgeData[i * 2] & 0x7FFF) == 0 && (edgeData[i * 2] & 0x8000) == 0) {
                out[0] = objHandle;
                out[1] = static_cast<int32_t>(edgeData[i * 2 + 1] | ::manager::kCollisionSurfInGroup);
                out += 2;
                count++;
            }
        }
    }
    return count;
}

// Exact port of GetCollisionDBNext3Direct (RETAIL MANAGER 0x402A09C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40296248 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBNext3Direct is hookable
inline int32_t GetCollisionDBNext3Direct(int32_t* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionDBNext3Direct, out, collResult);
    int32_t objHandle = collResult[0];
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    const ::manager::CollisionDbGroup* const group =
        &::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)
             ->header20.get()
             ->groups.get()[groupIdx];
    int8_t isCompact = static_cast<int8_t>(group->compact);

    bool found = false;
    if (isCompact == 0) {
        const ::manager::CollisionDbEdge* edgeBase;
        if (static_cast<int32_t>(packed) < 0) {
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(group->surfaces.addr)[surfIdx].edges;
        } else {
            ::manager::CollisionDbHeader* collData =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(
                           collData->cornerSurfaces.addr)[group->multiDepSurfaceSlots.get()[surfIdx]]
                           .edges;
        }
        for (int i = 0; i < 3; i++) {
            const ::manager::CollisionDbEdge* edgePtr = edgeBase + i;
            uint32_t nextIdx = edgePtr->nextSurface;
            if (nextIdx != 0xFFFFFFFF) {
                out[i * 2] = objHandle;
                int32_t nextGroup = edgePtr->nextGroup;
                if (nextGroup < 0) {
                    out[i * 2 + 1] = static_cast<int32_t>((nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx |
                                                          ::manager::kCollisionSurfInGroup);
                } else {
                    out[i * 2 + 1] = static_cast<int32_t>((nextGroup << ::manager::kCollisionSurfGroupShift) | nextIdx);
                }
                found = true;
            } else {
                out[i * 2] = 0;
            }
        }
    } else {
        const uint16_t* edgeData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(group->surfaces.addr)[surfIdx].edges;
        for (int i = 0; i < 3; i++) {
            if ((edgeData[i * 2] & 0x8000) == 0) {
                out[i * 2] = objHandle;
                out[i * 2 + 1] = static_cast<int32_t>(edgeData[i * 2 + 1] | ::manager::kCollisionSurfInGroup);
                found = true;
            } else {
                out[i * 2] = 0;
            }
        }
    }
    return found;
}

// Exact port of GetCollisionDBEdgeInfo (RETAIL MANAGER 0x402A0C08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40296490 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBEdgeInfo is hookable
inline void GetCollisionDBEdgeInfo(int32_t* out, int32_t collResult) {
    AOM_MOD_HOOK(GetCollisionDBEdgeInfo, out, collResult);
    int32_t* cr = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collResult));
    int32_t handle = cr[0];
    int32_t packed = cr[1];
    int32_t boneIdx =
        (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    int32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;

    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));
    ::manager::CollisionDbHeader* collData =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* surfGroups = collData->groups.get();
    const ::manager::CollisionDbGroup* surfGroup = &surfGroups[boneIdx];
    uint8_t flag = surfGroup->compact;

    if (flag != 0) {
        // Compressed: halfword edge links at surfGroup + 0x14
        const uint16_t* linkEntry =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCompactSurface>(surfGroup->surfaces.addr)[surfIdx].edges;
        for (int i = 0; i < 3; i++) {
            out[i * 4 + 0] = handle;
            out[i * 4 + 1] = packed;
            out[i * 4 + 2] = i;
            uint16_t edgeVal = *linkEntry;
            out[i * 4 + 3] = edgeVal & 0x7FFF;
            linkEntry += 2;
        }
    } else {
        // Uncompressed: navigate collision data for edge pointers
        layoutClass = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));
        collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
        const ::manager::CollisionDbEdge* edgeBase;
        if (packed < 0) {
            // Independent surface — stride 0x34 per surface
            surfGroups = collData->groups.get();
            surfGroup = &surfGroups[boneIdx];
            edgeBase = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbSurface>(surfGroup->surfaces.addr)[surfIdx].edges;
        } else {
            // Dependent surface — via vertex mapping
            surfGroups = collData->groups.get();
            surfGroup = &surfGroups[boneIdx];
            int32_t vertIdx = surfGroup->multiDepSurfaceSlots.get()[surfIdx];
            edgeBase =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbCornerSurface>(collData->cornerSurfaces.addr)[vertIdx]
                    .edges;
        }
        for (int i = 0; i < 3; i++) {
            out[i * 4 + 0] = handle;
            out[i * 4 + 1] = packed;
            out[i * 4 + 2] = i;
            out[i * 4 + 3] = edgeBase->edgeId;
            ++edgeBase;
        }
    }
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetGeometryPointerWithCollisionDBDataGlobalPoint (RETAIL MANAGER 0x402A0DF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40296678 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetGeometryPointerWithCollisionDBDataGlobalPoint is hookable
inline void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const int32_t* collResult,
                                                             const float* targetPoint) {
    AOM_MOD_HOOK(GetGeometryPointerWithCollisionDBDataGlobalPoint, out, collResult, targetPoint);
    uint32_t packed = static_cast<uint32_t>(collResult[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        int32_t vertSurfIdx = collData->groups.get()[groupIdx].multiDepSurfaceSlots.get()[surfIdx];
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    const ::vu0::vec4f v0 = ::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[0])));
    const ::vu0::vec4f e1 =
        ::vu0::vsub(::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[1]))), v0);
    const ::vu0::vec4f e2 =
        ::vu0::vsub(::vu0::load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[2]))), v0);
    const ::vu0::vec4f p = ::vu0::vsub(::vu0::load(targetPoint), v0);
    const ::vu0::vec4f n = ::vu0::cross3(e1, e2);
    // vaddabc.x.x ACC,vf0 / vmaddabc.x.y / vmaddbc.x.z with vf10.x = 1 (0x400e67cc..0x400e67dc).
    ::vu0::vec4f m = ::vu0::vmul(::vu0::cross3(n, e2), p);
    const float sNum = ps2_fadd(ps2_fadd(ps2_fadd(0.0f, m.x), ps2_fmul(1.0f, m.y)), ps2_fmul(1.0f, m.z));
    m = ::vu0::vmul(::vu0::cross3(n, e2), e1);
    const float sDen = ps2_fadd(ps2_fadd(ps2_fadd(0.0f, m.x), ps2_fmul(1.0f, m.y)), ps2_fmul(1.0f, m.z));
    const float s = ::vu0::ps2_div(sNum, sDen);
    m = ::vu0::vmul(::vu0::cross3(n, e1), p);
    const float tNum = ps2_fadd(ps2_fadd(ps2_fadd(0.0f, m.x), ps2_fmul(1.0f, m.y)), ps2_fmul(1.0f, m.z));
    m = ::vu0::vmul(::vu0::cross3(n, e1), e2);
    const float tDen = ps2_fadd(ps2_fadd(ps2_fadd(0.0f, m.x), ps2_fmul(1.0f, m.y)), ps2_fmul(1.0f, m.z));
    const float t = ::vu0::ps2_div(tNum, tDen);

    out->s = s;
    out->t = t;
    out->object = collResult[0];
    out->parentNodeId = collResult[1];

    if (static_cast<int32_t>(packed) < 0) {
        ::manager::LayoutClass* const lc2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
        out->state = 2;
        const ::kernel::Mat4* const invMatBase = &lc2->nodeMatrices10.get()[groupIdx & 0x7F];
        const ::vu0::vec4f local = ::vu0::mat4_mul_vec4(::vu0::load(invMatBase->m[0]), ::vu0::load(invMatBase->m[1]),
                                                        ::vu0::load(invMatBase->m[2]), ::vu0::load(invMatBase->m[3]),
                                                        ::vu0::load(targetPoint));
        // vmul.xyz: the w lane keeps the transformed w (0x400e68f4).
        const ::vu0::vec4f scale = ::vu0::load(lc2->invScale);
        ::vu0::store(out->position,
                     {ps2_fmul(local.x, scale.x), ps2_fmul(local.y, scale.y), ps2_fmul(local.z, scale.z), local.w});
    } else {
        out->state = 3;  // type = full surface
    }
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetGeometryPointerWithCollisionEdgeGlobalPoint (RETAIL MANAGER 0x402A10B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40296940 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetGeometryPointerWithCollisionEdgeGlobalPoint is hookable
inline void GetGeometryPointerWithCollisionEdgeGlobalPoint(::manager::GeometryPointer* out, const int32_t* edgeInfo,
                                                           const float* targetPoint, int32_t param4) {
    AOM_MOD_HOOK(GetGeometryPointerWithCollisionEdgeGlobalPoint, out, edgeInfo, targetPoint, param4);
    uint32_t packed = static_cast<uint32_t>(edgeInfo[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    int32_t edgeIdx = edgeInfo[2];
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])));

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        int32_t vertSurfIdx = collData->groups.get()[groupIdx].multiDepSurfaceSlots.get()[surfIdx];
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }

    const float* vStart = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[edgeIdx]));
    const float* vEnd =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vertPtrs[kEdgeNextVertex[edgeIdx]]));

    // Edge vector
    float dx = vStart[0] - vEnd[0];
    float dy = vStart[1] - vEnd[1];
    float dz = vStart[2] - vEnd[2];

    // Find dominant axis and compute parametric t along edge
    float adx = dx < 0.0f ? -dx : dx;
    float ady = dy < 0.0f ? -dy : dy;
    float adz = dz < 0.0f ? -dz : dz;

    float t;
    if (ady < adx) {
        // X or Z dominant
        if (adz < adx) {
            t = ::vu0::ps2_div((targetPoint[0] - vEnd[0]), dx);  // X dominant
        } else {
            t = ::vu0::ps2_div((targetPoint[2] - vEnd[2]), dz);  // Z dominant
        }
    } else {
        // Y or Z dominant
        if (adx < ady && adz < ady) {
            t = ::vu0::ps2_div((targetPoint[1] - vEnd[1]), dy);  // Y dominant
        } else {
            t = ::vu0::ps2_div((targetPoint[2] - vEnd[2]), dz);  // Z dominant
        }
    }

    out->edge[0] = edgeInfo[0];
    out->edge[1] = edgeInfo[1];
    out->edge[2] = edgeInfo[2];
    out->t = t;
    out->otherSide = param4;
    out->state = 4;  // type = edge
}

// Exact port of getLayoutClassCollisionIndepSurfBoundary (RETAIL MANAGER 0x4029EC28)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402944A0 -- the collision link is at +0x184 and the layout scale at +0x9c
// UPGRADED: mods -- getLayoutClassCollisionIndepSurfBoundary is hookable
inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj,  // a0
                                                         uint32_t layoutIdx,                 // a1
                                                         uint32_t surfIdx                    // a2
) {
    AOM_MOD_HOOK(getLayoutClassCollisionIndepSurfBoundary, layoutObj, layoutIdx, surfIdx);
    using namespace vu0;

    // Calculate layout data pointer (lines 0x402944b4-0x402944dc)
    ::manager::LayoutCollisionWork* const layoutData =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutObj->collisionWork);
    ::manager::CollisionWorkGroup* const layoutItem =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(layoutData->groups)) + layoutIdx;

    // Calculate surface offset and context pointer
    ::manager::ModifiedManager* const surfContext = &layoutItem->surfaceBoundaries;  // t2 = a0 + 72

    // Calculate surface index offset
    uint32_t surfOffset16 = surfIdx << 4;

    // Check flag in bitmap (lines 0x402944e0-0x402944f8)
    uint8_t* bitmapPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(surfContext->modifiedFlags));
    uint8_t* flagByte = bitmapPtr + surfIdx;

    // Get output array base
    uint8_t* outputBase = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(surfContext->elements));
    uint8_t* outputPtr = outputBase + surfOffset16;

    // Early exit if already processed
    if (*flagByte != 0) {
        return outputPtr;
    }

    // Get collision data (lines 0x402944fc-0x40294510)
    ::manager::CollisionDbHeader* collisionBase =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutObj->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* const collisionSurf = &collisionBase->groups.get()[layoutIdx];

    // Check if surface has extended data (line 0x4029450c)
    uint8_t hasExtData = collisionSurf->shortVertices;

    vec4f boundaryVec;

    if (hasExtData != 0) {
        // Path 1: Load fixed-point data and convert to float (lines 0x40294518-0x40294590)

        const ::manager::CollisionDbSurfaceBound* const extData =
            ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbSurfaceBound>(collisionSurf->surfaceBounds.addr) +
            surfIdx;

        // Load 4x int16 values (lines 0x40294524-0x40294548)
        int16_t x_fixed = extData->x;
        int16_t y_fixed = extData->y;
        int16_t z_fixed = extData->z;
        uint16_t w_fixed = extData->radius;

        // Store to stack as vec4i (with w shifted right by 1)
        int32_t w_shifted = static_cast<int32_t>(w_fixed) >> 1;

        // vitof15 vf29,vf30 — convert from 16.15 fixed-point to float
        // This divides by 32768.0 (2^15)
        vec4f vf29;
        vf29.x = static_cast<float>(x_fixed) / 32768.0f;
        vf29.y = static_cast<float>(y_fixed) / 32768.0f;
        vf29.z = static_cast<float>(z_fixed) / 32768.0f;
        vf29.w = static_cast<float>(w_shifted) / 32768.0f;

        // Load scale vector from collision surface data (lines 0x4029456c-0x40294574)
        uint8_t* scaleVecPtr =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(collisionSurf->compressInfo.addr));
        vec4f vf30_scale = load(scaleVecPtr + 0x10);

        // vmul vf31,vf29,vf30 — scale the converted values
        vec4f vf31 = vmul(vf29, vf30_scale);

        // Load base offset
        vec4f vf30_base = load(scaleVecPtr);

        boundaryVec = vadd_xyz(vf31, vf30_base);
        // boundaryVec.w deliberately untouched: it is vf31.w, the scaled radius.

    } else {
        // Path 2: Load float data directly (lines 0x40294598-0x402945a0)
        uint8_t* floatDataBase =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(collisionSurf->surfaceBounds.addr));
        uint8_t* floatData = floatDataBase + surfOffset16;
        boundaryVec = load(floatData);
    }

    // Apply layout transformation matrix (lines 0x402945a4-0x402945f8)

    // Get transformation matrix pointer (layout index * 64)
    uint8_t* transformBase =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutObj->nodeMatrices4.addr));
    uint32_t transformOffset = layoutIdx << 6;
    uint8_t* transformMatrix = transformBase + transformOffset;

    float layoutScale = layoutObj->scale[3];
    const float scaledRadius = ps2_fmul(boundaryVec.w, layoutScale);

    // 402945c8/cc  sq v1,16(sp) ; swc1 f2,28(sp) -- the transform input is the quad with its
    //              w REPLACED by 1.0f (f2 = 0x3F800000 from 402945bc/c0), read back by the
    //              `lqc2 vf8,0(t3)` at 0x402945D0 where t3 = sp+16.
    boundaryVec.w = 1.0f;

    // Load matrix rows (lines 0x402945d4-0x402945e0)
    vec4f row0 = load(transformMatrix + 0x00);
    vec4f row1 = load(transformMatrix + 0x10);
    vec4f row2 = load(transformMatrix + 0x20);
    vec4f row3 = load(transformMatrix + 0x30);

    vec4f resultVec = mat4_mul_vec4(row0, row1, row2, row3, boundaryVec);

    // Store result to output array (line 0x402945f4)
    store(outputPtr, resultVec);

    reinterpret_cast<float*>(outputPtr)[3] = scaledRadius;

    EntryModifiedManager(reinterpret_cast<int32_t*>(surfContext), static_cast<int32_t>(surfIdx));  // 0x402945fc jal

    return outputPtr;
}

}  // namespace manager

#include "../collision/clip_finder.h"
#include "../geometry/geometry_pointer.h"

#include "clip_finder.h"
#include "collision_db.h"
// === end transitional wrapper ===
