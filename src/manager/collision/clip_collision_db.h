#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"

namespace manager {

void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);  // 0x40290300
void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                              int t3);                                        // 0x40291798
void GetCollisionDBSurfBoundary(float* out, const std::int32_t* collResult);  // 0x40294620

inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130

namespace coll_clipdb_detail {
// getCollisionTriangleBoundingSphere (0x402A3BF8): transformCollisionPoint's
//   single-surface path when useCurrent!=0.
}  // namespace coll_clipdb_detail

// Exact port of ClipCollisionDB (RETAIL MANAGER 0x402A13D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40296C58 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- ClipCollisionDB is hookable
inline std::int32_t ClipCollisionDB(std::uint8_t* outResult, const float* pointA, const float* pointB,
                                    std::int32_t* surfaceRef) {
    AOM_MOD_HOOK(ClipCollisionDB, outResult, pointA, pointB, surfaceRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) std::int32_t vertexPoints0[3] = {};
    alignas(16) std::int32_t vertexAlt0[3] = {};
    alignas(16) float hitPoint[4] = {};
    alignas(16) float surfBoundary[4] = {};
    alignas(16) std::int32_t vertexPoints20[3] = {};
    alignas(16) std::int32_t vertexAlt20[6] = {};
    alignas(16) std::int32_t vertexPoints80[3] = {};
    alignas(16) float hitST[2] = {};

    const std::int32_t* const s4 = surfaceRef;                                                      // a3
    ::manager::CollisionPoint* const s5 = reinterpret_cast<::manager::CollisionPoint*>(outResult);  // a0
    const float* const s6 = pointA;                                                                 // a1
    const float* const s7 = pointB;                                                                 // a2

    // descriptor word fields (0x400e6c9c): a3w=*(s4+4), a0w=*(s4+0).
    const std::int32_t packedId = s4[1];
    const std::int32_t objHandle = s4[0];
    ::manager::LayoutClass* const t3lc =
        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // jal 0x26f1a0
    std::int32_t surfIndex = packedId & ::manager::kCollisionSurfIndexMask;
    std::int32_t groupIndex = (packedId >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;

    std::int32_t s0plane = 0;

    // ----- build the surface plane -------------------------------------------
    if (packedId < 0) {
        // COMP path (0x400e6cc4): *(t3+0x174)+0x24 group table, +s1*0x60, +0x30.
        ::manager::ModifiedManager* const s2g = &ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(
            ps2ptr<::manager::LayoutCollisionWork>(t3lc->collisionWork)->groups))[groupIndex]
                                                     .surfacePlanes;
        const std::int32_t flagBase = s2g->modifiedFlags + surfIndex;
        s0plane = s2g->elements + (surfIndex << 4);
        if (*ps2ptr<std::uint8_t>(static_cast<uint32_t>(flagBase)) == 0) {
            collGetVertexPoints3Comp(vertexPoints0, vertexAlt0, t3lc, static_cast<unsigned int>(groupIndex),
                                     static_cast<unsigned int>(surfIndex));
            // normalize((P0-P1) x (P1-P2)) -> plane.xyz ; plane.w = -dot(plane.xyz,P0). Every lane op is
            // VU0-rounded; repeated in each arm.
            const vec4f p0 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints0[0])));
            const vec4f p1 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints0[1])));
            const vec4f p2 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints0[2])));
            const vec4f eA = {ps2_fsub(p0.x, p1.x), ps2_fsub(p0.y, p1.y), ps2_fsub(p0.z, p1.z), 0.0f};
            const vec4f eB = {ps2_fsub(p1.x, p2.x), ps2_fsub(p1.y, p2.y), ps2_fsub(p1.z, p2.z), 0.0f};
            vec4f n = {ps2_fsub(ps2_fmul(eA.y, eB.z), ps2_fmul(eB.y, eA.z)),  // vopmula ACC,eA,eB
                       ps2_fsub(ps2_fmul(eA.z, eB.x), ps2_fmul(eB.z, eA.x)),  // vopmsub vf31,eB,eA
                       ps2_fsub(ps2_fmul(eA.x, eB.y), ps2_fmul(eB.x, eA.y)), 0.0f};
            const float q =
                vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, n.x), ps2_fmul(n.y, n.y)), ps2_fmul(n.z, n.z)));
            n = {ps2_fmul(n.x, q), ps2_fmul(n.y, q), ps2_fmul(n.z, q), 0.0f};  // vmulq.xyz
            n.w = ps2_fsub(0.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, p0.x), ps2_fmul(n.y, p0.y)), ps2_fmul(n.z, p0.z)));
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(s0plane)), n);
            EntryModifiedManager(reinterpret_cast<std::int32_t*>(s2g), surfIndex);  // jal 0x402C1130
        }
        // (flag!=0 -> skip rebuild, plane already current; fall to ray-plane test)
    } else {
        // FULL path (0x400e6da8).
        ::manager::CollisionDbHeader* const t2c =
            ps2ptr<::manager::LayoutCollisionData>(t3lc->collisionData.addr)->header20.get();
        ::manager::LayoutCollisionWork* const a1grp = ps2ptr<::manager::LayoutCollisionWork>(t3lc->collisionWork);
        const ::manager::CollisionDbGroup* const v0row = &t2c->groups.get()[groupIndex];
        ::manager::ModifiedManager* const s2g = &a1grp->multiDepSurfacePlanes;
        groupIndex = v0row->multiDepSurfaceSlots.get()[surfIndex];  // s1 = *(surfPtr)
        const std::int32_t flagBase = s2g->modifiedFlags + groupIndex;
        s0plane = s2g->elements + (groupIndex << 4);
        if (*ps2ptr<std::uint8_t>(static_cast<uint32_t>(flagBase)) == 0) {
            // 8-GPR skeleton getter operands (0x400e6df8..6e24):
            collGetVertexPoints3Full(
                vertexPoints20, vertexAlt20,
                static_cast<std::int32_t>(t3lc->collisionWork) +
                    static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                a1grp->groups, static_cast<std::int32_t>(t3lc->nodeMatrices4.addr),
                static_cast<std::int32_t>(t2c->groups.addr),  // t1: 0x400e6dc8
                static_cast<std::int32_t>(t2c->vertexGroupLists.addr),
                static_cast<std::int32_t>(t2c->cornerSurfaces.addr) + (groupIndex << 6));
            // normalize((P0-P1) x (P1-P2)) -> plane.xyz ; plane.w = -dot(plane.xyz,P0). Every lane op is
            // VU0-rounded; repeated in each arm.
            const vec4f p0 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints20[0])));
            const vec4f p1 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints20[1])));
            const vec4f p2 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vertexPoints20[2])));
            const vec4f eA = {ps2_fsub(p0.x, p1.x), ps2_fsub(p0.y, p1.y), ps2_fsub(p0.z, p1.z), 0.0f};
            const vec4f eB = {ps2_fsub(p1.x, p2.x), ps2_fsub(p1.y, p2.y), ps2_fsub(p1.z, p2.z), 0.0f};
            vec4f n = {ps2_fsub(ps2_fmul(eA.y, eB.z), ps2_fmul(eB.y, eA.z)),  // vopmula ACC,eA,eB
                       ps2_fsub(ps2_fmul(eA.z, eB.x), ps2_fmul(eB.z, eA.x)),  // vopmsub vf31,eB,eA
                       ps2_fsub(ps2_fmul(eA.x, eB.y), ps2_fmul(eB.x, eA.y)), 0.0f};
            const float q =
                vrsqrt(1.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, n.x), ps2_fmul(n.y, n.y)), ps2_fmul(n.z, n.z)));
            n = {ps2_fmul(n.x, q), ps2_fmul(n.y, q), ps2_fmul(n.z, q), 0.0f};  // vmulq.xyz
            n.w = ps2_fsub(0.0f, ps2_fadd(ps2_fadd(ps2_fmul(n.x, p0.x), ps2_fmul(n.y, p0.y)), ps2_fmul(n.z, p0.z)));
            store(ps2ptr<uint8_t>(static_cast<uint32_t>(s0plane)), n);
            EntryModifiedManager(reinterpret_cast<std::int32_t*>(s2g), groupIndex);  // jal 0x402C1130
        }
    }
    // ----- ray-segment vs. plane (0x400e6ec0), GetPointDistanceFromPlane inline with its VU0 rounding.
    const vec4f pl = load(ps2ptr<uint8_t>(static_cast<uint32_t>(s0plane)));
    const vec4f ptA = load(s6);
    const float sideA =
        ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(pl.x, ptA.x), ps2_fmul(pl.y, ptA.y)), ps2_fmul(pl.z, ptA.z)), pl.w);
    if (sideA < 0.0f)
        return 0;  // pointA behind plane (0x400e6ef4)
    const vec4f plB = load(ps2ptr<uint8_t>(static_cast<uint32_t>(s0plane)));
    const vec4f ptB = load(s7);
    const float sideB =
        ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(plB.x, ptB.x), ps2_fmul(plB.y, ptB.y)), ps2_fmul(plB.z, ptB.z)), plB.w);
    if (0.0f < sideB)
        return 0;  // pointB in front of plane (0x400e6f2c)

    // diff = sideB - sideA ; |diff|<5e-4 -> snap to pointA, else lerp (0x400e6f34).
    const float diff = ps2_fsub(sideB, sideA);  // sub.s f1,f2,f1
    const float EPS5 = 0.0004999999073334038f;  // 0x3a03126d
    {
        vec4f pA = load(s6), pB = load(s7);
        vec4f hit;
        bool snap = (diff < 0.0f) ? (-EPS5 < diff) : (diff < EPS5);
        if (snap) {
            hit = pA;  // lq v0,0(s6); sq v0,0(sp)
        } else {
            const float t = ::vu0::ps2_div(sideB, diff);  // div.s f0,f2,f1
            // vf8.w = 1 - t ; hit.xyz = pA*t + pB*(1-t) ; w preserved.
            const float omt = ps2_fsub(1.0f, t);  // vsubbc.w.x vf8,vf0,vf7
            hit = {ps2_fadd(ps2_fmul(pA.x, t), ps2_fmul(pB.x, omt)), ps2_fadd(ps2_fmul(pA.y, t), ps2_fmul(pB.y, omt)),
                   ps2_fadd(ps2_fmul(pA.z, t), ps2_fmul(pB.z, omt)), pA.w};
        }
        store((hitPoint), hit);
    }

    // ----- surface-boundary containment (0x400e6fbc) -------------------------
    GetCollisionDBSurfBoundary(surfBoundary, s4);
    {
        vec4f bnd = load(surfBoundary), hit = load(hitPoint);
        const float dx = ps2_fsub(bnd.x, hit.x), dy = ps2_fsub(bnd.y, hit.y), dz = ps2_fsub(bnd.z, hit.z);
        const float dist2 = ps2_fadd(ps2_fadd(ps2_fmul(dx, dx), ps2_fmul(dy, dy)), ps2_fmul(dz, dz));
        float lim = surfBoundary[3];  // lwc1 f0,28(sp)=boundary.w
        if (lim < dist2)
            return 0;
    }

    // ----- barycentric inside-triangle gate (0x400e6ffc) ---------------------
    {
        const std::int32_t bDescHi = s4[1];
        const std::int32_t bDescLo = s4[0];
        ::manager::LayoutClass* const bLc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bDescLo)));
        const std::int32_t bIdx = (bDescHi >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
        std::int32_t bGrp = bDescHi & ::manager::kCollisionSurfIndexMask;
        std::int32_t pA, pB, pC;
        if (bDescHi < 0) {
            collGetVertexPoints3Comp(vertexPoints80, nullptr, bLc, static_cast<unsigned int>(bIdx),
                                     static_cast<unsigned int>(bGrp));
            pA = vertexPoints80[1];
            pB = vertexPoints80[0];
            pC = vertexPoints80[2];
        } else {
            ::manager::CollisionDbHeader* const t4c =
                ps2ptr<::manager::LayoutCollisionData>(bLc->collisionData.addr)->header20.get();
            const ::manager::CollisionDbGroup* const v0row = &t4c->groups.get()[bIdx];
            const std::int32_t cornerSlot = v0row->multiDepSurfaceSlots.get()[bGrp];
            // a1 = 0 (0x400e7078); t1 = *(t4c+8) (0x400e7074), not 0.
            collGetVertexPoints3Full(
                vertexPoints80, nullptr,
                static_cast<std::int32_t>(bLc->collisionWork) +
                    static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                ps2ptr<::manager::LayoutCollisionWork>(bLc->collisionWork)->groups,
                static_cast<std::int32_t>(bLc->nodeMatrices4.addr), static_cast<std::int32_t>(t4c->groups.addr),
                static_cast<std::int32_t>(t4c->vertexGroupLists.addr),
                static_cast<std::int32_t>(t4c->cornerSurfaces.addr) + (cornerSlot << 6));
            pA = vertexPoints80[1];
            pB = vertexPoints80[0];
            pC = vertexPoints80[2];
        }
        // basis: e1=pA-pB (s6b), e2=pC-pB (s3b), er=hit-pB (sp+0x70).
        // Every lane op below is VU0-rounded; the results are compared against +/-2e-5.
        vec4f vpB = load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pB)));
        vec4f e1 = vec4f{ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pA)))).x, (vpB).x),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pA)))).y, (vpB).y),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pA)))).z, (vpB).z),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pA)))).w, (vpB).w)};
        vec4f e2 = vec4f{ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pC)))).x, (vpB).x),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pC)))).y, (vpB).y),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pC)))).z, (vpB).z),
                         ps2_fsub((load(ps2ptr<std::uint8_t>(static_cast<uint32_t>(pC)))).w, (vpB).w)};
        vec4f er = vec4f{ps2_fsub((load(hitPoint)).x, (vpB).x), ps2_fsub((load(hitPoint)).y, (vpB).y),
                         ps2_fsub((load(hitPoint)).z, (vpB).z), ps2_fsub((load(hitPoint)).w, (vpB).w)};
        // two opmula/opmsub double-cross terms (0x400e70fc..) -> barycentric u,v.
        vec4f n1 = vec4f{ps2_fsub(ps2_fmul(e1.y, e2.z), ps2_fmul(e2.y, e1.z)),
                         ps2_fsub(ps2_fmul(e1.z, e2.x), ps2_fmul(e2.z, e1.x)),
                         ps2_fsub(ps2_fmul(e1.x, e2.y), ps2_fmul(e2.x, e1.y)), 0.0f};
        vec4f n2 = vec4f{ps2_fsub(ps2_fmul(n1.y, e2.z), ps2_fmul(e2.y, n1.z)),
                         ps2_fsub(ps2_fmul(n1.z, e2.x), ps2_fmul(e2.z, n1.x)),
                         ps2_fsub(ps2_fmul(n1.x, e2.y), ps2_fmul(e2.x, n1.y)), 0.0f};
        float u = ::vu0::ps2_div(ps2_fadd(ps2_fadd(ps2_fmul(n2.x, er.x), ps2_fmul(n2.y, er.y)), ps2_fmul(n2.z, er.z)),
                                 ps2_fadd(ps2_fadd(ps2_fmul(n2.x, e1.x), ps2_fmul(n2.y, e1.y)), ps2_fmul(n2.z, e1.z)));
        vec4f n3 = vec4f{ps2_fsub(ps2_fmul(n1.y, e1.z), ps2_fmul(e1.y, n1.z)),
                         ps2_fsub(ps2_fmul(n1.z, e1.x), ps2_fmul(e1.z, n1.x)),
                         ps2_fsub(ps2_fmul(n1.x, e1.y), ps2_fmul(e1.x, n1.y)), 0.0f};
        float v = ::vu0::ps2_div(ps2_fadd(ps2_fadd(ps2_fmul(n3.x, er.x), ps2_fmul(n3.y, er.y)), ps2_fmul(n3.z, er.z)),
                                 ps2_fadd(ps2_fadd(ps2_fmul(n3.x, e2.x), ps2_fmul(n3.y, e2.y)), ps2_fmul(n3.z, e2.z)));
        hitST[0] = u;  // swc1 f0,0(s8)=sp+0x90
        hitST[1] = v;
        // accept iff u>=-2e-5 && v>=-2e-5 && (u+v-1)<=2e-5  (0x400e71ac).
        const float EPS2 = 1.9999999494757503e-05f;  // 0x37a7c5ac
        if (u < -EPS2)
            return 0;
        if (v < -EPS2)
            return 0;
        if (EPS2 < ps2_fsub(ps2_fadd(u, v), 1.0f))
            return 0;  // add.s, sub.s
    }

    // ----- accept: write hit + scalars + surface ref (0x400e71fc) ------------
    {
        vec4f hit = load(hitPoint);
        store(s5->hitPoint, hit);  // sq v0,64(s5)
        s5->geometryPointer00.s = hitST[0];
        s5->geometryPointer00.t = hitST[1];
        s5->geometryPointer00.object = s4[0];
        s5->geometryPointer00.parentNodeId = s4[1];

        if (s4[1] < 0) {
            // comp accept (0x400e7224): state=2, world-transform the hit.
            ::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4[0])));
            s5->geometryPointer00.state = ::manager::kGeoPtrCollisionNodeLocal;
            const std::int32_t boneIdx =
                reinterpret_cast<const std::uint8_t*>(s4)[7] & ::manager::kCollisionSurfGroupMask;
            const ::kernel::Mat4* const matPtr = &lc->nodeMatrices10.get()[boneIdx];
            vec4f out = vu0::mat4_mul_vec4(load(matPtr->m[0]), load(matPtr->m[1]), load(matPtr->m[2]),
                                           load(matPtr->m[3]), load(s5->hitPoint));
            store(s5->geometryPointer00.position, out);
            vec4f scaleV = load(lc->invScale);  // *(v0+160)
            vec4f outS = load(s5->geometryPointer00.position);
            outS = {outS.x * scaleV.x, outS.y * scaleV.y, outS.z * scaleV.z, outS.w};
            store(s5->geometryPointer00.position, outS);
            return 1;
        }
        s5->geometryPointer00.state = ::manager::kGeoPtrCollisionSt;  // full accept state
        return 1;
    }
}

// Exact port of transformCollisionPoint (RETAIL MANAGER 0x4029E568)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40293B68 -- the full path offsets ref by the nearest corner's
// transformed position (or the blended vertex) and no longer reads the triangle bounding sphere
// UPGRADED: mods -- transformCollisionPoint is hookable
inline std::int32_t transformCollisionPoint(float* outPoint, const std::int32_t* entry, const float* refParam,
                                            std::int32_t useCurrent) {
    AOM_MOD_HOOK(transformCollisionPoint, outPoint, entry, refParam, useCurrent);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const auto mulMat = [](const ::kernel::Mat4* matPtr, vec4f v) {
        return mat4_mul_vec4(load(matPtr->m[0]), load(matPtr->m[1]), load(matPtr->m[2]), load(matPtr->m[3]), v);
    };

    const std::int32_t descHi = entry[1];
    const std::int32_t surf = descHi & ::manager::kCollisionSurfIndexMask;
    const std::int32_t group = (descHi >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(entry[0])));
    const ::kernel::Mat4* const boundSrc = useCurrent != 0 ? lc->nodeMatrices40.get() : lc->nodeMatrices80.get();

    if (entry[1] < 0) {
        store(outPoint, mulMat(&boundSrc[group], load(refParam)));
        return -1;
    }

    ::manager::CollisionDbHeader* const collInfo =
        ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
    const std::int32_t vtxTable = static_cast<const std::int32_t>(lc->collisionWork);
    ::manager::LayoutCollisionWork* const vtxWork = ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork);
    const ::manager::CollisionDbGroup* const groupRow = &collInfo->groups.get()[group];
    const std::int32_t surfSlot = groupRow->multiDepSurfaceSlots.get()[surf];
    const std::int32_t cornerSurfs = static_cast<std::int32_t>(collInfo->cornerSurfaces.addr) + (surfSlot << 6);
    const ::manager::CollisionDbCornerSurface* const cornerRec =
        ps2ptr<::manager::CollisionDbCornerSurface>(static_cast<std::uint32_t>(cornerSurfs));

    alignas(16) std::int32_t corners[4] = {};
    collGetVertexPoints3Full(
        corners, nullptr,
        vtxTable + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
        vtxWork->groups, static_cast<const std::int32_t>(lc->nodeMatrices4.addr),
        static_cast<std::int32_t>(collInfo->groups.addr), static_cast<std::int32_t>(collInfo->vertexGroupLists.addr),
        cornerSurfs);

    const auto distSq = [&](std::int32_t corner) {
        vec4f d = vsub(load(refParam), load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(corner))));
        d = vmul(d, d);
        d.x = vaddbc_y(d, d).x;
        d.x = vaddbc_z(d, d).x;
        return d.x;
    };
    std::int32_t sel = 0;
    float best = distSq(corners[0]);
    const float d1 = distSq(corners[1]);
    if (d1 < best) {
        best = d1;
        sel = 1;
    }
    if (distSq(corners[2]) < best)
        sel = 2;

    const vec4f corner = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(corners[sel])));
    const std::int32_t cornerSurf = cornerRec->vertexRefs[sel].group;
    vec4f moved;
    if (cornerSurf != -1) {
        moved = mulMat(&boundSrc[cornerSurf], corner);
    } else {
        const ::kernel::Mat4* const baseMats = lc->nodeMatrices4.get();
        ::manager::CollisionWorkGroup* const vtxGroups =
            ps2ptr<::manager::CollisionWorkGroup>(static_cast<std::uint32_t>(vtxWork->groups));
        const ::manager::CollisionDbGroup* const groupRows = collInfo->groups.get();
        const std::int32_t vtxIdx = static_cast<std::int32_t>(cornerRec->vertexRefs[sel].vertex);
        const std::int32_t list = ps2ptr<std::int32_t>(collInfo->vertexGroupLists.addr)[vtxIdx];
        const ::manager::CollisionDbVertexRef* e =
            ps2ptr<::manager::CollisionDbWeightedVertex>(static_cast<std::uint32_t>(list))->parents;
        moved = VF00;
        for (std::int32_t n = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(list)) - 1; n != -1; --n, ++e) {
            const std::int32_t lo = e->group;
            const std::int32_t hi = static_cast<std::int32_t>(e->vertex);
            ::manager::ModifiedManager* const vg = &vtxGroups[lo].vertexPoints;
            const ::manager::CollisionDbGroup* const row = &groupRows[lo];
            const std::int32_t slot = vg->elements + (hi << 4);
            if (*ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vg->modifiedFlags + hi)) == 0) {
                const std::int32_t pt = (hi << 4) + static_cast<std::int32_t>(row->vertices.addr);
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(slot)),
                      mulMat(&baseMats[lo], load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(pt)))));
                EntryModifiedManager(reinterpret_cast<std::int32_t*>(vg), hi);
            }
            const vec4f part = mulMat(&boundSrc[lo], load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(slot))));
            moved = vadd_xyz(moved, part);
        }
    }
    vec4f delta = vsub(moved, corner);
    delta.w = moved.w;
    store(outPoint, vadd_xyz(load(refParam), delta));
    return sel;
}

}  // namespace manager
